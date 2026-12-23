#include <Arduino.h>
#include <ESPAsyncWebServer.h>
#include <SPI.h>
#include <WiFi.h>
#include <arduinoFFT.h>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "web_ui.h"

namespace {

// Wi-Fi Access Point configuration
constexpr char kApSsid[] = "VibroAnalyzer";
constexpr char kApPass[] = "12345678";
const IPAddress kApIp(192, 168, 4, 1);
const IPAddress kApGateway(192, 168, 4, 1);
const IPAddress kApSubnet(255, 255, 255, 0);

// 4-wire SPI & ADXL345 pin configuration (no INT1 used; FIFO polled every 5 ms)
constexpr uint8_t kPinSpiSck = 18;
constexpr uint8_t kPinSpiMiso = 19;
constexpr uint8_t kPinSpiMosi = 23;
constexpr uint8_t kPinAdxlCs = 5;

constexpr uint32_t kSpiClockHz = 1000000;
constexpr uint32_t kSerialBaud = 115200;
constexpr uint32_t kFifoPollPeriodMs = 5;

// ADXL345 registers & SPI flags
constexpr uint8_t kRegDevid = 0x00;
constexpr uint8_t kRegBwRate = 0x2C;
constexpr uint8_t kRegPowerCtl = 0x2D;
constexpr uint8_t kRegIntEnable = 0x2E;
constexpr uint8_t kRegIntSource = 0x30;
constexpr uint8_t kRegDataFormat = 0x31;
constexpr uint8_t kRegDataX0 = 0x32;
constexpr uint8_t kRegFifoCtl = 0x38;
constexpr uint8_t kRegFifoStatus = 0x39;

constexpr uint8_t kSpiReadBit = 0x80;
constexpr uint8_t kSpiMultiByteBit = 0x40;
constexpr uint8_t kExpectedDevid = 0xE5;

// ADXL345 configuration values
constexpr uint8_t kBwRate3200Hz = 0x0F;         // Normal power, 3200 Hz ODR (1600 Hz BW)
constexpr uint8_t kDataFormatFullRes16g = 0x0B; // 4-wire SPI, FULL_RES=1, +/-16g (256 LSB/g)
constexpr uint8_t kFifoStreamMode = 0x80;       // Stream mode (no watermark interrupt)
constexpr uint8_t kIntOverrunBit = 0x01;
constexpr uint8_t kPowerCtlMeasure = 0x08;

constexpr float kAdxlLsbToG = 1.0f / 256.0f;
constexpr float kGravityMs2 = 9.80665f;
constexpr float kTwoPi = 6.28318530717958647692f;
constexpr float kSqrt2 = 1.41421356237309504880f;

// Acquisition, filter & FFT configuration (1024-pt FFT @ 3200 Hz = 320 ms per frame)
constexpr uint16_t kFftSize = 1024;
constexpr float kSampleRateHz = 3200.0f;
constexpr float kFreqBinWidthHz = kSampleRateHz / static_cast<float>(kFftSize); // 3.125 Hz
constexpr float kHpfCutoffHz = 10.0f;
constexpr float kVelBandMinHz = 10.0f;
constexpr float kVelBandMaxHz = 1000.0f; // ISO 10816 velocity band: 10-1000 Hz
constexpr float kPeakMinFreqHz = 10.0f;
// Equivalent noise bandwidth factor for Hann window spectral integration
constexpr float kHannEnbw = 1.5f;
constexpr size_t kTopFreqCount = 5;
constexpr size_t kBufferCount = 3;
constexpr size_t kMaxAvgFrames = 8;

const SPISettings kAdxlSpiSettings(1000000, MSBFIRST, SPI_MODE3);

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

// 2nd-order Butterworth High-Pass Filter (Direct Form I, double precision)
struct BiquadHpfCoeffs {
  double b0;
  double b1;
  double b2;
  double a1;
  double a2;
};

struct BiquadHpfState {
  bool initialized;
  double x1;
  double x2;
  double y1;
  double y2;
};

struct WebSnapshot {
  bool valid;
  uint32_t frameId;
  uint32_t overrunCount;
  char selectedAxis;
  char activeAxis;
  uint8_t avgCount;
  uint16_t maxFreqHz;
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

// Buffers for Core 0 acquisition and Core 1 DSP/Web
TriAxialBuffer gSampleBuffers[kBufferCount];
float gFilteredX[kFftSize];
float gFilteredY[kFftSize];
float gFilteredZ[kFftSize];
float gFftReal[kFftSize];
float gFftImag[kFftSize];
float gSpecHistory[kMaxAvgFrames][kFftSize / 2];
float gAveragedSpec[kFftSize / 2];

BiquadHpfCoeffs gHpfCoeffs = {};
BiquadHpfState gHpfX = {};
BiquadHpfState gHpfY = {};
BiquadHpfState gHpfZ = {};

WebSnapshot gSnapshots[2] = {};
volatile uint8_t gPublishedIdx = 0;
WebSnapshot gHttpSnapshot = {};
char gJsonBuffer[8192];

ArduinoFFT<float> gFft(gFftReal, gFftImag, kFftSize, kSampleRateHz);
AsyncWebServer gServer(80);

QueueHandle_t gFreeBufferQueue = nullptr;
QueueHandle_t gReadyFrameQueue = nullptr;
SemaphoreHandle_t gSnapshotMutex = nullptr;

volatile char gSelectedAxis = 'A';       // 'A'=Auto, 'X', 'Y', 'Z'
volatile uint8_t gSpectrumAvgCount = 1;  // 1, 4, 8
volatile uint16_t gDisplayMaxFreq = 1600; // 400, 800, 1600

void initButterworthHpf10Hz() {
  constexpr double kPi = 3.14159265358979323846;
  const double omega = (2.0 * kPi * static_cast<double>(kHpfCutoffHz)) / static_cast<double>(kSampleRateHz);
  const double cosW = cos(omega);
  const double sinW = sin(omega);
  // Q = 1 / sqrt(2) for maximally flat 2nd-order Butterworth response
  const double alpha = sinW / sqrt(2.0);
  const double a0 = 1.0 + alpha;

  gHpfCoeffs.b0 = ((1.0 + cosW) * 0.5) / a0;
  gHpfCoeffs.b1 = -(1.0 + cosW) / a0;
  gHpfCoeffs.b2 = ((1.0 + cosW) * 0.5) / a0;
  gHpfCoeffs.a1 = (-2.0 * cosW) / a0;
  gHpfCoeffs.a2 = (1.0 - alpha) / a0;
}

float filterAxisAndComputeRms(const int16_t* rawSamples, float* outFilteredG, BiquadHpfState& state) {
  double sumSqG = 0.0;
  for (uint16_t i = 0; i < kFftSize; ++i) {
    const double x0 = static_cast<double>(rawSamples[i]) * static_cast<double>(kAdxlLsbToG);
    if (!state.initialized) {
      // Pre-load static DC offset so b0+b1+b2=0 yields zero startup transient
      state.x1 = x0;
      state.x2 = x0;
      state.y1 = 0.0;
      state.y2 = 0.0;
      state.initialized = true;
    }

    const double y0 = gHpfCoeffs.b0 * x0 + gHpfCoeffs.b1 * state.x1 + gHpfCoeffs.b2 * state.x2 -
                      gHpfCoeffs.a1 * state.y1 - gHpfCoeffs.a2 * state.y2;

    state.x2 = state.x1;
    state.x1 = x0;
    state.y2 = state.y1;
    state.y1 = y0;

    outFilteredG[i] = static_cast<float>(y0);
    sumSqG += y0 * y0;
  }

  return sqrtf(static_cast<float>(sumSqG / static_cast<double>(kFftSize)));
}

uint8_t readAdxlRegister(uint8_t reg) {
  uint8_t buf[2] = {static_cast<uint8_t>(kSpiReadBit | (reg & 0x3F)), 0x00};
  SPI.beginTransaction(kAdxlSpiSettings);
  digitalWrite(kPinAdxlCs, LOW);
  delayMicroseconds(2);
  SPI.transfer(buf, sizeof(buf));
  delayMicroseconds(2);
  digitalWrite(kPinAdxlCs, HIGH);
  SPI.endTransaction();
  delayMicroseconds(5);
  return buf[1];
}

void writeAdxlRegister(uint8_t reg, uint8_t value) {
  uint8_t buf[2] = {static_cast<uint8_t>(reg & 0x3F), value};
  SPI.beginTransaction(kAdxlSpiSettings);
  digitalWrite(kPinAdxlCs, LOW);
  delayMicroseconds(2);
  SPI.transfer(buf, sizeof(buf));
  delayMicroseconds(2);
  digitalWrite(kPinAdxlCs, HIGH);
  SPI.endTransaction();
  delayMicroseconds(5);
}

void readAdxlFifoSampleXYZ(int16_t& rawX, int16_t& rawY, int16_t& rawZ) {
  uint8_t buf[7] = {static_cast<uint8_t>(kSpiReadBit | kSpiMultiByteBit | kRegDataX0),
                    0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
  SPI.beginTransaction(kAdxlSpiSettings);
  digitalWrite(kPinAdxlCs, LOW);
  delayMicroseconds(2);
  SPI.transfer(buf, sizeof(buf));
  delayMicroseconds(2);
  digitalWrite(kPinAdxlCs, HIGH);
  SPI.endTransaction();

  // ADXL345 datasheet requires >= 5 us between consecutive FIFO reads
  delayMicroseconds(5);

  rawX = static_cast<int16_t>((static_cast<uint16_t>(buf[2]) << 8) | buf[1]);
  rawY = static_cast<int16_t>((static_cast<uint16_t>(buf[4]) << 8) | buf[3]);
  rawZ = static_cast<int16_t>((static_cast<uint16_t>(buf[6]) << 8) | buf[5]);
}

void drainAdxlFifo() {
  for (int pass = 0; pass < 3; ++pass) {
    const uint8_t entries = readAdxlRegister(kRegFifoStatus) & 0x3F;
    if (entries == 0) {
      break;
    }
    int16_t dummyX = 0;
    int16_t dummyY = 0;
    int16_t dummyZ = 0;
    for (uint8_t i = 0; i < entries; ++i) {
      readAdxlFifoSampleXYZ(dummyX, dummyY, dummyZ);
    }
  }
}

bool initAdxl345() {
  uint8_t devid = 0;
  for (uint8_t attempt = 1; attempt <= 5; ++attempt) {
    devid = readAdxlRegister(kRegDevid);
    if (devid == kExpectedDevid) {
      break;
    }
    Serial.printf("ADXL345 SPI DEVID attempt %u/5: 0x%02X (expected 0x%02X)\n",
                  attempt, devid, kExpectedDevid);
    delay(100);
  }

  if (devid != kExpectedDevid) {
    Serial.printf("ADXL345 SPI ERROR: DEVID=0x%02X after 5 attempts\n", devid);
    return false;
  }

  writeAdxlRegister(kRegPowerCtl, 0x00);
  writeAdxlRegister(kRegIntEnable, 0x00);
  writeAdxlRegister(kRegDataFormat, kDataFormatFullRes16g);
  writeAdxlRegister(kRegBwRate, kBwRate3200Hz);
  writeAdxlRegister(kRegFifoCtl, kFifoStreamMode);
  drainAdxlFifo();

  writeAdxlRegister(kRegPowerCtl, kPowerCtlMeasure);
  drainAdxlFifo();
  (void)readAdxlRegister(kRegIntSource);

  const uint8_t regBwRate = readAdxlRegister(kRegBwRate);
  const uint8_t regDataFmt = readAdxlRegister(kRegDataFormat);
  const uint8_t regFifoCtl = readAdxlRegister(kRegFifoCtl);
  const uint8_t regPwrCtl = readAdxlRegister(kRegPowerCtl);

  if (regBwRate != kBwRate3200Hz || regDataFmt != kDataFormatFullRes16g ||
      regFifoCtl != kFifoStreamMode || regPwrCtl != kPowerCtlMeasure) {
    Serial.printf(
        "ADXL345 REG ERROR: BW_RATE=0x%02X(0x%02X) DATA_FMT=0x%02X(0x%02X) "
        "FIFO_CTL=0x%02X(0x%02X) PWR=0x%02X(0x%02X)\n",
        regBwRate, kBwRate3200Hz, regDataFmt, kDataFormatFullRes16g,
        regFifoCtl, kFifoStreamMode, regPwrCtl, kPowerCtlMeasure);
    return false;
  }

  Serial.printf(
      "ADXL345 4-wire SPI OK (clk=%lu Hz, DEVID=0x%02X, BW_RATE=0x%02X, DATA_FMT=0x%02X, FIFO_CTL=0x%02X, HPF=%.0f Hz)\n",
      static_cast<unsigned long>(kSpiClockHz),
      devid,
      regBwRate,
      regDataFmt,
      regFifoCtl,
      kHpfCutoffHz);
  return true;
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
  uint8_t activeBufIdx = 0;
  if (xQueueReceive(gFreeBufferQueue, &activeBufIdx, portMAX_DELAY) != pdTRUE) {
    vTaskDelete(nullptr);
    return;
  }

  size_t sampleIdx = 0;
  uint32_t frameId = 0;
  uint32_t overrunCount = 0;
  TickType_t lastWakeTime = xTaskGetTickCount();

  for (;;) {
    vTaskDelayUntil(&lastWakeTime, pdMS_TO_TICKS(kFifoPollPeriodMs));

    const uint8_t intSource = readAdxlRegister(kRegIntSource);
    if ((intSource & kIntOverrunBit) != 0) {
      ++overrunCount;
    }

    uint8_t entries = readAdxlRegister(kRegFifoStatus) & 0x3F;
    while (entries > 0) {
      for (uint8_t i = 0; i < entries; ++i) {
        int16_t rawX = 0;
        int16_t rawY = 0;
        int16_t rawZ = 0;
        readAdxlFifoSampleXYZ(rawX, rawY, rawZ);

        TriAxialBuffer& buf = gSampleBuffers[activeBufIdx];
        buf.x[sampleIdx] = rawX;
        buf.y[sampleIdx] = rawY;
        buf.z[sampleIdx] = rawZ;
        ++sampleIdx;

        if (sampleIdx == kFftSize) {
          SampleFrame frame{activeBufIdx, ++frameId, overrunCount};
          uint8_t nextBufIdx = activeBufIdx;
          if (xQueueReceive(gFreeBufferQueue, &nextBufIdx, 0) == pdTRUE) {
            xQueueSend(gReadyFrameQueue, &frame, 0);
            activeBufIdx = nextBufIdx;
          }
          sampleIdx = 0;
          overrunCount = 0;
        }
      }
      entries = readAdxlRegister(kRegFifoStatus) & 0x3F;
    }
  }
}

void fftAnalysisTask(void* /*param*/) {
  SampleFrame frame{};
  size_t historyHead = 0;
  size_t historyCount = 0;
  char prevActiveAxis = '\0';

  for (;;) {
    if (xQueueReceive(gReadyFrameQueue, &frame, portMAX_DELAY) != pdTRUE) {
      continue;
    }

    const TriAxialBuffer& buf = gSampleBuffers[frame.bufferIndex];

    // 1. Apply continuous 10 Hz 2nd-order Butterworth HPF across all 3 axes and compute RMS
    const float rmsX = filterAxisAndComputeRms(buf.x, gFilteredX, gHpfX);
    const float rmsY = filterAxisAndComputeRms(buf.y, gFilteredY, gHpfY);
    const float rmsZ = filterAxisAndComputeRms(buf.z, gFilteredZ, gHpfZ);

    // Release raw sample buffer back to Core 0 immediately
    xQueueSend(gFreeBufferQueue, &frame.bufferIndex, portMAX_DELAY);

    const float rmsTotalG = sqrtf(rmsX * rmsX + rmsY * rmsY + rmsZ * rmsZ);

    // 2. Select active axis (Auto or Manual X/Y/Z)
    const char selectedAxis = gSelectedAxis;
    char activeAxis = 'X';
    const float* activeFiltered = gFilteredX;
    float activeRmsG = rmsX;

    if (selectedAxis == 'Y') {
      activeAxis = 'Y';
      activeFiltered = gFilteredY;
      activeRmsG = rmsY;
    } else if (selectedAxis == 'Z') {
      activeAxis = 'Z';
      activeFiltered = gFilteredZ;
      activeRmsG = rmsZ;
    } else {
      if (rmsY > activeRmsG) {
        activeAxis = 'Y';
        activeFiltered = gFilteredY;
        activeRmsG = rmsY;
      }
      if (rmsZ > activeRmsG) {
        activeAxis = 'Z';
        activeFiltered = gFilteredZ;
        activeRmsG = rmsZ;
      }
    }

    if (activeAxis != prevActiveAxis) {
      historyHead = 0;
      historyCount = 0;
      prevActiveAxis = activeAxis;
    }

    // 3. Remove any residual frame mean and populate FFT input arrays
    double meanSum = 0.0;
    for (uint16_t i = 0; i < kFftSize; ++i) {
      meanSum += static_cast<double>(activeFiltered[i]);
    }
    const float residualMean = static_cast<float>(meanSum / static_cast<double>(kFftSize));

    for (uint16_t i = 0; i < kFftSize; ++i) {
      gFftReal[i] = activeFiltered[i] - residualMean;
      gFftImag[i] = 0.0f;
    }

    // 4. Apply Hann window (with compensation) and compute 1024-pt FFT
    gFft.windowing(FFTWindow::Hann, FFTDirection::Forward, true);
    gFft.compute(FFTDirection::Forward);
    gFft.complexToMagnitude();

    constexpr uint16_t kHalfSize = kFftSize / 2;
    gSpecHistory[historyHead][0] = 0.0f;
    for (uint16_t k = 1; k < kHalfSize; ++k) {
      gSpecHistory[historyHead][k] = gFftReal[k] / static_cast<float>(kFftSize);
    }

    historyHead = (historyHead + 1) % kMaxAvgFrames;
    if (historyCount < kMaxAvgFrames) {
      ++historyCount;
    }

    // 5. Spectrum averaging (1 / 4 / 8 frames)
    const uint8_t targetAvg = gSpectrumAvgCount;
    const size_t framesToAvg = (historyCount < targetAvg) ? historyCount : targetAvg;

    gAveragedSpec[0] = 0.0f;
    for (uint16_t k = 1; k < kHalfSize; ++k) {
      float sum = 0.0f;
      for (size_t m = 0; m < framesToAvg; ++m) {
        const size_t idx = (historyHead + kMaxAvgFrames - 1 - m) % kMaxAvgFrames;
        sum += gSpecHistory[idx][k];
      }
      gAveragedSpec[k] = sum / static_cast<float>(framesToAvg);
    }

    // 6. Compute ISO 10816 RMS velocity strictly in 10-1000 Hz band
    double sumVelRmsSqMm2s2 = 0.0;
    for (uint16_t k = 1; k < kHalfSize; ++k) {
      const float freqHz = static_cast<float>(k) * kFreqBinWidthHz;
      if (freqHz >= kVelBandMinHz && freqHz <= kVelBandMaxHz) {
        const float ampMs2 = gAveragedSpec[k] * kGravityMs2;
        const float velPeakMmS = (ampMs2 * 1000.0f) / (kTwoPi * freqHz);
        const float velRmsMmS = velPeakMmS / kSqrt2;
        sumVelRmsSqMm2s2 += static_cast<double>(velRmsMmS) * static_cast<double>(velRmsMmS);
      }
    }

    const float rmsVelMmS = sqrtf(static_cast<float>(sumVelRmsSqMm2s2 / static_cast<double>(kHannEnbw)));
    const float rmsAccG = activeRmsG;
    const float rmsAccMs2 = rmsAccG * kGravityMs2;

    // 7. Find top-5 dominant local spectral peaks in [10 Hz .. displayMaxFreq]
    const uint16_t displayMaxFreq = gDisplayMaxFreq;
    FreqPeak topPeaks[kTopFreqCount] = {};
    size_t peakCount = 0;
    for (uint16_t k = 1; k < kHalfSize - 1; ++k) {
      const float center = gAveragedSpec[k];
      const float left = gAveragedSpec[k - 1];
      const float right = gAveragedSpec[k + 1];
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
        if (peakFreq >= kPeakMinFreqHz && peakFreq <= static_cast<float>(displayMaxFreq)) {
          insertTopPeak(topPeaks, peakCount, FreqPeak{peakFreq, center});
        }
      }
    }

    const float domFreqHz = (peakCount > 0) ? topPeaks[0].frequencyHz : 0.0f;
    const float domAmpG = (peakCount > 0) ? topPeaks[0].amplitudeG : 0.0f;
    const float domAmpVelMmS = (domFreqHz >= kPeakMinFreqHz)
                                   ? ((domAmpG * kGravityMs2 * 1000.0f) / (kTwoPi * domFreqHz))
                                   : 0.0f;

    // 8. Publish snapshot using double buffering (lock held only for index swap < 1 us)
    uint8_t curPublished = 0;
    if (xSemaphoreTake(gSnapshotMutex, portMAX_DELAY) == pdTRUE) {
      curPublished = gPublishedIdx;
      xSemaphoreGive(gSnapshotMutex);
    }

    const uint8_t writeIdx = 1U - curPublished;
    WebSnapshot& dst = gSnapshots[writeIdx];
    dst.valid = true;
    dst.frameId = frame.frameId;
    dst.overrunCount = frame.overrunCount;
    dst.selectedAxis = selectedAxis;
    dst.activeAxis = activeAxis;
    dst.avgCount = targetAvg;
    dst.maxFreqHz = displayMaxFreq;
    dst.rmsAccG = rmsAccG;
    dst.rmsAccMs2 = rmsAccMs2;
    dst.rmsVelMmS = rmsVelMmS;
    dst.rms3dG = rmsTotalG;
    dst.rmsX = rmsX;
    dst.rmsY = rmsY;
    dst.rmsZ = rmsZ;
    dst.domFreqHz = domFreqHz;
    dst.domAmpG = domAmpG;
    dst.domAmpVelMmS = domAmpVelMmS;
    dst.peakCount = peakCount;
    memcpy(dst.topPeaks, topPeaks, sizeof(topPeaks));
    memcpy(dst.spectrumG, gAveragedSpec, sizeof(dst.spectrumG));

    if (xSemaphoreTake(gSnapshotMutex, portMAX_DELAY) == pdTRUE) {
      gPublishedIdx = writeIdx;
      xSemaphoreGive(gSnapshotMutex);
    }

    // Print to Serial every ~1.28 s (every 4th frame at 320 ms/frame)
    if (frame.frameId == 1 || (frame.frameId % 4) == 0) {
      Serial.printf(
          "[Frame #%lu] Axis=%c(%c) Avg=%ux Range=10-%uHz | RMS_acc=%.4f g (%.3f m/s^2) | "
          "RMS_vel(10-1000Hz)=%.3f mm/s | Dom=%.2f Hz (%.0f RPM) | OVR=%lu\n",
          static_cast<unsigned long>(frame.frameId),
          activeAxis,
          selectedAxis,
          static_cast<unsigned int>(targetAvg),
          static_cast<unsigned int>(displayMaxFreq),
          rmsAccG,
          rmsAccMs2,
          rmsVelMmS,
          domFreqHz,
          domFreqHz * 60.0f,
          static_cast<unsigned long>(frame.overrunCount));
    }
  }
}

void appendSpecValue(char* buf, size_t cap, size_t& pos, float val) {
  if (pos >= cap) {
    return;
  }
  const long scaled = lroundf(val * 10000.0f);
  int n = 0;
  if (scaled <= 0) {
    n = snprintf(buf + pos, cap - pos, "0");
  } else {
    n = snprintf(buf + pos, cap - pos, "%ld.%04ld", scaled / 10000L, scaled % 10000L);
  }
  if (n > 0) {
    const size_t adv = static_cast<size_t>(n);
    pos = (pos + adv < cap) ? (pos + adv) : (cap - 1);
  }
}

void handleRoot(AsyncWebServerRequest* request) {
  request->send(200, "text/html; charset=utf-8", kWebUiHtml);
}

void handleApiData(AsyncWebServerRequest* request) {
  bool hasData = false;
  if (xSemaphoreTake(gSnapshotMutex, pdMS_TO_TICKS(10)) == pdTRUE) {
    const WebSnapshot& src = gSnapshots[gPublishedIdx];
    if (src.valid) {
      memcpy(&gHttpSnapshot, &src, sizeof(WebSnapshot));
      hasData = true;
    }
    xSemaphoreGive(gSnapshotMutex);
  }

  if (!hasData) {
    request->send(503, "application/json", "{\"error\":\"warming_up\"}");
    return;
  }

  size_t pos = 0;
  const size_t cap = sizeof(gJsonBuffer);
  int n = snprintf(
      gJsonBuffer,
      cap,
      "{\"frame\":%lu,\"ovr\":%lu,\"selectedAxis\":\"%c\",\"activeAxis\":\"%c\","
      "\"avg\":%u,\"maxFreq\":%u,\"rmsAccG\":%.4f,\"rmsAccMs2\":%.4f,"
      "\"rmsVel\":%.4f,\"rms3dG\":%.4f,\"rmsX\":%.4f,\"rmsY\":%.4f,\"rmsZ\":%.4f,"
      "\"domFreq\":%.4f,\"domAmpG\":%.4f,\"domAmpVel\":%.4f,\"peaks\":[",
      static_cast<unsigned long>(gHttpSnapshot.frameId),
      static_cast<unsigned long>(gHttpSnapshot.overrunCount),
      gHttpSnapshot.selectedAxis,
      gHttpSnapshot.activeAxis,
      static_cast<unsigned int>(gHttpSnapshot.avgCount),
      static_cast<unsigned int>(gHttpSnapshot.maxFreqHz),
      gHttpSnapshot.rmsAccG,
      gHttpSnapshot.rmsAccMs2,
      gHttpSnapshot.rmsVelMmS,
      gHttpSnapshot.rms3dG,
      gHttpSnapshot.rmsX,
      gHttpSnapshot.rmsY,
      gHttpSnapshot.rmsZ,
      gHttpSnapshot.domFreqHz,
      gHttpSnapshot.domAmpG,
      gHttpSnapshot.domAmpVelMmS);
  if (n > 0) {
    pos = (static_cast<size_t>(n) < cap) ? static_cast<size_t>(n) : (cap - 1);
  }

  for (size_t i = 0; i < gHttpSnapshot.peakCount && pos < cap - 1; ++i) {
    const float freq = gHttpSnapshot.topPeaks[i].frequencyHz;
    const float ampG = gHttpSnapshot.topPeaks[i].amplitudeG;
    const float vel = (freq >= kPeakMinFreqHz) ? ((ampG * kGravityMs2 * 1000.0f) / (kTwoPi * freq)) : 0.0f;
    n = snprintf(gJsonBuffer + pos,
                 cap - pos,
                 "%s{\"f\":%.4f,\"g\":%.4f,\"v\":%.4f}",
                 (i > 0) ? "," : "",
                 freq,
                 ampG,
                 vel);
    if (n > 0) {
      const size_t adv = static_cast<size_t>(n);
      pos = (pos + adv < cap) ? (pos + adv) : (cap - 1);
    }
  }

  n = snprintf(gJsonBuffer + pos, cap - pos, "],\"spec\":[");
  if (n > 0) {
    const size_t adv = static_cast<size_t>(n);
    pos = (pos + adv < cap) ? (pos + adv) : (cap - 1);
  }

  // Send only bins within the selected range (400 Hz -> 129 bins, 800 Hz -> 257, 1600 Hz -> 512)
  uint16_t binCount =
      static_cast<uint16_t>(static_cast<float>(gHttpSnapshot.maxFreqHz) / kFreqBinWidthHz) + 1U;
  if (binCount > (kFftSize / 2U)) {
    binCount = kFftSize / 2U;
  }

  for (uint16_t k = 0; k < binCount && pos < cap - 4; ++k) {
    if (k > 0) {
      gJsonBuffer[pos++] = ',';
    }
    appendSpecValue(gJsonBuffer, cap, pos, gHttpSnapshot.spectrumG[k]);
  }

  n = snprintf(gJsonBuffer + pos, cap - pos, "]}");
  if (n > 0) {
    const size_t adv = static_cast<size_t>(n);
    pos = (pos + adv < cap) ? (pos + adv) : (cap - 1);
  }
  gJsonBuffer[pos] = '\0';

  AsyncWebServerResponse* response = request->beginResponse(200, "application/json", gJsonBuffer);
  response->addHeader("Cache-Control", "no-store");
  request->send(response);
}

void handleApiAxis(AsyncWebServerRequest* request) {
  String axisArg = request->hasParam("axis") ? request->getParam("axis")->value() : String();
  axisArg.trim();
  axisArg.toUpperCase();
  if (axisArg == "A" || axisArg == "X" || axisArg == "Y" || axisArg == "Z") {
    gSelectedAxis = axisArg.charAt(0);
    request->send(200, "application/json", String("{\"ok\":true,\"axis\":\"") + axisArg + "\"}");
  } else {
    request->send(400, "application/json", "{\"ok\":false,\"error\":\"invalid_axis\"}");
  }
}

void handleApiAvg(AsyncWebServerRequest* request) {
  const int n = request->hasParam("n") ? request->getParam("n")->value().toInt() : 0;
  if (n == 1 || n == 4 || n == 8) {
    gSpectrumAvgCount = static_cast<uint8_t>(n);
    request->send(200, "application/json", String("{\"ok\":true,\"avg\":") + n + "}");
  } else {
    request->send(400, "application/json", "{\"ok\":false,\"error\":\"invalid_avg\"}");
  }
}

void handleApiRange(AsyncWebServerRequest* request) {
  const int maxFreq = request->hasParam("max") ? request->getParam("max")->value().toInt() : 0;
  if (maxFreq == 400 || maxFreq == 800 || maxFreq == 1600) {
    gDisplayMaxFreq = static_cast<uint16_t>(maxFreq);
    request->send(200, "application/json", String("{\"ok\":true,\"maxFreq\":") + maxFreq + "}");
  } else {
    request->send(400, "application/json", "{\"ok\":false,\"error\":\"invalid_range\"}");
  }
}

void startWebInterface() {
  WiFi.mode(WIFI_AP);
  WiFi.softAPConfig(kApIp, kApGateway, kApSubnet);
  const bool apStarted = WiFi.softAP(kApSsid, kApPass, 1, 0, 4);
  WiFi.setSleep(false);

  gServer.on("/", HTTP_GET, handleRoot);
  gServer.on("/favicon.ico", HTTP_GET, [](AsyncWebServerRequest* request) { request->send(204); });
  gServer.on("/api/data", HTTP_GET, handleApiData);
  gServer.on("/api/axis", HTTP_POST, handleApiAxis);
  gServer.on("/api/axis", HTTP_GET, handleApiAxis);
  gServer.on("/api/avg", HTTP_POST, handleApiAvg);
  gServer.on("/api/avg", HTTP_GET, handleApiAvg);
  gServer.on("/api/range", HTTP_POST, handleApiRange);
  gServer.on("/api/range", HTTP_GET, handleApiRange);
  gServer.begin();

  Serial.printf("Async Wi-Fi AP %s (sleep=false): SSID=%s PASS=%s URL=http://%s/\n",
                apStarted ? "started" : "FAILED",
                kApSsid,
                kApPass,
                WiFi.softAPIP().toString().c_str());
}

}  // namespace

void setup() {
  Serial.begin(kSerialBaud);
  delay(200);

  initButterworthHpf10Hz();

  // Explicitly set CS = HIGH and SCK = HIGH before SPI.begin()
  pinMode(kPinAdxlCs, OUTPUT);
  digitalWrite(kPinAdxlCs, HIGH);
  pinMode(kPinSpiSck, OUTPUT);
  digitalWrite(kPinSpiSck, HIGH);
  delay(5);

  SPI.begin(kPinSpiSck, kPinSpiMiso, kPinSpiMosi, -1);
  // Ensure SCK idles HIGH (SPI_MODE3) while CS is HIGH before the first transaction
  SPI.beginTransaction(kAdxlSpiSettings);
  SPI.transfer(0x00);
  SPI.endTransaction();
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

  startWebInterface();
  drainAdxlFifo();
  (void)readAdxlRegister(kRegIntSource);

  // Core 0: Wi-Fi stack + AsyncTCP; Core 1: SPI FIFO acquisition + Butterworth HPF + FFT
  xTaskCreatePinnedToCore(fftAnalysisTask, "FftAnalysis", 6144, nullptr, 2, nullptr, 1);
  xTaskCreatePinnedToCore(collectorTask, "AdxlCollector", 4096, nullptr, 4, nullptr, 1);
}

void loop() {
  vTaskDelay(pdMS_TO_TICKS(1000));
}
