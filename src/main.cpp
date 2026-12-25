#include <Arduino.h>
#include <ESPAsyncWebServer.h>
#include <SPI.h>
#include <WiFi.h>
#include <arduinoFFT.h>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <esp_heap_caps.h>
#include <esp_timer.h>
#include <esp_wifi.h>

#include "web_ui.h"

namespace {

// Wi-Fi Access Point configuration
constexpr char kApSsid[] = "VibroAnalyzer";
constexpr char kApPass[] = "12345678";
constexpr uint8_t kApChannel = 1;
const IPAddress kApIp(192, 168, 4, 1);
const IPAddress kApGateway(192, 168, 4, 1);
const IPAddress kApSubnet(255, 255, 255, 0);

// 4-wire SPI & ADXL345 pin configuration (no INT1 used; FIFO polled every 2 ms = 500 Hz)
constexpr uint8_t kPinSpiSck = 18;
constexpr uint8_t kPinSpiMiso = 19;
constexpr uint8_t kPinSpiMosi = 23;
constexpr uint8_t kPinAdxlCs = 5;

constexpr uint32_t kSpiClockHz = 1000000;
constexpr uint32_t kSerialBaud = 115200;
constexpr uint32_t kFifoPollPeriodMs = 2;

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
constexpr uint8_t kBwRate3200Hz = 0x0F;       // Normal power, 3200 Hz ODR (1600 Hz BW)
constexpr uint8_t kBwRate800Hz = 0x0D;        // Normal power, 800 Hz ODR (400 Hz BW, lower noise)
constexpr uint8_t kDataFormatFullRes4g = 0x09; // 4-wire SPI, FULL_RES=1, +/-4g (3.9 mg/LSB, 256 LSB/g)
constexpr uint8_t kFifoStreamMode = 0x80;     // Stream mode (no watermark interrupt)
constexpr uint8_t kIntOverrunBit = 0x01;
constexpr uint8_t kPowerCtlMeasure = 0x08;
constexpr uint16_t kClipThresholdLsb = 1000;  // Saturation warning threshold in +/-4g FULL_RES mode

constexpr float kAdxlLsbToG = 1.0f / 256.0f;
constexpr float kGravityMs2 = 9.80665f;
constexpr float kTwoPi = 6.28318530717958647692f;
constexpr float kSqrt2 = 1.41421356237309504880f;

// Acquisition, filter & FFT configuration
// 4096-pt FFT with 80 ms update cadence (12.5 fps):
//   - 3200 Hz: hop=256 (93.75% overlap, 1.28 s window, df=0.78125 Hz)
//   - 800 Hz (Hi-Sens in fftTab for 0-200/0-400 Hz): hop=64 (98.44% overlap, 5.12 s window, df=0.1953125 Hz)
constexpr uint16_t kFftSize = 4096;
constexpr uint16_t kHalfFftSize = kFftSize / 2; // 2048
constexpr uint16_t kSampleRateHighHz = 3200U;
constexpr uint16_t kSampleRateLowHz = 800U;
constexpr uint16_t kHopSize3200Hz = 256U;
constexpr uint16_t kHopSize800Hz = 64U;
constexpr uint16_t kMaxHopSize = kHopSize3200Hz;
constexpr uint8_t kMaxHopsPerWindow = kFftSize / kHopSize800Hz; // 64
constexpr float kHpfCutoffHz = 10.0f;
constexpr float kVelBandMinHz = 10.0f;
constexpr float kVelBandMaxHighHz = 1000.0f; // ISO 10816 velocity band at 3200 Hz
constexpr float kVelBandMaxLowHz = 400.0f;   // Nyquist limit at 800 Hz
constexpr float kPeakMinFreqHz = 10.0f;
// Equivalent noise bandwidth factor for 4-term Blackman-Harris window
constexpr float kBlackmanHarrisEnbw = 2.00435f;
constexpr size_t kTopFreqCount = 5;
constexpr size_t kBufferCount = 4;
constexpr size_t kMaxAvgFrames = 4; // 1x / 2x / 4x
constexpr uint16_t kMaxWebSpecPoints = 260;
constexpr uint16_t kWebSpecBins = 257; // DC + 256 decimated bins (<= kMaxWebSpecPoints)

// On-ESP32 ring buffer of high-rate 1x resonance points (80 ms/hop -> 48 pts = 3.84 s)
constexpr uint8_t kResRingSize = 48;
constexpr uint8_t kMaxBatchResPoints = 32;
constexpr uint16_t kResMaxFreqMin = 25;
constexpr uint16_t kResMaxFreqMax = 400;

// Fixed-point scaling for compact DRAM footprint without losing ADXL345 resolution
constexpr float kSlidingScale = 2048.0f; // 0.488 mg/LSB, +/-16g range in int16_t
constexpr float kSlidingInvScale = 1.0f / kSlidingScale;
constexpr float kSpecScale = 12000.0f;   // 0.000083 g/LSB, max 5.46 g in uint16_t
constexpr float kSpecInvScale = 1.0f / kSpecScale;

const SPISettings kAdxlSpiSettings(kSpiClockHz, MSBFIRST, SPI_MODE3);

struct TriAxialBuffer {
  int16_t x[kMaxHopSize];
  int16_t y[kMaxHopSize];
  int16_t z[kMaxHopSize];
};

struct SampleFrame {
  uint8_t bufferIndex;
  uint32_t frameId;
  uint32_t overrunCount;
  uint16_t maxAbsRaw;
  uint16_t sampleRateHz;
  float measuredSampleRateHz;
  uint16_t hopSize;
  bool rateReset;
};

struct FreqPeak {
  float frequencyHz;
  float amplitudeG;
};

struct ResPoint1x {
  uint32_t frameId;
  float freqHz;
  float ampG;
  float ampVelMmS;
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
  bool clip;
  uint16_t peakRawLsb;
  uint32_t frameId;
  uint32_t overrunCount;
  char selectedAxis;
  char activeAxis;
  uint8_t avgCount;
  uint16_t maxFreqHz;
  uint16_t sampleRateHz;
  float measuredSampleRateHz;
  uint16_t velMaxHz;
  uint16_t specCount;
  float fftBinWidthHz;
  float specStepHz;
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
  float spectrumG[kMaxWebSpecPoints];
};

// Static buffers for acquisition and AsyncWebServer; large DSP work buffers allocated once at boot
TriAxialBuffer gSampleBuffers[kBufferCount];
int16_t* gSlidingX = nullptr;
int16_t* gSlidingY = nullptr;
int16_t* gSlidingZ = nullptr;
float* gFftReal = nullptr;
float* gFftImag = nullptr;
uint16_t* gSpecHistory = nullptr; // Flat [kMaxAvgFrames * kHalfFftSize]
double gHopSumSqX[kMaxHopsPerWindow] = {};
double gHopSumSqY[kMaxHopsPerWindow] = {};
double gHopSumSqZ[kMaxHopsPerWindow] = {};
uint16_t gHopMaxAbs[kMaxHopsPerWindow] = {};

BiquadHpfCoeffs gHpfCoeffs = {};
BiquadHpfState gHpfX = {};
BiquadHpfState gHpfY = {};
BiquadHpfState gHpfZ = {};

WebSnapshot gWorkSnapshot = {};
WebSnapshot gWebSnapshot = {};
WebSnapshot gHttpSnapshot = {};
ResPoint1x gResRing[kResRingSize] = {};
uint8_t gResRingHead = 0;
uint8_t gResRingCount = 0;
ResPoint1x gHttpResBatch[kMaxBatchResPoints] = {};
char gJsonBuffers[2][4096];
uint8_t gJsonBufIdx = 0;

AsyncWebServer gServer(80);

QueueHandle_t gFreeBufferQueue = nullptr;
QueueHandle_t gReadyFrameQueue = nullptr;
SemaphoreHandle_t gSnapshotMutex = nullptr;

volatile char gSelectedAxis = 'A';       // 'A'=Auto, 'X', 'Y', 'Z'
volatile uint8_t gSpectrumAvgCount = 1;  // 1, 2, 4
volatile uint16_t gDisplayMaxFreq = 1600; // 200, 400, 800, 1600
volatile uint16_t gResMax1xFreq = 100;    // 25..400 Hz for 1x ring buffer extraction
volatile bool gResonanceTabActive = false; // true keeps fast 3200 Hz mode unchanged
volatile bool gWarmupActive = true;
volatile uint16_t gWarmupFs = kSampleRateHighHz;
volatile uint8_t gWarmupPct = 0;
double gClockScale = 1.0; // Estimated ADXL345 real_ODR / nominal_ODR vs ESP32 quartz

inline uint16_t getDesiredSampleRateHz() {
  if (gResonanceTabActive) {
    return kSampleRateHighHz;
  }
  return (gDisplayMaxFreq <= 400U) ? kSampleRateLowHz : kSampleRateHighHz;
}

inline uint16_t absRaw16(int16_t v) {
  const int32_t wide = static_cast<int32_t>(v);
  return static_cast<uint16_t>((wide < 0) ? -wide : wide);
}

void initButterworthHpf10Hz(double sampleRateHz) {
  constexpr double kPi = 3.14159265358979323846;
  const double omega = (2.0 * kPi * static_cast<double>(kHpfCutoffHz)) / sampleRateHz;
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

double filterAxisHop(const int16_t* rawHop, int16_t* dstSlidingSlot, uint16_t hopSize, BiquadHpfState& state) {
  double sumSqG = 0.0;
  for (uint16_t i = 0; i < hopSize; ++i) {
    const double x0 = static_cast<double>(rawHop[i]) * static_cast<double>(kAdxlLsbToG);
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

    long scaled = lroundf(static_cast<float>(y0) * kSlidingScale);
    if (scaled > 32767L) {
      scaled = 32767L;
    } else if (scaled < -32767L) {
      scaled = -32767L;
    }
    dstSlidingSlot[i] = static_cast<int16_t>(scaled);
    sumSqG += y0 * y0;
  }

  return sumSqG;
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
  writeAdxlRegister(kRegDataFormat, kDataFormatFullRes4g);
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

  if (regBwRate != kBwRate3200Hz || regDataFmt != kDataFormatFullRes4g ||
      regFifoCtl != kFifoStreamMode || regPwrCtl != kPowerCtlMeasure) {
    Serial.printf(
        "ADXL345 REG ERROR: BW_RATE=0x%02X(0x%02X) DATA_FMT=0x%02X(0x%02X) "
        "FIFO_CTL=0x%02X(0x%02X) PWR=0x%02X(0x%02X)\n",
        regBwRate, kBwRate3200Hz, regDataFmt, kDataFormatFullRes4g,
        regFifoCtl, kFifoStreamMode, regPwrCtl, kPowerCtlMeasure);
    return false;
  }

  Serial.printf(
      "ADXL345 4-wire SPI OK (clk=%lu Hz, DEVID=0x%02X, BW_RATE=0x%02X, DATA_FMT=0x%02X +/-4g FULL_RES, "
      "FIFO_CTL=0x%02X, HPF=%.0f Hz, CLIP>=%u LSB)\n",
      static_cast<unsigned long>(kSpiClockHz),
      devid,
      regBwRate,
      regDataFmt,
      regFifoCtl,
      kHpfCutoffHz,
      static_cast<unsigned int>(kClipThresholdLsb));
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

  uint16_t activeSampleRateHz = kSampleRateHighHz;
  uint16_t activeHopSize = kHopSize3200Hz;
  bool pendingRateReset = false;

  // Quartz-based ADXL345 ODR auto-calibration state
  bool rateAnchorSet = false;
  int64_t rateWindowStartUs = 0;
  uint32_t rateWindowSamples = 0;
  uint32_t rateWindowOverruns = 0;
  double measuredFs = static_cast<double>(kSampleRateHighHz);
  bool rateCalibrated = false;

  size_t sampleIdx = 0;
  uint32_t frameId = 0;
  uint32_t overrunCount = 0;
  uint16_t maxAbsRaw = 0;
  TickType_t lastWakeTime = xTaskGetTickCount();

  for (;;) {
    vTaskDelayUntil(&lastWakeTime, pdMS_TO_TICKS(kFifoPollPeriodMs));

    const uint16_t desiredRate = getDesiredSampleRateHz();
    if (desiredRate != activeSampleRateHz) {
      const uint8_t bwRateReg = (desiredRate == kSampleRateLowHz) ? kBwRate800Hz : kBwRate3200Hz;
      writeAdxlRegister(kRegPowerCtl, 0x00);
      writeAdxlRegister(kRegBwRate, bwRateReg);
      drainAdxlFifo();
      writeAdxlRegister(kRegPowerCtl, kPowerCtlMeasure);
      drainAdxlFifo();
      (void)readAdxlRegister(kRegIntSource);

      activeSampleRateHz = desiredRate;
      activeHopSize = (desiredRate == kSampleRateLowHz) ? kHopSize800Hz : kHopSize3200Hz;
      sampleIdx = 0;
      overrunCount = 0;
      maxAbsRaw = 0;
      pendingRateReset = true;
      rateAnchorSet = false;
      rateWindowSamples = 0;
      rateWindowOverruns = 0;
      rateCalibrated = false;
      measuredFs = static_cast<double>(desiredRate) * gClockScale;
      gWarmupActive = true;
      gWarmupFs = desiredRate;
      gWarmupPct = 0;
      Serial.printf("ADXL345 ODR -> %u Hz (BW_RATE=0x%02X, hop=%u = 80 ms, estFS=%.1f Hz)\n",
                    static_cast<unsigned int>(desiredRate),
                    static_cast<unsigned int>(bwRateReg),
                    static_cast<unsigned int>(activeHopSize),
                    measuredFs);
      continue;
    }

    const uint8_t intSource = readAdxlRegister(kRegIntSource);
    if ((intSource & kIntOverrunBit) != 0) {
      ++overrunCount;
      ++rateWindowOverruns;
    }

    uint8_t entries = readAdxlRegister(kRegFifoStatus) & 0x3F;
    while (entries > 0) {
      for (uint8_t i = 0; i < entries; ++i) {
        int16_t rawX = 0;
        int16_t rawY = 0;
        int16_t rawZ = 0;
        readAdxlFifoSampleXYZ(rawX, rawY, rawZ);
        ++rateWindowSamples;

        const uint16_t ax = absRaw16(rawX);
        const uint16_t ay = absRaw16(rawY);
        const uint16_t az = absRaw16(rawZ);
        if (ax > maxAbsRaw) maxAbsRaw = ax;
        if (ay > maxAbsRaw) maxAbsRaw = ay;
        if (az > maxAbsRaw) maxAbsRaw = az;

        TriAxialBuffer& buf = gSampleBuffers[activeBufIdx];
        buf.x[sampleIdx] = rawX;
        buf.y[sampleIdx] = rawY;
        buf.z[sampleIdx] = rawZ;
        ++sampleIdx;

        if (sampleIdx == activeHopSize) {
          SampleFrame frame{activeBufIdx,
                            ++frameId,
                            overrunCount,
                            maxAbsRaw,
                            activeSampleRateHz,
                            static_cast<float>(measuredFs),
                            activeHopSize,
                            pendingRateReset};
          pendingRateReset = false;
          uint8_t nextBufIdx = activeBufIdx;
          if (xQueueReceive(gFreeBufferQueue, &nextBufIdx, 0) == pdTRUE) {
            xQueueSend(gReadyFrameQueue, &frame, 0);
            activeBufIdx = nextBufIdx;
          }
          sampleIdx = 0;
          overrunCount = 0;
          maxAbsRaw = 0;
        }
      }
      entries = readAdxlRegister(kRegFifoStatus) & 0x3F;
    }

    // FIFO is now drained: update quartz-referenced real ODR measurement
    const int64_t nowUs = esp_timer_get_time();
    if (!rateAnchorSet) {
      rateAnchorSet = true;
      rateWindowStartUs = nowUs;
      rateWindowSamples = 0;
      rateWindowOverruns = 0;
    } else if (rateWindowOverruns > 0) {
      rateWindowStartUs = nowUs;
      rateWindowSamples = 0;
      rateWindowOverruns = 0;
    } else {
      const int64_t dtUs = nowUs - rateWindowStartUs;
      if ((!rateCalibrated && dtUs >= 1000000LL) || (dtUs >= 2000000LL)) {
        const double instFs = (static_cast<double>(rateWindowSamples) * 1000000.0) / static_cast<double>(dtUs);
        const double nomFs = static_cast<double>(activeSampleRateHz);
        if (instFs >= nomFs * 0.85 && instFs <= nomFs * 1.15) {
          if (!rateCalibrated) {
            measuredFs = instFs;
            rateCalibrated = true;
          } else {
            measuredFs = 0.85 * measuredFs + 0.15 * instFs;
          }
          gClockScale = measuredFs / nomFs;
        }
        rateWindowStartUs = nowUs;
        rateWindowSamples = 0;
        rateWindowOverruns = 0;
      }
    }
  }
}

void fftAnalysisTask(void* /*param*/) {
  // Precompile 2048 symmetric Blackman-Harris window weights once (avoids 6144 cos() calls every 80 ms)
  ArduinoFFT<float> fft(gFftReal, gFftImag, kFftSize, static_cast<float>(kSampleRateHighHz), true);
  SampleFrame frame{};
  uint16_t curSampleRateHz = kSampleRateHighHz;
  uint8_t hopSlot = 0;
  uint8_t hopsFilled = 0;

  size_t historyHead = 0;
  size_t historyCount = 0;
  char prevActiveAxis = '\0';

  for (;;) {
    if (xQueueReceive(gReadyFrameQueue, &frame, portMAX_DELAY) != pdTRUE) {
      continue;
    }

    // Handle dynamic ODR switch (3200 <-> 800 Hz): recompute HPF and clear sliding history cleanly
    if (frame.rateReset || frame.sampleRateHz != curSampleRateHz) {
      curSampleRateHz = frame.sampleRateHz;
      initButterworthHpf10Hz(static_cast<double>(curSampleRateHz));
      gHpfX = {};
      gHpfY = {};
      gHpfZ = {};
      hopSlot = 0;
      hopsFilled = 0;
      historyHead = 0;
      historyCount = 0;
      memset(gSlidingX, 0, kFftSize * sizeof(int16_t));
      memset(gSlidingY, 0, kFftSize * sizeof(int16_t));
      memset(gSlidingZ, 0, kFftSize * sizeof(int16_t));
      memset(gHopSumSqX, 0, sizeof(gHopSumSqX));
      memset(gHopSumSqY, 0, sizeof(gHopSumSqY));
      memset(gHopSumSqZ, 0, sizeof(gHopSumSqZ));
      memset(gHopMaxAbs, 0, sizeof(gHopMaxAbs));
      gWarmupActive = true;
      gWarmupFs = curSampleRateHz;
      gWarmupPct = 0;
      if (xSemaphoreTake(gSnapshotMutex, portMAX_DELAY) == pdTRUE) {
        gWebSnapshot.valid = false;
        gResRingHead = 0;
        gResRingCount = 0;
        xSemaphoreGive(gSnapshotMutex);
      }
    }

    const uint16_t curHopSize = frame.hopSize;
    const uint8_t curHopsPerWindow = static_cast<uint8_t>(kFftSize / curHopSize);
    const float curMeasuredFs = (frame.measuredSampleRateHz > 100.0f)
                                    ? frame.measuredSampleRateHz
                                    : static_cast<float>(curSampleRateHz);
    const float curBinWidthHz = curMeasuredFs / static_cast<float>(kFftSize);
    const float velBandMaxHz = (curSampleRateHz == kSampleRateLowHz) ? kVelBandMaxLowHz : kVelBandMaxHighHz;

    // 1. Apply continuous 10 Hz 2nd-order Butterworth HPF to incoming hop (80 ms at both rates)
    const TriAxialBuffer& buf = gSampleBuffers[frame.bufferIndex];
    const size_t slotOffset = static_cast<size_t>(hopSlot) * curHopSize;
    gHopSumSqX[hopSlot] = filterAxisHop(buf.x, gSlidingX + slotOffset, curHopSize, gHpfX);
    gHopSumSqY[hopSlot] = filterAxisHop(buf.y, gSlidingY + slotOffset, curHopSize, gHpfY);
    gHopSumSqZ[hopSlot] = filterAxisHop(buf.z, gSlidingZ + slotOffset, curHopSize, gHpfZ);
    gHopMaxAbs[hopSlot] = frame.maxAbsRaw;

    // Release raw sample buffer back to collector immediately
    xQueueSend(gFreeBufferQueue, &frame.bufferIndex, portMAX_DELAY);

    hopSlot = static_cast<uint8_t>((hopSlot + 1U) % curHopsPerWindow);
    if (hopsFilled < curHopsPerWindow) {
      ++hopsFilled;
    }
    if (hopsFilled < curHopsPerWindow) {
      gWarmupActive = true;
      gWarmupFs = curSampleRateHz;
      gWarmupPct = static_cast<uint8_t>((static_cast<uint16_t>(hopsFilled) * 100U) / curHopsPerWindow);
      continue;
    }
    gWarmupActive = false;
    gWarmupPct = 100U;

    // 2. Compute 4096-sample RMS per axis and peak raw amplitude for CLIP detection
    double sumSqX = 0.0;
    double sumSqY = 0.0;
    double sumSqZ = 0.0;
    uint16_t windowMaxAbsRaw = 0;
    for (uint8_t h = 0; h < curHopsPerWindow; ++h) {
      sumSqX += gHopSumSqX[h];
      sumSqY += gHopSumSqY[h];
      sumSqZ += gHopSumSqZ[h];
      if (gHopMaxAbs[h] > windowMaxAbsRaw) {
        windowMaxAbsRaw = gHopMaxAbs[h];
      }
    }

    const float rmsX = sqrtf(static_cast<float>(sumSqX / static_cast<double>(kFftSize)));
    const float rmsY = sqrtf(static_cast<float>(sumSqY / static_cast<double>(kFftSize)));
    const float rmsZ = sqrtf(static_cast<float>(sumSqZ / static_cast<double>(kFftSize)));
    const float rmsTotalG = sqrtf(rmsX * rmsX + rmsY * rmsY + rmsZ * rmsZ);
    const bool isClip = (windowMaxAbsRaw >= kClipThresholdLsb);

    // 3. Select active axis (Auto or Manual X/Y/Z)
    const char selectedAxis = gSelectedAxis;
    char activeAxis = 'X';
    const int16_t* activeSliding = gSlidingX;
    float activeRmsG = rmsX;

    if (selectedAxis == 'X') {
      activeAxis = 'X';
      activeSliding = gSlidingX;
      activeRmsG = rmsX;
    } else if (selectedAxis == 'Y') {
      activeAxis = 'Y';
      activeSliding = gSlidingY;
      activeRmsG = rmsY;
    } else if (selectedAxis == 'Z') {
      activeAxis = 'Z';
      activeSliding = gSlidingZ;
      activeRmsG = rmsZ;
    } else {
      if (rmsY > activeRmsG) {
        activeAxis = 'Y';
        activeSliding = gSlidingY;
        activeRmsG = rmsY;
      }
      if (rmsZ > activeRmsG) {
        activeAxis = 'Z';
        activeSliding = gSlidingZ;
        activeRmsG = rmsZ;
      }
    }

    if (activeAxis != prevActiveAxis) {
      historyHead = 0;
      historyCount = 0;
      prevActiveAxis = activeAxis;
    }

    // 4. Copy 4096 chronological samples from ring buffer into hardware-float FFT arrays
    const size_t startIdx = static_cast<size_t>(hopSlot) * curHopSize;
    float meanSum = 0.0f;
    for (uint16_t i = 0; i < kFftSize; ++i) {
      const size_t idx = (startIdx + i) & (kFftSize - 1U);
      const float val = static_cast<float>(activeSliding[idx]) * kSlidingInvScale;
      gFftReal[i] = val;
      meanSum += val;
    }
    const float residualMean = meanSum / static_cast<float>(kFftSize);
    for (uint16_t i = 0; i < kFftSize; ++i) {
      gFftReal[i] -= residualMean;
      gFftImag[i] = 0.0f;
    }

    // 5. Compute 4096-pt Blackman-Harris FFT completely lock-free (no mutex held)
    fft.windowing(FFTWindow::Blackman_Harris, FFTDirection::Forward, true);
    fft.compute(FFTDirection::Forward);
    fft.complexToMagnitude();

    // Note: arduinoFFT v2.0.4 _WindowCompensationFactors already includes the *2 single-sided factor,
    // so vReal[k] / kFftSize yields the true one-sided peak amplitude in g.
    uint16_t* const curSpecSlot = gSpecHistory + (historyHead * kHalfFftSize);
    curSpecSlot[0] = 0U;
    for (uint16_t k = 1; k < kHalfFftSize; ++k) {
      const float ampG = gFftReal[k] / static_cast<float>(kFftSize);
      long scaled = lroundf(ampG * kSpecScale);
      if (scaled <= 0L) {
        curSpecSlot[k] = 0U;
      } else if (scaled >= 65535L) {
        curSpecSlot[k] = 65535U;
      } else {
        curSpecSlot[k] = static_cast<uint16_t>(scaled);
      }
    }

    historyHead = (historyHead + 1U) % kMaxAvgFrames;
    if (historyCount < kMaxAvgFrames) {
      ++historyCount;
    }

    // 6. Average 1 / 2 / 4 spectrum frames reusing gFftImag as float scratch buffer
    const uint8_t targetAvg = gSpectrumAvgCount;
    const size_t framesToAvg = (historyCount < targetAvg) ? historyCount : targetAvg;
    const float invFrames = 1.0f / static_cast<float>(framesToAvg);
    float* const avgSpec = gFftImag;

    avgSpec[0] = 0.0f;
    for (uint16_t k = 1; k < kHalfFftSize; ++k) {
      uint32_t sum = 0;
      for (size_t m = 0; m < framesToAvg; ++m) {
        const size_t idx = (historyHead + kMaxAvgFrames - 1U - m) % kMaxAvgFrames;
        sum += gSpecHistory[idx * kHalfFftSize + k];
      }
      avgSpec[k] = static_cast<float>(sum) * invFrames * kSpecInvScale;
    }

    // 7. Compute ISO 10816 RMS velocity strictly in [10 .. velBandMaxHz]
    float sumVelRmsSq = 0.0f;
    for (uint16_t k = 1; k < kHalfFftSize; ++k) {
      const float freqHz = static_cast<float>(k) * curBinWidthHz;
      if (freqHz >= kVelBandMinHz && freqHz <= velBandMaxHz) {
        const float ampMs2 = avgSpec[k] * kGravityMs2;
        const float velPeakMmS = (ampMs2 * 1000.0f) / (kTwoPi * freqHz);
        const float velRmsMmS = velPeakMmS / kSqrt2;
        sumVelRmsSq += velRmsMmS * velRmsMmS;
      }
    }

    const float rmsVelMmS = sqrtf(sumVelRmsSq / kBlackmanHarrisEnbw);
    const float rmsAccG = activeRmsG;
    const float rmsAccMs2 = rmsAccG * kGravityMs2;

    // 8. Find top-5 dominant local spectral peaks in [10 Hz .. displayMaxFreq] at full FFT resolution
    const uint16_t displayMaxFreq = gDisplayMaxFreq;
    FreqPeak topPeaks[kTopFreqCount] = {};
    size_t peakCount = 0;
    for (uint16_t k = 1; k < kHalfFftSize - 1; ++k) {
      const float center = avgSpec[k];
      const float left = avgSpec[k - 1];
      const float right = avgSpec[k + 1];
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
        const float peakFreq = (static_cast<float>(k) + delta) * curBinWidthHz;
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

    // 8b. Extract dominant 1x resonance point in [10 Hz .. gResMax1xFreq] at full FFT resolution
    const uint16_t resMaxFreq = gResMax1xFreq;
    uint16_t resMaxBin = static_cast<uint16_t>(static_cast<float>(resMaxFreq) / curBinWidthHz);
    if (resMaxBin >= kHalfFftSize - 1U) {
      resMaxBin = kHalfFftSize - 2U;
    }
    uint16_t resBestK = 0U;
    float resBestAmp = 0.0f;
    for (uint16_t k = 1U; k <= resMaxBin; ++k) {
      const float freqHz = static_cast<float>(k) * curBinWidthHz;
      if (freqHz < kPeakMinFreqHz) {
        continue;
      }
      const float center = avgSpec[k];
      if (center > avgSpec[k - 1U] && center >= avgSpec[k + 1U] && center > resBestAmp) {
        resBestAmp = center;
        resBestK = k;
      }
    }
    if (resBestK == 0U) {
      for (uint16_t k = 1U; k <= resMaxBin; ++k) {
        const float freqHz = static_cast<float>(k) * curBinWidthHz;
        if (freqHz >= kPeakMinFreqHz && avgSpec[k] > resBestAmp) {
          resBestAmp = avgSpec[k];
          resBestK = k;
        }
      }
    }
    float resFreqHz = 0.0f;
    float resAmpG = 0.0f;
    float resAmpVelMmS = 0.0f;
    if (resBestK > 0U && resBestAmp > 0.0f) {
      const float left = avgSpec[resBestK - 1U];
      const float center = avgSpec[resBestK];
      const float right = avgSpec[resBestK + 1U];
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
      resFreqHz = (static_cast<float>(resBestK) + delta) * curBinWidthHz;
      if (resFreqHz < kPeakMinFreqHz) {
        resFreqHz = kPeakMinFreqHz;
      } else if (resFreqHz > static_cast<float>(resMaxFreq)) {
        resFreqHz = static_cast<float>(resMaxFreq);
      }
      resAmpG = resBestAmp;
      resAmpVelMmS = (resAmpG * kGravityMs2 * 1000.0f) / (kTwoPi * resFreqHz);
    }
    const ResPoint1x curResPt{frame.frameId, resFreqHz, resAmpG, resAmpVelMmS};

    // 9. Peak-preserving decimation to <= 260 points (257 bins) for the selected frequency range
    const uint16_t rawBins = static_cast<uint16_t>(lroundf(static_cast<float>(displayMaxFreq) / curBinWidthHz));
    const uint16_t binStep = (rawBins <= 256U) ? 1U : static_cast<uint16_t>((rawBins + 255U) / 256U);

    gWorkSnapshot.valid = true;
    gWorkSnapshot.clip = isClip;
    gWorkSnapshot.peakRawLsb = windowMaxAbsRaw;
    gWorkSnapshot.frameId = frame.frameId;
    gWorkSnapshot.overrunCount = frame.overrunCount;
    gWorkSnapshot.selectedAxis = selectedAxis;
    gWorkSnapshot.activeAxis = activeAxis;
    gWorkSnapshot.avgCount = targetAvg;
    gWorkSnapshot.maxFreqHz = displayMaxFreq;
    gWorkSnapshot.sampleRateHz = curSampleRateHz;
    gWorkSnapshot.measuredSampleRateHz = curMeasuredFs;
    gWorkSnapshot.velMaxHz = static_cast<uint16_t>(velBandMaxHz);
    gWorkSnapshot.specCount = kWebSpecBins;
    gWorkSnapshot.fftBinWidthHz = curBinWidthHz;
    gWorkSnapshot.specStepHz = curBinWidthHz * static_cast<float>(binStep);
    gWorkSnapshot.rmsAccG = rmsAccG;
    gWorkSnapshot.rmsAccMs2 = rmsAccMs2;
    gWorkSnapshot.rmsVelMmS = rmsVelMmS;
    gWorkSnapshot.rms3dG = rmsTotalG;
    gWorkSnapshot.rmsX = rmsX;
    gWorkSnapshot.rmsY = rmsY;
    gWorkSnapshot.rmsZ = rmsZ;
    gWorkSnapshot.domFreqHz = domFreqHz;
    gWorkSnapshot.domAmpG = domAmpG;
    gWorkSnapshot.domAmpVelMmS = domAmpVelMmS;
    gWorkSnapshot.peakCount = peakCount;
    memcpy(gWorkSnapshot.topPeaks, topPeaks, sizeof(topPeaks));

    gWorkSnapshot.spectrumG[0] = 0.0f;
    for (uint16_t i = 1; i < kWebSpecBins; ++i) {
      const uint16_t kStart = (i == 1U) ? 1U : static_cast<uint16_t>(i * binStep - (binStep / 2U));
      if (kStart >= kHalfFftSize) {
        gWorkSnapshot.spectrumG[i] = 0.0f;
        continue;
      }
      uint16_t kEnd = static_cast<uint16_t>(i * binStep + ((binStep - 1U) / 2U));
      if (kEnd >= kHalfFftSize) {
        kEnd = kHalfFftSize - 1U;
      }
      float maxBinG = 0.0f;
      for (uint16_t k = kStart; k <= kEnd; ++k) {
        if (avgSpec[k] > maxBinG) {
          maxBinG = avgSpec[k];
        }
      }
      gWorkSnapshot.spectrumG[i] = maxBinG;
    }

    // 10. Copy finished snapshot into web buffer and push 1x point to ring buffer under mutex (< 0.1 ms)
    if (xSemaphoreTake(gSnapshotMutex, portMAX_DELAY) == pdTRUE) {
      memcpy(&gWebSnapshot, &gWorkSnapshot, sizeof(WebSnapshot));
      gResRing[gResRingHead] = curResPt;
      gResRingHead = static_cast<uint8_t>((gResRingHead + 1U) % kResRingSize);
      if (gResRingCount < kResRingSize) {
        ++gResRingCount;
      }
      xSemaphoreGive(gSnapshotMutex);
    }

    // Print to Serial every ~1.28 s (every 16th hop at 80 ms/hop)
    if (frame.frameId == curHopsPerWindow || (frame.frameId % 16U) == 0U) {
      Serial.printf(
          "[Frame #%lu] FS=%.1fHz(nom %u) Axis=%c(%c) Avg=%ux Range=0-%uHz | RMS_acc=%.4f g (%.3f m/s^2) | "
          "RMS_vel(10-%uHz)=%.3f mm/s | Dom=%.2f Hz (%.0f RPM) | PeakRaw=%u%s | OVR=%lu\n",
          static_cast<unsigned long>(frame.frameId),
          curMeasuredFs,
          static_cast<unsigned int>(curSampleRateHz),
          activeAxis,
          selectedAxis,
          static_cast<unsigned int>(targetAvg),
          static_cast<unsigned int>(displayMaxFreq),
          rmsAccG,
          rmsAccMs2,
          static_cast<unsigned int>(velBandMaxHz),
          rmsVelMmS,
          domFreqHz,
          domFreqHz * 60.0f,
          static_cast<unsigned int>(windowMaxAbsRaw),
          isClip ? " [CLIP]" : "",
          static_cast<unsigned long>(frame.overrunCount));
    }
  }
}

void appendSpecValue(char* buf, size_t cap, size_t& pos, float val) {
  if (pos >= cap) {
    return;
  }
  int n = 0;
  if (val > 0.0f && val < 0.01f) {
    const long scaled = lroundf(val * 100000.0f);
    if (scaled <= 0L) {
      n = snprintf(buf + pos, cap - pos, "0");
    } else {
      n = snprintf(buf + pos, cap - pos, "%ld.%05ld", scaled / 100000L, scaled % 100000L);
    }
  } else {
    const long scaled = lroundf(val * 10000.0f);
    if (scaled <= 0L) {
      n = snprintf(buf + pos, cap - pos, "0");
    } else {
      n = snprintf(buf + pos, cap - pos, "%ld.%04ld", scaled / 10000L, scaled % 10000L);
    }
  }
  if (n > 0) {
    const size_t adv = static_cast<size_t>(n);
    pos = (pos + adv < cap) ? (pos + adv) : (cap - 1);
  }
}

void handleRoot(AsyncWebServerRequest* request) {
  AsyncWebServerResponse* response = request->beginResponse(
      200,
      "text/html; charset=utf-8",
      reinterpret_cast<const uint8_t*>(kWebUiHtml),
      sizeof(kWebUiHtml) - 1U);
  response->addHeader("Cache-Control", "no-store");
  request->send(response);
}

void handleApiData(AsyncWebServerRequest* request) {
  uint32_t sinceFrame = 0U;
  if (request->hasParam("since")) {
    sinceFrame = static_cast<uint32_t>(strtoul(request->getParam("since")->value().c_str(), nullptr, 10));
  }

  bool hasData = false;
  uint8_t batchCount = 0U;
  if (xSemaphoreTake(gSnapshotMutex, pdMS_TO_TICKS(10)) == pdTRUE) {
    if (gWebSnapshot.valid) {
      memcpy(&gHttpSnapshot, &gWebSnapshot, sizeof(WebSnapshot));
      hasData = true;

      if (gResRingCount > 0U) {
        const uint8_t newestIdx = static_cast<uint8_t>((gResRingHead + kResRingSize - 1U) % kResRingSize);
        const uint32_t newestId = gResRing[newestIdx].frameId;
        if (sinceFrame == 0U || sinceFrame > newestId) {
          gHttpResBatch[0] = gResRing[newestIdx];
          batchCount = 1U;
        } else if (sinceFrame < newestId) {
          const uint8_t startIdx = static_cast<uint8_t>((gResRingHead + kResRingSize - gResRingCount) % kResRingSize);
          uint8_t matchCount = 0U;
          for (uint8_t i = 0U; i < gResRingCount; ++i) {
            const uint8_t idx = static_cast<uint8_t>((startIdx + i) % kResRingSize);
            if (gResRing[idx].frameId > sinceFrame) {
              ++matchCount;
            }
          }
          const uint8_t toTake = (matchCount > kMaxBatchResPoints) ? kMaxBatchResPoints : matchCount;
          const uint8_t skip = static_cast<uint8_t>(gResRingCount - toTake);
          for (uint8_t i = 0U; i < toTake; ++i) {
            const uint8_t idx = static_cast<uint8_t>((startIdx + skip + i) % kResRingSize);
            gHttpResBatch[i] = gResRing[idx];
          }
          batchCount = toTake;
        }
      }
    }
    xSemaphoreGive(gSnapshotMutex);
  }

  if (gWarmupActive || !hasData) {
    char resp[160];
    snprintf(resp,
             sizeof(resp),
             "{\"warmingUp\":true,\"fs\":%u,\"warmupPct\":%u,\"maxFreq\":%u,\"selectedAxis\":\"%c\",\"avg\":%u}",
             static_cast<unsigned int>(gWarmupFs),
             static_cast<unsigned int>(gWarmupPct),
             static_cast<unsigned int>(gDisplayMaxFreq),
             gSelectedAxis,
             static_cast<unsigned int>(gSpectrumAvgCount));
    AsyncWebServerResponse* response = request->beginResponse(200, "application/json", resp);
    response->addHeader("Cache-Control", "no-store");
    request->send(response);
    return;
  }

  char* jsonBuf = gJsonBuffers[gJsonBufIdx];
  gJsonBufIdx ^= 1U;
  const size_t cap = sizeof(gJsonBuffers[0]);
  size_t pos = 0;

  int n = snprintf(
      jsonBuf,
      cap,
      "{\"frame\":%lu,\"ovr\":%lu,\"clip\":%s,\"peakRaw\":%u,"
      "\"selectedAxis\":\"%c\",\"activeAxis\":\"%c\",\"avg\":%u,\"maxFreq\":%u,"
      "\"fs\":%u,\"fsReal\":%.2f,\"fftDf\":%.5f,\"velMaxHz\":%u,\"resMax\":%u,\"df\":%.5f,"
      "\"rmsAccG\":%.4f,\"rmsAccMs2\":%.4f,"
      "\"rmsVel\":%.4f,\"rms3dG\":%.4f,\"rmsX\":%.4f,\"rmsY\":%.4f,\"rmsZ\":%.4f,"
      "\"domFreq\":%.4f,\"domAmpG\":%.5f,\"domAmpVel\":%.4f,\"peaks\":[",
      static_cast<unsigned long>(gHttpSnapshot.frameId),
      static_cast<unsigned long>(gHttpSnapshot.overrunCount),
      gHttpSnapshot.clip ? "true" : "false",
      static_cast<unsigned int>(gHttpSnapshot.peakRawLsb),
      gHttpSnapshot.selectedAxis,
      gHttpSnapshot.activeAxis,
      static_cast<unsigned int>(gHttpSnapshot.avgCount),
      static_cast<unsigned int>(gHttpSnapshot.maxFreqHz),
      static_cast<unsigned int>(gHttpSnapshot.sampleRateHz),
      gHttpSnapshot.measuredSampleRateHz,
      gHttpSnapshot.fftBinWidthHz,
      static_cast<unsigned int>(gHttpSnapshot.velMaxHz),
      static_cast<unsigned int>(gResMax1xFreq),
      gHttpSnapshot.specStepHz,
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
    n = snprintf(jsonBuf + pos,
                 cap - pos,
                 "%s{\"f\":%.4f,\"g\":%.5f,\"v\":%.4f}",
                 (i > 0) ? "," : "",
                 freq,
                 ampG,
                 vel);
    if (n > 0) {
      const size_t adv = static_cast<size_t>(n);
      pos = (pos + adv < cap) ? (pos + adv) : (cap - 1);
    }
  }

  n = snprintf(jsonBuf + pos, cap - pos, "],\"spec\":[");
  if (n > 0) {
    const size_t adv = static_cast<size_t>(n);
    pos = (pos + adv < cap) ? (pos + adv) : (cap - 1);
  }

  uint16_t count = gHttpSnapshot.specCount;
  if (count > kMaxWebSpecPoints) {
    count = kMaxWebSpecPoints;
  }

  for (uint16_t k = 0; k < count && pos < cap - 16; ++k) {
    if (k > 0) {
      jsonBuf[pos++] = ',';
    }
    appendSpecValue(jsonBuf, cap, pos, gHttpSnapshot.spectrumG[k]);
  }

  n = snprintf(jsonBuf + pos, cap - pos, "],\"r1x\":[");
  if (n > 0) {
    const size_t adv = static_cast<size_t>(n);
    pos = (pos + adv < cap) ? (pos + adv) : (cap - 1);
  }

  for (uint8_t i = 0U; i < batchCount && pos < cap - 40; ++i) {
    const ResPoint1x& pt = gHttpResBatch[i];
    n = snprintf(jsonBuf + pos,
                 cap - pos,
                 "%s[%lu,%.2f,%.4f,%.2f]",
                 (i > 0U) ? "," : "",
                 static_cast<unsigned long>(pt.frameId),
                 pt.freqHz,
                 pt.ampG,
                 pt.ampVelMmS);
    if (n > 0) {
      const size_t adv = static_cast<size_t>(n);
      pos = (pos + adv < cap) ? (pos + adv) : (cap - 1);
    }
  }

  n = snprintf(jsonBuf + pos, cap - pos, "]}");
  if (n > 0) {
    const size_t adv = static_cast<size_t>(n);
    pos = (pos + adv < cap) ? (pos + adv) : (cap - 1);
  }
  jsonBuf[pos] = '\0';

  AsyncWebServerResponse* response =
      request->beginResponse(200, "application/json", reinterpret_cast<const uint8_t*>(jsonBuf), pos);
  response->addHeader("Cache-Control", "no-store");
  request->send(response);
}

void handleApiAxis(AsyncWebServerRequest* request) {
  char axis = '\0';
  if (request->hasParam("axis")) {
    const String& val = request->getParam("axis")->value();
    for (size_t i = 0; i < val.length(); ++i) {
      const char ch = static_cast<char>(toupper(static_cast<unsigned char>(val.charAt(i))));
      if (ch != ' ' && ch != '\t' && ch != '\r' && ch != '\n') {
        axis = ch;
        break;
      }
    }
  }

  if (axis == 'A' || axis == 'X' || axis == 'Y' || axis == 'Z') {
    gSelectedAxis = axis;
    char resp[64];
    snprintf(resp, sizeof(resp), "{\"ok\":true,\"axis\":\"%c\"}", axis);
    request->send(200, "application/json", resp);
  } else {
    request->send(400, "application/json", "{\"ok\":false,\"error\":\"invalid_axis\"}");
  }
}

void handleApiAvg(AsyncWebServerRequest* request) {
  const int n = request->hasParam("n") ? request->getParam("n")->value().toInt() : 0;
  if (n == 1 || n == 2 || n == 4) {
    gSpectrumAvgCount = static_cast<uint8_t>(n);
    char resp[64];
    snprintf(resp, sizeof(resp), "{\"ok\":true,\"avg\":%d}", n);
    request->send(200, "application/json", resp);
  } else {
    request->send(400, "application/json", "{\"ok\":false,\"error\":\"invalid_avg\"}");
  }
}

void handleApiRange(AsyncWebServerRequest* request) {
  const int maxFreq = request->hasParam("max") ? request->getParam("max")->value().toInt() : 0;
  if (maxFreq == 200 || maxFreq == 400 || maxFreq == 800 || maxFreq == 1600) {
    gDisplayMaxFreq = static_cast<uint16_t>(maxFreq);
    char resp[64];
    snprintf(resp, sizeof(resp), "{\"ok\":true,\"maxFreq\":%d}", maxFreq);
    request->send(200, "application/json", resp);
  } else {
    request->send(400, "application/json", "{\"ok\":false,\"error\":\"invalid_range\"}");
  }
}

void handleApiResMax(AsyncWebServerRequest* request) {
  const int maxFreq = request->hasParam("max") ? request->getParam("max")->value().toInt() : 0;
  if (maxFreq >= static_cast<int>(kResMaxFreqMin) && maxFreq <= static_cast<int>(kResMaxFreqMax)) {
    gResMax1xFreq = static_cast<uint16_t>(maxFreq);
    char resp[64];
    snprintf(resp, sizeof(resp), "{\"ok\":true,\"resMax\":%d}", maxFreq);
    request->send(200, "application/json", resp);
  } else {
    request->send(400, "application/json", "{\"ok\":false,\"error\":\"invalid_res_max\"}");
  }
}

void handleApiMode(AsyncWebServerRequest* request) {
  if (request->hasParam("mode")) {
    String mode = request->getParam("mode")->value();
    mode.trim();
    mode.toLowerCase();
    if (mode == "res") {
      gResonanceTabActive = true;
      request->send(200, "application/json", "{\"ok\":true,\"mode\":\"res\"}");
      return;
    } else if (mode == "fft") {
      gResonanceTabActive = false;
      request->send(200, "application/json", "{\"ok\":true,\"mode\":\"fft\"}");
      return;
    }
  }
  request->send(400, "application/json", "{\"ok\":false,\"error\":\"invalid_mode\"}");
}

void startWebInterface() {
  WiFi.mode(WIFI_AP);
  WiFi.softAPConfig(kApIp, kApGateway, kApSubnet);
  const bool apStarted = WiFi.softAP(kApSsid, kApPass, kApChannel);
  WiFi.setSleep(false);
  const esp_err_t psErr = esp_wifi_set_ps(WIFI_PS_NONE);
  const esp_err_t protoErr = esp_wifi_set_protocol(WIFI_IF_AP, WIFI_PROTOCOL_11B | WIFI_PROTOCOL_11G);

  gServer.on("/", HTTP_GET, handleRoot);
  gServer.on("/index.html", HTTP_GET, handleRoot);
  gServer.on("/favicon.ico", HTTP_GET, [](AsyncWebServerRequest* request) { request->send(204); });
  gServer.on("/api/data", HTTP_GET, handleApiData);
  gServer.on("/api/axis", HTTP_POST, handleApiAxis);
  gServer.on("/api/axis", HTTP_GET, handleApiAxis);
  gServer.on("/api/avg", HTTP_POST, handleApiAvg);
  gServer.on("/api/avg", HTTP_GET, handleApiAvg);
  gServer.on("/api/range", HTTP_POST, handleApiRange);
  gServer.on("/api/range", HTTP_GET, handleApiRange);
  gServer.on("/api/resmax", HTTP_POST, handleApiResMax);
  gServer.on("/api/resmax", HTTP_GET, handleApiResMax);
  gServer.on("/api/mode", HTTP_POST, handleApiMode);
  gServer.on("/api/mode", HTTP_GET, handleApiMode);
  gServer.begin();

  Serial.printf(
      "Async Wi-Fi AP %s (ch=%u, sleep=false, psErr=%d, proto11bgErr=%d): SSID=%s PASS=%s URL=http://%s/\n",
      apStarted ? "started" : "FAILED",
      static_cast<unsigned int>(kApChannel),
      static_cast<int>(psErr),
      static_cast<int>(protoErr),
      kApSsid,
      kApPass,
      WiFi.softAPIP().toString().c_str());
}

}  // namespace

void setup() {
  Serial.begin(kSerialBaud);
  delay(200);

  initButterworthHpf10Hz(static_cast<double>(kSampleRateHighHz));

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

  // One-time boot allocation for large DSP work arrays (never freed -> zero runtime fragmentation)
  gSlidingX = static_cast<int16_t*>(heap_caps_calloc(kFftSize, sizeof(int16_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
  gSlidingY = static_cast<int16_t*>(heap_caps_calloc(kFftSize, sizeof(int16_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
  gSlidingZ = static_cast<int16_t*>(heap_caps_calloc(kFftSize, sizeof(int16_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
  gFftReal = static_cast<float*>(heap_caps_calloc(kFftSize, sizeof(float), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
  gFftImag = static_cast<float*>(heap_caps_calloc(kFftSize, sizeof(float), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
  gSpecHistory = static_cast<uint16_t*>(heap_caps_calloc(kMaxAvgFrames * kHalfFftSize, sizeof(uint16_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
  if (!gSlidingX || !gSlidingY || !gSlidingZ || !gFftReal || !gFftImag || !gSpecHistory) {
    Serial.println("FATAL: Failed to allocate DSP buffers in internal DRAM!");
    for (;;) {
      delay(1000);
    }
  }

  gFreeBufferQueue = xQueueCreate(kBufferCount, sizeof(uint8_t));
  gReadyFrameQueue = xQueueCreate(kBufferCount, sizeof(SampleFrame));
  gSnapshotMutex = xSemaphoreCreateMutex();
  for (uint8_t i = 0; i < kBufferCount; ++i) {
    xQueueSend(gFreeBufferQueue, &i, portMAX_DELAY);
  }

  startWebInterface();
  Serial.printf("DSP buffers allocated (73728 B), free heap: %lu B (maxAlloc: %lu B), UI PROGMEM: %u B\n",
                static_cast<unsigned long>(ESP.getFreeHeap()),
                static_cast<unsigned long>(ESP.getMaxAllocHeap()),
                static_cast<unsigned int>(sizeof(kWebUiHtml) - 1U));
  drainAdxlFifo();
  (void)readAdxlRegister(kRegIntSource);

  // Core 0: Wi-Fi stack + AsyncTCP; Core 1: SPI FIFO acquisition + Butterworth HPF + 4096-pt FFT
  xTaskCreatePinnedToCore(fftAnalysisTask, "FftAnalysis", 8192, nullptr, 2, nullptr, 1);
  xTaskCreatePinnedToCore(collectorTask, "AdxlCollector", 4096, nullptr, 4, nullptr, 1);
}

void loop() {
  vTaskDelay(pdMS_TO_TICKS(1000));
}
