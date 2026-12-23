#include <Arduino.h>
#include <ArduinoJson.h>
#include <WebServer.h>
#include <WiFi.h>
#include <Wire.h>
#include <arduinoFFT.h>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "web_ui.h"

namespace {

// Wi-Fi Access Point configuration
constexpr char kApSsid[] = "VibroAnalyzer";
constexpr char kApPass[] = "12345678";
const IPAddress kApIp(192, 168, 4, 1);
const IPAddress kApGateway(192, 168, 4, 1);
const IPAddress kApSubnet(255, 255, 255, 0);

// I2C & ADXL345 pin configuration
constexpr uint8_t kPinI2cSda = 23;
constexpr uint8_t kPinI2cScl = 18;
constexpr uint8_t kPinAdxlCs = 5;   // Held HIGH to keep ADXL345 in I2C mode
constexpr uint8_t kPinAdxlInt1 = 4;

constexpr uint32_t kI2cClockHz = 400000;
constexpr uint32_t kSerialBaud = 115200;
constexpr uint8_t kAdxlI2cAddr = 0x53;

// ADXL345 registers
constexpr uint8_t kRegDevid = 0x00;
constexpr uint8_t kRegBwRate = 0x2C;
constexpr uint8_t kRegPowerCtl = 0x2D;
constexpr uint8_t kRegIntEnable = 0x2E;
constexpr uint8_t kRegIntMap = 0x2F;
constexpr uint8_t kRegIntSource = 0x30;
constexpr uint8_t kRegDataFormat = 0x31;
constexpr uint8_t kRegDataX0 = 0x32;
constexpr uint8_t kRegFifoCtl = 0x38;
constexpr uint8_t kRegFifoStatus = 0x39;

constexpr uint8_t kExpectedDevid = 0xE5;

// ADXL345 configuration values
constexpr uint8_t kBwRate800Hz = 0x0D;          // Normal power, 800 Hz ODR (400 Hz BW)
constexpr uint8_t kDataFormatFullRes16g = 0x0B; // FULL_RES=1, +/-16g (256 LSB/g)
constexpr uint8_t kFifoWatermarkSamples = 16;   // Interrupt every 16 samples (20 ms @ 800 Hz)
constexpr uint8_t kFifoStreamMode = 0x80 | kFifoWatermarkSamples;
constexpr uint8_t kIntWatermarkBit = 0x02;
constexpr uint8_t kIntOverrunBit = 0x01;
constexpr uint8_t kPowerCtlMeasure = 0x08;

constexpr float kAdxlLsbToG = 1.0f / 256.0f;
constexpr float kGravityMs2 = 9.80665f;
constexpr float kTwoPi = 6.28318530717958647692f;
constexpr float kSqrt2 = 1.41421356237309504880f;

// Acquisition & FFT configuration (1024-pt FFT @ 800 Hz, sliding hop 256 = 320 ms update)
constexpr uint16_t kFftSize = 1024;
constexpr uint16_t kFrameHopSamples = 256; // 320 ms @ 800 Hz
constexpr float kSampleRateHz = 800.0f;
constexpr float kFreqBinWidthHz = kSampleRateHz / static_cast<float>(kFftSize); // 0.78125 Hz
constexpr float kVelBandMinHz = 10.0f;
constexpr float kVelBandMaxHz = 400.0f;
// Equivalent noise bandwidth factor for Hann window spectral integration
constexpr float kHannEnbw = 1.5f;
constexpr size_t kTopFreqCount = 5;
constexpr size_t kBufferCount = 3;

struct TriAxialBuffer {
  int16_t x[kFftSize];
  int16_t y[kFftSize];
  int16_t z[kFftSize];
};

struct SampleFrame {
  uint8_t bufferIndex;
  uint32_t frameId;
  uint32_t overrunCount;
};

struct FreqPeak {
  float frequencyHz;
  float amplitudeG;
};

struct AxisStats {
  float meanG;
  float rmsG;
};

struct WebSnapshot {
  bool valid;
  uint32_t frameId;
  uint32_t overrunCount;
  char selectedAxis;
  char activeAxis;
  float rmsAccG;
  float rmsAccMs2;
  float rmsVelMmS;
  float rms3dG;
  float rmsX;
  float rmsY;
  float rmsZ;
  float domFreqHz;
  float domAmpG;
  float domAmpVelMmS;
  size_t peakCount;
  FreqPeak topPeaks[kTopFreqCount];
  float spectrumG[kFftSize / 2];
};

// Buffers for Core 0 acquisition and Core 1 FFT/Web
TriAxialBuffer gRingBuffer;
TriAxialBuffer gSampleBuffers[kBufferCount];
float gFftReal[kFftSize];
float gFftImag[kFftSize];

WebSnapshot gLatestSnapshot = {};
WebSnapshot gHttpSnapshot = {};
char gJsonBuffer[8192];

ArduinoFFT<float> gFft(gFftReal, gFftImag, kFftSize, kSampleRateHz);
WebServer gServer(80);

QueueHandle_t gFreeBufferQueue = nullptr;
QueueHandle_t gReadyFrameQueue = nullptr;
SemaphoreHandle_t gSnapshotMutex = nullptr;
TaskHandle_t gCollectorTaskHandle = nullptr;

volatile uint32_t gIsrTriggerCount = 0;
volatile char gSelectedAxis = 'A'; // 'A'=Auto, 'X', 'Y', 'Z'

void IRAM_ATTR onAdxlInt1() {
  gIsrTriggerCount = gIsrTriggerCount + 1;
  BaseType_t higherPriorityTaskWoken = pdFALSE;
  if (gCollectorTaskHandle != nullptr) {
    vTaskNotifyGiveFromISR(gCollectorTaskHandle, &higherPriorityTaskWoken);
  }
  if (higherPriorityTaskWoken == pdTRUE) {
    portYIELD_FROM_ISR();
  }
}

bool readAdxlRegister(uint8_t reg, uint8_t& value) {
  Wire.beginTransmission(kAdxlI2cAddr);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) {
    return false;
  }
  if (Wire.requestFrom(kAdxlI2cAddr, static_cast<uint8_t>(1)) != 1) {
    return false;
  }
  value = Wire.read();
  return true;
}

bool writeAdxlRegister(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(kAdxlI2cAddr);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission(true) == 0;
}

bool readAdxlFifoSampleXYZ(int16_t& rawX, int16_t& rawY, int16_t& rawZ) {
  Wire.beginTransmission(kAdxlI2cAddr);
  Wire.write(kRegDataX0);
  if (Wire.endTransmission(false) != 0) {
    return false;
  }
  if (Wire.requestFrom(kAdxlI2cAddr, static_cast<uint8_t>(6)) != 6) {
    return false;
  }

  uint8_t raw[6];
  for (size_t i = 0; i < sizeof(raw); ++i) {
    raw[i] = Wire.read();
  }

  delayMicroseconds(5);

  rawX = static_cast<int16_t>((static_cast<uint16_t>(raw[1]) << 8) | raw[0]);
  rawY = static_cast<int16_t>((static_cast<uint16_t>(raw[3]) << 8) | raw[2]);
  rawZ = static_cast<int16_t>((static_cast<uint16_t>(raw[5]) << 8) | raw[4]);
  return true;
}

void drainAdxlFifo() {
  for (int pass = 0; pass < 3; ++pass) {
    uint8_t fifoStatus = 0;
    if (!readAdxlRegister(kRegFifoStatus, fifoStatus)) {
      break;
    }
    const uint8_t entries = fifoStatus & 0x3F;
    if (entries == 0) {
      break;
    }
    int16_t dummyX = 0;
    int16_t dummyY = 0;
    int16_t dummyZ = 0;
    for (uint8_t i = 0; i < entries; ++i) {
      if (!readAdxlFifoSampleXYZ(dummyX, dummyY, dummyZ)) {
        break;
      }
    }
  }
}

bool initAdxl345() {
  uint8_t devid = 0;
  for (uint8_t attempt = 1; attempt <= 5; ++attempt) {
    if (readAdxlRegister(kRegDevid, devid) && devid == kExpectedDevid) {
      break;
    }
    Serial.printf("ADXL345 I2C DEVID attempt %u/5: 0x%02X (expected 0x%02X)\n",
                  attempt, devid, kExpectedDevid);
    delay(100);
  }

  if (devid != kExpectedDevid) {
    Serial.printf("ADXL345 I2C ERROR: DEVID=0x%02X after 5 attempts\n", devid);
    return false;
  }

  bool ok = true;
  ok &= writeAdxlRegister(kRegPowerCtl, 0x00);
  ok &= writeAdxlRegister(kRegIntEnable, 0x00);
  ok &= writeAdxlRegister(kRegDataFormat, kDataFormatFullRes16g);
  ok &= writeAdxlRegister(kRegBwRate, kBwRate800Hz);
  ok &= writeAdxlRegister(kRegFifoCtl, kFifoStreamMode);
  ok &= writeAdxlRegister(kRegIntMap, 0x00);
  drainAdxlFifo();

  ok &= writeAdxlRegister(kRegIntEnable, kIntWatermarkBit);
  ok &= writeAdxlRegister(kRegPowerCtl, kPowerCtlMeasure);

  drainAdxlFifo();
  uint8_t intSource = 0;
  (void)readAdxlRegister(kRegIntSource, intSource);

  uint8_t regBwRate = 0;
  uint8_t regDataFmt = 0;
  uint8_t regFifoCtl = 0;
  uint8_t regPwrCtl = 0;
  ok &= readAdxlRegister(kRegBwRate, regBwRate);
  ok &= readAdxlRegister(kRegDataFormat, regDataFmt);
  ok &= readAdxlRegister(kRegFifoCtl, regFifoCtl);
  ok &= readAdxlRegister(kRegPowerCtl, regPwrCtl);

  if (!ok || regBwRate != kBwRate800Hz || regDataFmt != kDataFormatFullRes16g ||
      regFifoCtl != kFifoStreamMode || regPwrCtl != kPowerCtlMeasure) {
    Serial.printf(
        "ADXL345 REG ERROR: BW_RATE=0x%02X(0x%02X) DATA_FMT=0x%02X(0x%02X) "
        "FIFO_CTL=0x%02X(0x%02X) PWR=0x%02X(0x%02X)\n",
        regBwRate, kBwRate800Hz, regDataFmt, kDataFormatFullRes16g,
        regFifoCtl, kFifoStreamMode, regPwrCtl, kPowerCtlMeasure);
    return false;
  }

  Serial.printf(
      "ADXL345 Fast I2C OK (addr=0x%02X, DEVID=0x%02X, BW_RATE=0x%02X, DATA_FMT=0x%02X, FIFO_CTL=0x%02X, N=%u, hop=%u)\n",
      kAdxlI2cAddr, devid, regBwRate, regDataFmt, regFifoCtl, kFftSize, kFrameHopSamples);
  return true;
}

AxisStats computeAxisStats(const int16_t* rawSamples) {
  int64_t sumRaw = 0;
  for (uint16_t i = 0; i < kFftSize; ++i) {
    sumRaw += rawSamples[i];
  }
  const double meanRaw = static_cast<double>(sumRaw) / static_cast<double>(kFftSize);

  double sumSqG = 0.0;
  for (uint16_t i = 0; i < kFftSize; ++i) {
    const double acG = (static_cast<double>(rawSamples[i]) - meanRaw) * static_cast<double>(kAdxlLsbToG);
    sumSqG += acG * acG;
  }

  return AxisStats{
      static_cast<float>(meanRaw * static_cast<double>(kAdxlLsbToG)),
      sqrtf(static_cast<float>(sumSqG / static_cast<double>(kFftSize))),
  };
}

void insertTopPeak(FreqPeak* peaks, size_t& count, const FreqPeak& candidate) {
  size_t insertPos = count;
  for (size_t i = 0; i < count; ++i) {
    if (candidate.amplitudeG > peaks[i].amplitudeG) {
      insertPos = i;
      break;
    }
  }

  if (insertPos >= kTopFreqCount) {
    return;
  }

  const size_t limit = (count < kTopFreqCount) ? count : (kTopFreqCount - 1);
  for (size_t i = limit; i > insertPos; --i) {
    peaks[i] = peaks[i - 1];
  }
  peaks[insertPos] = candidate;
  if (count < kTopFreqCount) {
    ++count;
  }
}

void collectorTask(void* /*param*/) {
  size_t ringHead = 0;
  size_t totalSamples = 0;
  size_t hopCounter = 0;
  uint32_t frameId = 0;
  uint32_t overrunCount = 0;

  for (;;) {
    if (digitalRead(kPinAdxlInt1) == LOW) {
      ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(10));
    }

    uint8_t intSource = 0;
    if (readAdxlRegister(kRegIntSource, intSource) && (intSource & kIntOverrunBit) != 0) {
      ++overrunCount;
    }

    uint8_t fifoStatus = 0;
    if (!readAdxlRegister(kRegFifoStatus, fifoStatus)) {
      continue;
    }

    uint8_t entries = fifoStatus & 0x3F;
    while (entries > 0) {
      for (uint8_t i = 0; i < entries; ++i) {
        int16_t rawX = 0;
        int16_t rawY = 0;
        int16_t rawZ = 0;
        if (!readAdxlFifoSampleXYZ(rawX, rawY, rawZ)) {
          break;
        }

        gRingBuffer.x[ringHead] = rawX;
        gRingBuffer.y[ringHead] = rawY;
        gRingBuffer.z[ringHead] = rawZ;
        ringHead = (ringHead + 1) & (kFftSize - 1);

        if (totalSamples < kFftSize) {
          ++totalSamples;
        }
        ++hopCounter;

        const bool readyInitial = (totalSamples == kFftSize && frameId == 0);
        const bool readyHop = (totalSamples == kFftSize && hopCounter >= kFrameHopSamples);
        if (readyInitial || readyHop) {
          hopCounter = 0;
          uint8_t targetIdx = 0;
          if (xQueueReceive(gFreeBufferQueue, &targetIdx, 0) == pdTRUE) {
            const size_t tailCount = kFftSize - ringHead;
            TriAxialBuffer& dst = gSampleBuffers[targetIdx];
            memcpy(dst.x, &gRingBuffer.x[ringHead], tailCount * sizeof(int16_t));
            memcpy(dst.y, &gRingBuffer.y[ringHead], tailCount * sizeof(int16_t));
            memcpy(dst.z, &gRingBuffer.z[ringHead], tailCount * sizeof(int16_t));
            if (ringHead > 0) {
              memcpy(&dst.x[tailCount], gRingBuffer.x, ringHead * sizeof(int16_t));
              memcpy(&dst.y[tailCount], gRingBuffer.y, ringHead * sizeof(int16_t));
              memcpy(&dst.z[tailCount], gRingBuffer.z, ringHead * sizeof(int16_t));
            }
            SampleFrame frame{targetIdx, ++frameId, overrunCount};
            overrunCount = 0;
            xQueueSend(gReadyFrameQueue, &frame, 0);
          }
        }
      }

      if (!readAdxlRegister(kRegFifoStatus, fifoStatus)) {
        break;
      }
      entries = fifoStatus & 0x3F;
    }
  }
}

void fftAnalysisTask(void* /*param*/) {
  SampleFrame frame{};
  for (;;) {
    if (xQueueReceive(gReadyFrameQueue, &frame, portMAX_DELAY) != pdTRUE) {
      continue;
    }

    const TriAxialBuffer& buf = gSampleBuffers[frame.bufferIndex];

    const AxisStats statsX = computeAxisStats(buf.x);
    const AxisStats statsY = computeAxisStats(buf.y);
    const AxisStats statsZ = computeAxisStats(buf.z);
    const float rmsTotalG = sqrtf(statsX.rmsG * statsX.rmsG +
                                  statsY.rmsG * statsY.rmsG +
                                  statsZ.rmsG * statsZ.rmsG);

    const char selectedAxis = gSelectedAxis;
    char activeAxis = 'X';
    const int16_t* activeRaw = buf.x;
    AxisStats activeStats = statsX;

    if (selectedAxis == 'Y') {
      activeAxis = 'Y';
      activeRaw = buf.y;
      activeStats = statsY;
    } else if (selectedAxis == 'Z') {
      activeAxis = 'Z';
      activeRaw = buf.z;
      activeStats = statsZ;
    } else if (selectedAxis == 'A') {
      if (statsY.rmsG > activeStats.rmsG) {
        activeAxis = 'Y';
        activeRaw = buf.y;
        activeStats = statsY;
      }
      if (statsZ.rmsG > activeStats.rmsG) {
        activeAxis = 'Z';
        activeRaw = buf.z;
        activeStats = statsZ;
      }
    }

    for (uint16_t i = 0; i < kFftSize; ++i) {
      const float sampleG = static_cast<float>(activeRaw[i]) * kAdxlLsbToG;
      gFftReal[i] = sampleG - activeStats.meanG;
      gFftImag[i] = 0.0f;
    }

    // Release buffer back to Core 0 immediately
    xQueueSend(gFreeBufferQueue, &frame.bufferIndex, portMAX_DELAY);

    gFft.windowing(FFTWindow::Hann, FFTDirection::Forward, true);
    gFft.compute(FFTDirection::Forward);
    gFft.complexToMagnitude();

    constexpr uint16_t kHalfSize = kFftSize / 2;
    gFftReal[0] = 0.0f;
    double sumVelRmsSqMm2s2 = 0.0;

    for (uint16_t k = 1; k < kHalfSize; ++k) {
      const float ampG = gFftReal[k] / static_cast<float>(kFftSize);
      gFftReal[k] = ampG;

      const float freqHz = static_cast<float>(k) * kFreqBinWidthHz;
      if (freqHz >= kVelBandMinHz && freqHz <= kVelBandMaxHz) {
        const float ampMs2 = ampG * kGravityMs2;
        const float velPeakMmS = (ampMs2 * 1000.0f) / (kTwoPi * freqHz);
        const float velRmsMmS = velPeakMmS / kSqrt2;
        sumVelRmsSqMm2s2 += static_cast<double>(velRmsMmS) * static_cast<double>(velRmsMmS);
      }
    }

    const float rmsVelMmS = sqrtf(static_cast<float>(sumVelRmsSqMm2s2 / static_cast<double>(kHannEnbw)));
    const float rmsAccG = activeStats.rmsG;
    const float rmsAccMs2 = rmsAccG * kGravityMs2;

    FreqPeak topPeaks[kTopFreqCount] = {};
    size_t peakCount = 0;
    for (uint16_t k = 1; k < kHalfSize - 1; ++k) {
      const float center = gFftReal[k];
      const float left = gFftReal[k - 1];
      const float right = gFftReal[k + 1];
      if (center > left && center >= right) {
        const float denom = left - 2.0f * center + right;
        float delta = 0.0f;
        if (fabsf(denom) > 1e-12f) {
          delta = 0.5f * (left - right) / denom;
          if (delta > 0.5f) {
            delta = 0.5f;
          } else if (delta < -0.5f) {
            delta = -0.5f;
          }
        }
        const float peakFreq = (static_cast<float>(k) + delta) * kFreqBinWidthHz;
        insertTopPeak(topPeaks, peakCount, FreqPeak{peakFreq, center});
      }
    }

    const float domFreqHz = (peakCount > 0) ? topPeaks[0].frequencyHz : 0.0f;
    const float domAmpG = (peakCount > 0) ? topPeaks[0].amplitudeG : 0.0f;
    const float domAmpVelMmS = (domFreqHz >= 1.0f)
                                   ? ((domAmpG * kGravityMs2 * 1000.0f) / (kTwoPi * domFreqHz))
                                   : 0.0f;

    // Publish snapshot for WebServer on Core 1
    if (xSemaphoreTake(gSnapshotMutex, portMAX_DELAY) == pdTRUE) {
      gLatestSnapshot.valid = true;
      gLatestSnapshot.frameId = frame.frameId;
      gLatestSnapshot.overrunCount = frame.overrunCount;
      gLatestSnapshot.selectedAxis = selectedAxis;
      gLatestSnapshot.activeAxis = activeAxis;
      gLatestSnapshot.rmsAccG = rmsAccG;
      gLatestSnapshot.rmsAccMs2 = rmsAccMs2;
      gLatestSnapshot.rmsVelMmS = rmsVelMmS;
      gLatestSnapshot.rms3dG = rmsTotalG;
      gLatestSnapshot.rmsX = statsX.rmsG;
      gLatestSnapshot.rmsY = statsY.rmsG;
      gLatestSnapshot.rmsZ = statsZ.rmsG;
      gLatestSnapshot.domFreqHz = domFreqHz;
      gLatestSnapshot.domAmpG = domAmpG;
      gLatestSnapshot.domAmpVelMmS = domAmpVelMmS;
      gLatestSnapshot.peakCount = peakCount;
      memcpy(gLatestSnapshot.topPeaks, topPeaks, sizeof(topPeaks));
      memcpy(gLatestSnapshot.spectrumG, gFftReal, sizeof(gLatestSnapshot.spectrumG));
      xSemaphoreGive(gSnapshotMutex);
    }

    // Print to Serial every ~1.28 s (every 4th sliding frame)
    if (frame.frameId == 1 || (frame.frameId % 4) == 0) {
      Serial.printf(
          "[Frame #%lu] Axis=%c(%c) | RMS_acc=%.4f g (%.3f m/s^2) | RMS_vel=%.3f mm/s | "
          "3D_RMS=%.4f g | Dom=%.2f Hz (%.0f RPM) | OVR=%lu\n",
          static_cast<unsigned long>(frame.frameId),
          activeAxis,
          selectedAxis,
          rmsAccG,
          rmsAccMs2,
          rmsVelMmS,
          rmsTotalG,
          domFreqHz,
          domFreqHz * 60.0f,
          static_cast<unsigned long>(frame.overrunCount));
    }
  }
}

float round4(float val) {
  return roundf(val * 10000.0f) / 10000.0f;
}

void handleRoot() {
  gServer.send_P(200, "text/html; charset=utf-8", kWebUiHtml);
}

void handleApiData() {
  bool hasData = false;
  if (xSemaphoreTake(gSnapshotMutex, pdMS_TO_TICKS(20)) == pdTRUE) {
    if (gLatestSnapshot.valid) {
      memcpy(&gHttpSnapshot, &gLatestSnapshot, sizeof(WebSnapshot));
      hasData = true;
    }
    xSemaphoreGive(gSnapshotMutex);
  }

  if (!hasData) {
    gServer.send(503, "application/json", "{\"error\":\"warming_up\"}");
    return;
  }

  JsonDocument doc;
  doc["frame"] = gHttpSnapshot.frameId;
  doc["ovr"] = gHttpSnapshot.overrunCount;

  char selStr[2] = {gHttpSnapshot.selectedAxis, '\0'};
  char actStr[2] = {gHttpSnapshot.activeAxis, '\0'};
  doc["selectedAxis"] = selStr;
  doc["activeAxis"] = actStr;

  doc["rmsAccG"] = round4(gHttpSnapshot.rmsAccG);
  doc["rmsAccMs2"] = roundf(gHttpSnapshot.rmsAccMs2 * 1000.0f) / 1000.0f;
  doc["rmsVel"] = roundf(gHttpSnapshot.rmsVelMmS * 1000.0f) / 1000.0f;
  doc["rms3dG"] = round4(gHttpSnapshot.rms3dG);
  doc["rmsX"] = round4(gHttpSnapshot.rmsX);
  doc["rmsY"] = round4(gHttpSnapshot.rmsY);
  doc["rmsZ"] = round4(gHttpSnapshot.rmsZ);
  doc["domFreq"] = roundf(gHttpSnapshot.domFreqHz * 100.0f) / 100.0f;
  doc["domAmpG"] = round4(gHttpSnapshot.domAmpG);
  doc["domAmpVel"] = roundf(gHttpSnapshot.domAmpVelMmS * 100.0f) / 100.0f;

  JsonArray peaks = doc["peaks"].to<JsonArray>();
  for (size_t i = 0; i < gHttpSnapshot.peakCount; ++i) {
    JsonObject p = peaks.add<JsonObject>();
    const float freq = gHttpSnapshot.topPeaks[i].frequencyHz;
    const float ampG = gHttpSnapshot.topPeaks[i].amplitudeG;
    const float vel = (freq >= 1.0f) ? ((ampG * kGravityMs2 * 1000.0f) / (kTwoPi * freq)) : 0.0f;
    p["f"] = roundf(freq * 100.0f) / 100.0f;
    p["g"] = round4(ampG);
    p["v"] = roundf(vel * 100.0f) / 100.0f;
  }

  JsonArray spec = doc["spec"].to<JsonArray>();
  for (uint16_t k = 0; k < (kFftSize / 2); ++k) {
    spec.add(round4(gHttpSnapshot.spectrumG[k]));
  }

  const size_t written = serializeJson(doc, gJsonBuffer, sizeof(gJsonBuffer) - 1);
  gJsonBuffer[written] = '\0';
  gServer.send(200, "application/json", gJsonBuffer);
}

void handleApiAxis() {
  String axisArg = gServer.arg("axis");
  axisArg.trim();
  axisArg.toUpperCase();
  if (axisArg == "A" || axisArg == "X" || axisArg == "Y" || axisArg == "Z") {
    gSelectedAxis = axisArg.charAt(0);
    gServer.send(200, "application/json", String("{\"ok\":true,\"axis\":\"") + axisArg + "\"}");
  } else {
    gServer.send(400, "application/json", "{\"ok\":false,\"error\":\"invalid_axis\"}");
  }
}

void startWebInterface() {
  WiFi.mode(WIFI_AP);
  WiFi.softAPConfig(kApIp, kApGateway, kApSubnet);
  const bool apStarted = WiFi.softAP(kApSsid, kApPass);
  WiFi.setSleep(false);

  gServer.on("/", HTTP_GET, handleRoot);
  gServer.on("/api/data", HTTP_GET, handleApiData);
  gServer.on("/api/axis", HTTP_POST, handleApiAxis);
  gServer.on("/api/axis", HTTP_GET, handleApiAxis);
  gServer.begin();

  Serial.printf("Wi-Fi AP %s: SSID=%s PASS=%s URL=http://%s/\n",
                apStarted ? "started" : "FAILED",
                kApSsid,
                kApPass,
                WiFi.softAPIP().toString().c_str());
}

}  // namespace

void setup() {
  Serial.begin(kSerialBaud);
  delay(200);

  pinMode(kPinAdxlCs, OUTPUT);
  digitalWrite(kPinAdxlCs, HIGH); // Select I2C mode
  pinMode(kPinAdxlInt1, INPUT);

  Wire.begin(kPinI2cSda, kPinI2cScl);
  Wire.setClock(kI2cClockHz);
  delay(100);

  while (!initAdxl345()) {
    delay(2000);
  }

  gFreeBufferQueue = xQueueCreate(kBufferCount, sizeof(uint8_t));
  gReadyFrameQueue = xQueueCreate(kBufferCount, sizeof(SampleFrame));
  gSnapshotMutex = xSemaphoreCreateMutex();
  for (uint8_t i = 0; i < kBufferCount; ++i) {
    xQueueSend(gFreeBufferQueue, &i, portMAX_DELAY);
  }

  attachInterrupt(digitalPinToInterrupt(kPinAdxlInt1), onAdxlInt1, RISING);
  drainAdxlFifo();

  startWebInterface();

  xTaskCreatePinnedToCore(fftAnalysisTask, "FftAnalysis", 6144, nullptr, 2, nullptr, 1);
  xTaskCreatePinnedToCore(collectorTask, "AdxlCollector", 4096, nullptr, 4, &gCollectorTaskHandle, 0);
}

void loop() {
  gServer.handleClient();
  vTaskDelay(pdMS_TO_TICKS(2));
}
