#include "CydDisplay.h"

#include <AppConfig.h>
#include <WiFi.h>
#include <driver/gpio.h>
#include <math.h>
#include <soc/gpio_struct.h>
#include <stdio.h>

namespace g90app {

CydDisplay* CydDisplay::encoderInstance_ = nullptr;

namespace {

DRAM_ATTR const int8_t kEncoderTransitions[16] = {
    0, -1, 1, 0,
    1, 0, 0, -1,
    -1, 0, 0, 1,
    0, 1, -1, 0,
};

uint8_t IRAM_ATTR encoderPinLevel(uint8_t pin) {
  if (pin < 32U) return static_cast<uint8_t>((GPIO.in >> pin) & 1U);
  return static_cast<uint8_t>((GPIO.in1.data >> (pin - 32U)) & 1U);
}

uint8_t IRAM_ATTR readEncoderAb() {
  return static_cast<uint8_t>((encoderPinLevel(appcfg::kEncoderPinA) << 1U) |
                              encoderPinLevel(appcfg::kEncoderPinB));
}

constexpr uint32_t kLocalClientId = 0xC1D00001UL;
constexpr int16_t kHeaderH = 20;
constexpr int16_t kContentBottom = 240;
constexpr int16_t kControlRowY = 20;
constexpr int16_t kControlRowH = 20;
constexpr int16_t kMainSpectrumY = 116;
constexpr int16_t kMainSpectrumH = 44;
constexpr int16_t kMainWaterfallY = 160;
constexpr int16_t kMainWaterfallH = 61;
constexpr int16_t kSoftkeyY = 221;
constexpr int16_t kSoftkeyH = 19;
constexpr int16_t kMenuY = 22;
constexpr int16_t kMenuRowH = 18;
constexpr int16_t kMenuRows = 10;
constexpr int16_t kMenuButtonsY = 214;
constexpr uint32_t kTouchReleaseArmMs = 250;
constexpr uint16_t kBg = 0x0000;
constexpr uint16_t kPanel = 0x0842;
constexpr uint16_t kSurface = 0x0209;
constexpr uint16_t kActiveSurface = 0x1266;
uint16_t kBlue = 0x067F;
uint16_t kOrange = 0xFD60;
uint16_t kGreen = 0x37E6;
constexpr uint16_t kRed = 0xF800;
constexpr uint16_t kGrey = 0x8410;
constexpr uint16_t kDarkBorder = 0x2145;
uint16_t kSpectrumFill = 0x0928;
uint8_t gColorTheme = 0;

// The BASE sends linear u16 magnitudes and updateSpectrum converts them to
// 20*log10(raw). The display limits are user-controlled and persist in NVS;
// there is deliberately no automatic expansion of a quiet band.
constexpr float kSpectrumDisplayGamma = 1.35f;

constexpr uint32_t kSwrLocalSpansHz[] = {
    50000U, 100000U, 250000U, 500000U, 1000000U};
constexpr uint32_t kSwrLocalStepsHz[] = {
    1000U, 2000U, 5000U, 10000U, 20000U};
constexpr size_t kSwrLocalSpanCount =
    sizeof(kSwrLocalSpansHz) / sizeof(kSwrLocalSpansHz[0]);

void applyColorTheme(uint8_t theme) {
  gColorTheme = theme > 2 ? 0 : theme;
  switch (gColorTheme) {
    case 1:  // warm amber instrument panel
      kBlue = 0xFDC0;
      kOrange = 0xFFE0;
      kGreen = 0xBFC6;
      kSpectrumFill = 0x2900;
      break;
    case 2:  // green phosphor / field radio
      kBlue = 0x07E0;
      kOrange = 0xAFE0;
      kGreen = 0x07E0;
      kSpectrumFill = 0x0124;
      break;
    default:  // cyan with amber actions
      kBlue = 0x067F;
      kOrange = 0xFD60;
      kGreen = 0x37E6;
      kSpectrumFill = 0x0928;
      break;
  }
}

template <size_t Rows>
void drawMaskGlyph(lgfx::LGFX_Sprite& canvas, int16_t x, int16_t y,
                   uint8_t width, const uint32_t (&mask)[Rows],
                   uint16_t color) {
  for (size_t row = 0; row < Rows; ++row) {
    int8_t runStart = -1;
    for (uint8_t column = 0; column <= width; ++column) {
      const bool filled = column < width &&
          (mask[row] & (1UL << (width - 1U - column))) != 0;
      if (filled && runStart < 0) runStart = static_cast<int8_t>(column);
      if (!filled && runStart >= 0) {
        canvas.fillRect(x + runStart, y + row, column - runStart, 1, color);
        runStart = -1;
      }
    }
  }
}

// Pixel-designed filled symbols are deterministic on RGB332 as well as
// RGB565. They do not depend on arc-angle conventions of the display driver.
void drawSpeakerGlyph(lgfx::LGFX_Sprite& canvas, int16_t x, int16_t y,
                       uint16_t color) {
  static constexpr uint32_t icon[] = {
      0b00000000000000000000,
      0b00000000110000000000,
      0b00000001110000110000,
      0b00000011110000111000,
      0b00000111110011001110,
      0b01111111110011100110,
      0b01111111110001100011,
      0b01111111110001100011,
      0b01111111110001100011,
      0b01111111110001100011,
      0b01111111110011100110,
      0b00000111110011001110,
      0b00000011110000111000,
      0b00000001110000110000,
      0b00000000110000000000,
      0b00000000000000000000,
  };
  drawMaskGlyph(canvas, x, y, 20, icon, color);
}

void drawBandGlyph(lgfx::LGFX_Sprite& canvas, int16_t x, int16_t y,
                   uint16_t color) {
  static constexpr uint32_t icon[] = {
      0b0000000110000000,
      0b0000001111000000,
      0b0000011001100000,
      0b0001100000011000,
      0b0011000110001100,
      0b0110000110000110,
      0b0000000110000000,
      0b0000000110000000,
      0b0000001111000000,
      0b0000011001100000,
      0b0000110000110000,
      0b0001100000011000,
      0b0011000000001100,
      0b0110000000000110,
  };
  drawMaskGlyph(canvas, x, y, 16, icon, color);
}

void drawModeGlyph(lgfx::LGFX_Sprite& canvas, int16_t x, int16_t y,
                   uint16_t color) {
  static constexpr uint32_t icon[] = {
      0b000000000000000000,
      0b000000001100000000,
      0b000000011110000000,
      0b000000110011000000,
      0b000001100001100000,
      0b110011000000110011,
      0b011110000000011110,
      0b001100000000001100,
      0b000000000000000000,
      0b000000000000000000,
      0b000000000000000000,
      0b000000000000000000,
      0b000000000000000000,
      0b000000000000000000,
  };
  drawMaskGlyph(canvas, x, y, 18, icon, color);
}

void drawWifiGlyph(lgfx::LGFX_Sprite& canvas, int16_t cx, int16_t cy,
                   uint16_t color) {
  canvas.fillArc(cx, cy + 5, 9, 7, 315, 45, color);
  canvas.fillArc(cx, cy + 5, 6, 4, 315, 45, color);
  canvas.fillCircle(cx, cy + 5, 2, color);
}

void drawLinkGlyph(lgfx::LGFX_Sprite& canvas, int16_t x, int16_t y,
                   uint16_t color, uint16_t background) {
  canvas.fillRoundRect(x, y, 10, 7, 3, color);
  canvas.fillRoundRect(x + 2, y + 2, 6, 3, 1, background);
  canvas.fillRoundRect(x + 7, y + 6, 10, 7, 3, color);
  canvas.fillRoundRect(x + 9, y + 8, 6, 3, 1, background);
  canvas.fillRoundRect(x + 7, y + 5, 3, 3, 1, color);
}

void drawLockGlyph(lgfx::LGFX_Sprite& canvas, int16_t cx, int16_t y,
                   uint16_t color, uint16_t background) {
  canvas.fillArc(cx, y + 6, 6, 4, 315, 45, color);
  canvas.fillRect(cx - 6, y + 6, 12, 3, background);
  canvas.fillRoundRect(cx - 6, y + 6, 12, 9, 2, color);
  canvas.fillCircle(cx, y + 10, 2, background);
  canvas.fillRect(cx - 1, y + 10, 2, 3, background);
}

void drawSplitGlyph(lgfx::LGFX_Sprite& canvas, int16_t x, int16_t y,
                    uint16_t color) {
  canvas.fillRoundRect(x, y + 6, 7, 3, 1, color);
  canvas.fillTriangle(x + 6, y + 7, x + 12, y + 2, x + 12, y + 6, color);
  canvas.fillTriangle(x + 6, y + 7, x + 12, y + 8, x + 12, y + 12, color);
  canvas.fillRect(x + 11, y + 2, 5, 3, color);
  canvas.fillRect(x + 11, y + 9, 5, 3, color);
}

void drawTuneGlyph(lgfx::LGFX_Sprite& canvas, int16_t cx, int16_t cy,
                   uint16_t color, uint16_t background) {
  canvas.fillCircle(cx, cy - 4, 2, color);
  canvas.fillTriangle(cx, cy - 2, cx - 5, cy + 7, cx + 5, cy + 7, color);
  canvas.fillTriangle(cx, cy + 1, cx - 2, cy + 6, cx + 2, cy + 6,
                      background);
  canvas.fillArc(cx, cy - 3, 8, 7, 280, 350, color);
  canvas.fillArc(cx, cy - 3, 8, 7, 10, 80, color);
}

void drawGearGlyph(lgfx::LGFX_Sprite& canvas, int16_t cx, int16_t cy,
                   uint16_t color, uint16_t background) {
  for (int8_t dx = -1; dx <= 1; dx += 2) {
    canvas.fillRoundRect(cx + dx * 6 - 2, cy - 2, 4, 4, 1, color);
    canvas.fillRoundRect(cx - 2, cy + dx * 6 - 2, 4, 4, 1, color);
  }
  canvas.fillCircle(cx - 4, cy - 4, 2, color);
  canvas.fillCircle(cx + 4, cy - 4, 2, color);
  canvas.fillCircle(cx - 4, cy + 4, 2, color);
  canvas.fillCircle(cx + 4, cy + 4, 2, color);
  canvas.fillCircle(cx, cy, 7, color);
  canvas.fillCircle(cx, cy, 3, background);
}

enum MenuItem : uint8_t {
  MenuVfoA,
  MenuBand,
  MenuModeA,
  MenuVfoB,
  MenuModeB,
  MenuStep,
  MenuFilterLow,
  MenuFilterHigh,
  MenuVolume,
  MenuSquelch,
  MenuFrontEnd,
  MenuAgc,
  MenuRfGain,
  MenuRit,
  MenuNoiseBlanker,
  MenuNoiseBlankerLevel,
  MenuNoiseBlankerWidth,
  MenuCompressor,
  MenuRfPower,
  MenuMicGain,
  MenuSwrThreshold,
  MenuTuner,
  MenuSwrAnalyzer,
  MenuSwrHf,
  MenuProfile,
  MenuFftScale,
  MenuCwSpeed,
  MenuCwQsk,
  MenuCwQskTime,
  MenuCwRatio,
  MenuCwKeyerMode,
  MenuCwMode,
  MenuCwDisplay,
  MenuBeep,
  MenuAuxIn,
  MenuAuxOut,
  MenuTftPolicy,
  MenuBrightness,
  MenuColorTheme,
  MenuWaterfallLow,
  MenuWaterfallHigh,
  MenuUartRx,
  MenuUartTx,
  MenuApplyUart,
  MenuTouchCal,
  MenuWifi,
  MenuItemCount
};

constexpr uint8_t kMenuItemCount = static_cast<uint8_t>(MenuItemCount);

template <typename T>
T clampValue(T value, T low, T high) {
  return value < low ? low : (value > high ? high : value);
}

size_t wrappedIndex(size_t index, int8_t direction, size_t count) {
  return direction > 0 ? (index + 1U) % count
                       : (index + count - 1U) % count;
}

g90::RadioMode cycleMode(g90::RadioMode current, int8_t direction,
                         g90::FirmwareProfile profile) {
  uint8_t candidate = static_cast<uint8_t>(current);
  for (uint8_t tries = 0; tries < 8; ++tries) {
    candidate = static_cast<uint8_t>(direction > 0
        ? (candidate + 1U) % 8U : (candidate + 7U) % 8U);
    uint8_t wire = 0;
    const auto mode = static_cast<g90::RadioMode>(candidate);
    if (g90::modeWireValue(profile, mode, wire)) return mode;
  }
  return current;
}

const char* bandName(uint32_t hz) {
  if (hz >= 1800000UL && hz < 2000000UL) return "160 m";
  if (hz >= 3500000UL && hz < 4000000UL) return "80 m";
  if (hz >= 5300000UL && hz < 5500000UL) return "60 m";
  if (hz >= 7000000UL && hz < 7300000UL) return "40 m";
  if (hz >= 10100000UL && hz < 10150000UL) return "30 m";
  if (hz >= 14000000UL && hz < 14350000UL) return "20 m";
  if (hz >= 18068000UL && hz < 18168000UL) return "17 m";
  if (hz >= 21000000UL && hz < 21450000UL) return "15 m";
  if (hz >= 24890000UL && hz < 24990000UL) return "12 m";
  if (hz >= 26965000UL && hz <= 27405000UL) return "11 m";
  if (hz >= 28000000UL && hz < 29700000UL) return "10 m";
  if (hz >= 50000000UL && hz < 54000000UL) return "6 m";
  return "GEN";
}

struct BandPreset {
  uint32_t lowHz;
  uint32_t highHz;
  uint32_t defaultHz;
};

constexpr BandPreset kBandPresets[] = {
    {1800000UL, 2000000UL, 1900000UL},
    {3500000UL, 4000000UL, 3700000UL},
    {5300000UL, 5500000UL, 5357000UL},
    {7000000UL, 7300000UL, 7100000UL},
    {10100000UL, 10150000UL, 10120000UL},
    {14000000UL, 14350000UL, 14200000UL},
    {18068000UL, 18168000UL, 18100000UL},
    {21000000UL, 21450000UL, 21200000UL},
    {24890000UL, 24990000UL, 24900000UL},
    {26965000UL, 27405001UL, 27180000UL},
    {28000000UL, 29700000UL, 28400000UL},
    {50000000UL, 54000000UL, 50100000UL},
};

// Transmit ranges listed by UKE for a Polish category-3 amateur licence.
// The wide SWR option intentionally omits the gaps and 60 m; it never sweeps
// continuously through 0.5-30 MHz.
struct HfScanBand {
  uint32_t lowHz;
  uint32_t highHz;
};

constexpr HfScanBand kHfScanBands[] = {
    {1810000UL, 2000000UL},
    {3500000UL, 3800000UL},
    {7000000UL, 7200000UL},
    {10100000UL, 10150000UL},
    {14000000UL, 14350000UL},
    {18068000UL, 18168000UL},
    {21000000UL, 21450000UL},
    {24890000UL, 24990000UL},
    {28000000UL, 29700000UL},
};

constexpr uint8_t kHfScanPointsPerBand = 16;

uint32_t adjacentBandFrequency(uint32_t currentHz, int8_t direction) {
  constexpr size_t count = sizeof(kBandPresets) / sizeof(kBandPresets[0]);
  size_t current = count;
  for (size_t i = 0; i < count; ++i) {
    if (currentHz >= kBandPresets[i].lowHz &&
        currentHz < kBandPresets[i].highHz) {
      current = i;
      break;
    }
  }
  if (current == count) {
    if (direction > 0) {
      for (size_t i = 0; i < count; ++i) {
        if (kBandPresets[i].defaultHz > currentHz) return kBandPresets[i].defaultHz;
      }
      return kBandPresets[0].defaultHz;
    }
    for (size_t i = count; i-- > 0;) {
      if (kBandPresets[i].defaultHz < currentHz) return kBandPresets[i].defaultHz;
    }
    return kBandPresets[count - 1U].defaultHz;
  }
  const size_t next = wrappedIndex(current, direction, count);
  return kBandPresets[next].defaultHz;
}

uint32_t activeFrequency(const g90::HeadState& state) {
  return state.activeVfoB ? state.freqBHz : state.freqAHz;
}

g90::RadioMode activeMode(const g90::HeadState& state) {
  return state.activeVfoB ? state.modeB : state.modeA;
}

}  // namespace

CydDisplay::CydDisplay(G90State& state, G90Controller& controller,
                       Settings& settings)
    : state_(state), controller_(controller), settings_(settings) {}

bool CydDisplay::begin() {
  const uint32_t inputStartMs = millis();
  touchReleasedMs_ = inputStartMs;
  touchArmed_ = false;
  touching_ = false;
  page_ = Page::Radio;
  tft_.init();
  tft_.setRotation(1);
  if (settings_.get().touchCalValid) {
    uint16_t calibration[8];
    memcpy(calibration, settings_.get().touchCal, sizeof(calibration));
    tft_.setTouchCalibrate(calibration);
  }
  appliedBrightness_ = settings_.get().brightness;
  appliedTheme_ = settings_.get().colorTheme;
  applyColorTheme(appliedTheme_);
  rebuildWaterfallPalette();
  tft_.setBrightness(appliedBrightness_);
  tft_.setTextWrap(false);
  tft_.fillScreen(kBg);
  // RGB565 is essential on the small radio UI: the 8-bit RGB332 sprite makes
  // cyan, amber and dark navy collapse into harsh, posterised colours.
  frame_.setColorDepth(16);
  frameReady_ = frame_.createSprite(320, 240) != nullptr;
  if (!frameReady_) {
    frame_.setColorDepth(8);
    frameReady_ = frame_.createSprite(320, 240) != nullptr;
  }
  if (!frameReady_) {
    frame_.setColorDepth(4);
    frameReady_ = frame_.createSprite(320, 240) != nullptr;
  }
  if (frameReady_) {
    frame_.setTextWrap(false);
    frame_.fillScreen(kBg);
  }

  // Configure the encoder after LovyanGFX has finished setting up its buses.
  // GPIO36 and GPIO34 have no internal pulls; both channels require external
  // pulldowns and close to the 3.3 V common.
  const gpio_num_t encoderPinA =
      static_cast<gpio_num_t>(appcfg::kEncoderPinA);
  const gpio_num_t encoderPinB =
      static_cast<gpio_num_t>(appcfg::kEncoderPinB);
  gpio_set_direction(encoderPinA, GPIO_MODE_INPUT);
  gpio_pullup_dis(encoderPinA);
  gpio_pulldown_dis(encoderPinA);
  gpio_set_direction(encoderPinB, GPIO_MODE_INPUT);
  gpio_pullup_dis(encoderPinB);
  gpio_pulldown_dis(encoderPinB);
  encoderPrevAb_ = readEncoderAb();
  encoderInstance_ = this;
  attachInterrupt(digitalPinToInterrupt(appcfg::kEncoderPinA),
                  encoderIsrThunk, CHANGE);
  attachInterrupt(digitalPinToInterrupt(appcfg::kEncoderPinB),
                  encoderIsrThunk, CHANGE);
  Serial.printf(
      "[ENC] EC11E15204A3 active-high COM=3V3 A=GPIO%d B=GPIO%d "
      "external-pulldowns no-switch raw=%u/%u transitions/detent=%d\n",
      appcfg::kEncoderPinA, appcfg::kEncoderPinB,
      static_cast<unsigned>(encoderPinLevel(appcfg::kEncoderPinA)),
      static_cast<unsigned>(encoderPinLevel(appcfg::kEncoderPinB)),
      static_cast<int>(appcfg::kEncoderTransitionsPerDetent));
  Serial.printf("[TFT] framebuffer=%s depth=%u heap=%u\n",
                frameReady_ ? "OK" : "FAIL",
                frameReady_ ? static_cast<unsigned>(frame_.getColorDepth()) : 0U,
                static_cast<unsigned>(ESP.getFreeHeap()));
  stagedRxPin_ = settings_.get().uartRxPin;
  stagedTxPin_ = settings_.get().uartTxPin;
  redrawAll_ = true;
  return true;
}

void CydDisplay::loop(uint32_t nowMs, size_t webClients) {
  updateSwrScanner(nowMs);
  handleEncoder(nowMs);
  handleTouch(nowMs);
  if (quickControl_ != QuickControl::None && !quickTouch_ &&
      static_cast<int32_t>(nowMs - quickOverlayUntilMs_) >= 0) {
    quickControl_ = QuickControl::None;
    filterHandle_ = FilterHandle::None;
    redrawAll_ = true;
  }
  if (appliedBrightness_ != settings_.get().brightness) {
    appliedBrightness_ = settings_.get().brightness;
    tft_.setBrightness(appliedBrightness_);
  }
  if (appliedTheme_ != settings_.get().colorTheme) {
    appliedTheme_ = settings_.get().colorTheme;
    applyColorTheme(appliedTheme_);
    rebuildWaterfallPalette();
    clearRfHistory_ = true;
    redrawAll_ = true;
  }

  const bool reduced = settings_.get().tftPolicy == 1 ||
      (settings_.get().tftPolicy == 0 && webClients > 0 &&
       ESP.getFreeHeap() < 130000);
  // The LCD transfer is deliberately capped. Incoming web traffic remains
  // asynchronous and the TFT never starts a second frame while one is sent.
  const uint32_t period = reduced ? 180 : 70;
  const RuntimeSnapshot s = state_.snapshot(nowMs);
  const bool newSpectrum = page_ == Page::Radio &&
      s.fftSequence != lastFftSequence_;
  const uint32_t elapsed = static_cast<uint32_t>(nowMs - lastDrawMs_);
  if (redrawAll_ || (newSpectrum && elapsed >= period) || elapsed >= 500U) {
    draw(nowMs, webClients);
    lastDrawMs_ = nowMs;
  }
}

void CydDisplay::handleEncoder(uint32_t nowMs) {
  int16_t pending = 0;
  portENTER_CRITICAL(&encoderMux_);
  pending = encoderPendingSteps_;
  encoderPendingSteps_ = 0;
  portEXIT_CRITICAL(&encoderMux_);
  while (pending != 0) {
    const int8_t direction = pending > 0 ? 1 : -1;
    handleEncoderTurn(direction * appcfg::kEncoderDirection, nowMs);
    pending -= direction;
  }
}

void IRAM_ATTR CydDisplay::encoderIsrThunk() {
  if (encoderInstance_ != nullptr) encoderInstance_->encoderIsr();
}

void IRAM_ATTR CydDisplay::encoderIsr() {
  const uint8_t ab = readEncoderAb();
  portENTER_CRITICAL_ISR(&encoderMux_);
  const uint8_t previous = encoderPrevAb_;
  if (ab != previous) {
    const uint8_t changed = static_cast<uint8_t>(ab ^ previous);
    ++encoderChanges_;
    if ((changed & 2U) != 0U) ++encoderAEdges_;
    if ((changed & 1U) != 0U) ++encoderBEdges_;
    const int8_t transition = kEncoderTransitions[(previous << 2U) | ab];
    if (transition == 0) {
      ++encoderInvalidTransitions_;
      encoderAccumulator_ = 0;
    } else {
      ++encoderValidTransitions_;
      encoderAccumulator_ += transition;
      if (encoderAccumulator_ >= appcfg::kEncoderTransitionsPerDetent ||
          encoderAccumulator_ <= -appcfg::kEncoderTransitionsPerDetent) {
        const int8_t direction = encoderAccumulator_ > 0 ? 1 : -1;
        encoderAccumulator_ = 0;
        encoderPendingSteps_ += direction;
        ++encoderDetents_;
      }
    }
    encoderPrevAb_ = ab;
  }
  portEXIT_CRITICAL_ISR(&encoderMux_);
}

String CydDisplay::encoderDiagnosticsJson() const {
  uint8_t previous;
  int8_t accumulator;
  int16_t pending;
  uint32_t changes;
  uint32_t aEdges;
  uint32_t bEdges;
  uint32_t valid;
  uint32_t invalid;
  uint32_t detents;
  portENTER_CRITICAL(&encoderMux_);
  previous = encoderPrevAb_;
  accumulator = encoderAccumulator_;
  pending = encoderPendingSteps_;
  changes = encoderChanges_;
  aEdges = encoderAEdges_;
  bEdges = encoderBEdges_;
  valid = encoderValidTransitions_;
  invalid = encoderInvalidTransitions_;
  detents = encoderDetents_;
  portEXIT_CRITICAL(&encoderMux_);

  char json[360];
  snprintf(json, sizeof(json),
           "{\"pinA\":%u,\"pinB\":%u,\"rawA\":%u,\"rawB\":%u,"
           "\"transitionsPerDetent\":%d,"
           "\"ab\":%u,\"lastAb\":%u,\"changes\":%lu,\"aEdges\":%lu,"
           "\"bEdges\":%lu,\"valid\":%lu,\"invalid\":%lu,"
           "\"detents\":%lu,\"pending\":%d,\"accumulator\":%d}",
           static_cast<unsigned>(appcfg::kEncoderPinA),
           static_cast<unsigned>(appcfg::kEncoderPinB),
           static_cast<unsigned>(encoderPinLevel(appcfg::kEncoderPinA)),
           static_cast<unsigned>(encoderPinLevel(appcfg::kEncoderPinB)),
           static_cast<int>(appcfg::kEncoderTransitionsPerDetent),
           static_cast<unsigned>(readEncoderAb()),
           static_cast<unsigned>(previous), static_cast<unsigned long>(changes),
           static_cast<unsigned long>(aEdges), static_cast<unsigned long>(bEdges),
           static_cast<unsigned long>(valid), static_cast<unsigned long>(invalid),
           static_cast<unsigned long>(detents), static_cast<int>(pending),
           static_cast<int>(accumulator));
  return String(json);
}

void CydDisplay::handleEncoderTurn(int8_t direction, uint32_t nowMs) {
  if (direction == 0) return;
  if (swrOverlay_) {
    if (swrScanMode_ == SwrScanMode::HfHam) return;
    const bool restart = swrScanActive_;
    if (restart) stopSwrScanner();
    swrScanSpanIndex_ = static_cast<uint8_t>(
        wrappedIndex(swrScanSpanIndex_, direction, kSwrLocalSpanCount));
    if (restart) startSwrScanner(nowMs);
    redrawAll_ = true;
    return;
  }
  if (page_ == Page::Menu) {
    menuSelected_ = clampValue<int16_t>(menuSelected_ + direction, 0,
                                         kMenuItemCount - 1);
    if (menuSelected_ < menuScroll_) menuScroll_ = menuSelected_;
    if (menuSelected_ >= menuScroll_ + kMenuRows) {
      menuScroll_ = menuSelected_ - kMenuRows + 1;
    }
    redrawAll_ = true;
    return;
  }

  const RuntimeSnapshot s = state_.snapshot(nowMs);
  if (s.head.panelLocked) return;
  char json[72];
  snprintf(json, sizeof(json), "{\"cmd\":\"tune\",\"delta\":%ld}",
           static_cast<long>(direction) *
               static_cast<long>(settings_.get().tuneStepHz));
  if (sendCommand(json)) redrawAll_ = true;
}

void CydDisplay::handleTouch(uint32_t nowMs) {
  if (tuneLatched_ &&
      static_cast<uint32_t>(nowMs - lastKeepaliveMs_) >= 200U) {
    if (!sendCommand("{\"cmd\":\"ptt_keepalive\"}")) {
      tuneLatched_ = false;
      redrawAll_ = true;
    }
    lastKeepaliveMs_ = nowMs;
  }

  lgfx::touch_point_t point;
  const bool hit = tft_.getTouch(&point);
  if (!touchArmed_) {
    if (hit) {
      touchReleasedMs_ = nowMs;
    } else if (static_cast<uint32_t>(nowMs - touchReleasedMs_) >=
               kTouchReleaseArmMs) {
      touchArmed_ = true;
    }
    return;
  }
  if (hit && !touching_) {
    touching_ = true;
    touchStartX_ = point.x;
    touchStartY_ = point.y;
    touchLastY_ = point.y;
    menuDragPixels_ = 0;
    menuDragged_ = false;
    if (quickControl_ != QuickControl::None &&
        inQuickControl(point.x, point.y)) {
      quickTouch_ = true;
      setQuickControlFromTouch(point.x, point.y, nowMs, true);
    } else if (!swrOverlay_ && inPttButton(point.x, point.y)) {
      if (tuneLatched_) {
        sendCommand("{\"cmd\":\"atu\",\"enabled\":false}");
        tuneLatched_ = false;
      }
      sendCommand("{\"cmd\":\"ptt\",\"enabled\":true}");
      pttTouch_ = true;
      lastKeepaliveMs_ = nowMs;
      redrawAll_ = true;
    }
  } else if (hit && touching_) {
    if (quickTouch_) {
      setQuickControlFromTouch(point.x, point.y, nowMs);
    } else if (pttTouch_ &&
        static_cast<uint32_t>(nowMs - lastKeepaliveMs_) >= 200) {
      sendCommand("{\"cmd\":\"ptt_keepalive\"}");
      lastKeepaliveMs_ = nowMs;
    } else if (!pttTouch_ && !swrOverlay_ &&
               page_ == Page::Menu && touchStartY_ >= kMenuY &&
               touchStartY_ < kMenuButtonsY) {
      const int16_t delta = point.y - touchLastY_;
      touchLastY_ = point.y;
      menuDragPixels_ += delta;
      if (abs(point.y - touchStartY_) > 8) menuDragged_ = true;
      const int16_t maxScroll = kMenuItemCount - kMenuRows;
      while (menuDragPixels_ <= -18) {
        menuScroll_ = clampValue<int16_t>(menuScroll_ + 1, 0, maxScroll);
        menuDragPixels_ += 18;
        redrawAll_ = true;
      }
      while (menuDragPixels_ >= 18) {
        menuScroll_ = clampValue<int16_t>(menuScroll_ - 1, 0, maxScroll);
        menuDragPixels_ -= 18;
        redrawAll_ = true;
      }
    }
  } else if (!hit && touching_) {
    touching_ = false;
    if (quickTouch_) {
      quickTouch_ = false;
      filterHandle_ = FilterHandle::None;
      quickOverlayUntilMs_ = nowMs + 2000U;
      redrawAll_ = true;
    } else if (pttTouch_) {
      sendCommand("{\"cmd\":\"ptt\",\"enabled\":false}");
      pttTouch_ = false;
      redrawAll_ = true;
    } else if (!menuDragged_) {
      handleTap(touchStartX_, touchStartY_, nowMs);
    }
    menuDragged_ = false;
    menuDragPixels_ = 0;
  }
}

void CydDisplay::handleTap(int16_t x, int16_t y, uint32_t nowMs) {
  if (quickControl_ != QuickControl::None) {
    quickControl_ = QuickControl::None;
    filterHandle_ = FilterHandle::None;
    redrawAll_ = true;
    return;
  }
  if (swrOverlay_) {
    if (y < 22 && x < 150) {
      stopSwrScanner();
      swrOverlay_ = false;
      clearRfHistory_ = true;
    } else if (y >= kMenuButtonsY) {
      if (x < 64) {
        const bool restart = swrScanActive_;
        if (restart) stopSwrScanner();
        swrScanMode_ = swrScanMode_ == SwrScanMode::Local
            ? SwrScanMode::HfHam : SwrScanMode::Local;
        if (restart) startSwrScanner(nowMs);
      } else if (x < 128) {
        if (swrScanMode_ == SwrScanMode::HfHam) return;
        const bool restart = swrScanActive_;
        if (restart) stopSwrScanner();
        swrScanSpanIndex_ = static_cast<uint8_t>(
            wrappedIndex(swrScanSpanIndex_, -1, kSwrLocalSpanCount));
        if (restart) startSwrScanner(nowMs);
      } else if (x < 192) {
        if (swrScanMode_ == SwrScanMode::HfHam) return;
        const bool restart = swrScanActive_;
        if (restart) stopSwrScanner();
        swrScanSpanIndex_ = static_cast<uint8_t>(
            wrappedIndex(swrScanSpanIndex_, 1, kSwrLocalSpanCount));
        if (restart) startSwrScanner(nowMs);
      } else if (x < 256) {
        if (!swrScanActive_) startSwrScanner(nowMs);
      } else {
        stopSwrScanner();
      }
    }
    redrawAll_ = true;
    return;
  }
  if (page_ == Page::Menu && y < kHeaderH && x < 54) {
    page_ = Page::Radio;
    clearRfHistory_ = true;
    redrawAll_ = true;
    return;
  }

  if (page_ == Page::Radio) {
    const RuntimeSnapshot s = state_.snapshot(nowMs);
    char json[128];
    // PRE/ATT are mutually exclusive front-end states, exactly like the radio.
    if (y >= kControlRowY && y < kControlRowY + kControlRowH) {
      if (x >= 3 && x < 46) {
        snprintf(json, sizeof(json), "{\"cmd\":\"att\",\"value\":%u}",
                 s.head.attMode == 1 ? 0U : 1U);
        sendCommand(json);
      } else if (x >= 47 && x < 91) {
        snprintf(json, sizeof(json), "{\"cmd\":\"att\",\"value\":%u}",
                 s.head.attMode == 2 ? 0U : 2U);
        sendCommand(json);
      } else if (x >= 92 && x < 136) {
        snprintf(json, sizeof(json), "{\"cmd\":\"agc\",\"value\":%u}",
                 static_cast<unsigned>((s.head.agc + 1U) % 4U));
        sendCommand(json);
      } else if (x >= 137 && x < 181) {
        snprintf(json, sizeof(json),
                 "{\"cmd\":\"noise_blanker\",\"enabled\":%s}",
                 s.head.noiseBlankerEnabled ? "false" : "true");
        sendCommand(json);
      } else if (x >= 182 && x < 226) {
        snprintf(json, sizeof(json),
                 "{\"cmd\":\"compressor\",\"enabled\":%s}",
                 s.head.compressorEnabled ? "false" : "true");
        sendCommand(json);
      } else if (x >= 227 && x < 271) {
        snprintf(json, sizeof(json),
                 "{\"cmd\":\"tuner\",\"enabled\":%s}",
                 s.head.tunerEnabled ? "false" : "true");
        sendCommand(json);
      } else if (x >= 272) {
        openQuickControl(QuickControl::RfPower, s, nowMs);
      }
    } else if (y >= 43 && y < 86 && x >= 210) {
      openQuickControl(QuickControl::Filter, s, nowMs);
    } else if (y >= 74 && y < 86 && x >= 126 && x < 210) {
      openQuickControl(QuickControl::TuneStep, s, nowMs);
    // The complete S/SWR strip opens the original-style live SWR graph.
    } else if (y >= 86 && y < kMainSpectrumY) {
      swrScanMode_ = SwrScanMode::Local;
      swrOverlay_ = true;
      startSwrScanner(nowMs);
    } else if (y >= kSoftkeyY) {
      if (x < 64) {
        openQuickControl(QuickControl::Volume, s, nowMs);
      } else if (x < 128) {
        snprintf(json, sizeof(json), "{\"cmd\":\"frequency\",\"hz\":%lu}",
                 static_cast<unsigned long>(
                     adjacentBandFrequency(activeFrequency(s.head), 1)));
        sendCommand(json);
      } else if (x < 192) {
        const auto mode = cycleMode(activeMode(s.head), 1, s.profile);
        snprintf(json, sizeof(json), "{\"cmd\":\"mode\",\"value\":\"%s\"}",
                 g90::modeName(mode));
        sendCommand(json);
      } else if (x < 256) {
        const bool enable = !tuneLatched_;
        snprintf(json, sizeof(json),
                 "{\"cmd\":\"atu\",\"enabled\":%s}",
                 enable ? "true" : "false");
        if (sendCommand(json)) {
          tuneLatched_ = enable;
          lastKeepaliveMs_ = nowMs;
        }
      } else if (x >= 256) {
        menuSelected_ = clampValue<int16_t>(menuSelected_, 0,
                                             kMenuItemCount - 1);
        page_ = Page::Menu;
      }
    } else if (y < kHeaderH && x >= 39 && x < 83) {
      snprintf(json, sizeof(json), "{\"cmd\":\"active_vfo\",\"value\":\"%s\"}",
               s.head.activeVfoB ? "A" : "B");
      sendCommand(json);
    } else if (y < kHeaderH && x >= 127 && x < 160) {
      snprintf(json, sizeof(json), "{\"cmd\":\"frequency\",\"hz\":%lu}",
               static_cast<unsigned long>(
                   adjacentBandFrequency(activeFrequency(s.head), 1)));
      sendCommand(json);
    } else if (y < kHeaderH && x >= 163 && x < 192) {
      snprintf(json, sizeof(json), "{\"cmd\":\"split\",\"enabled\":%s}",
               s.head.splitEnabled ? "false" : "true");
      sendCommand(json);
    } else if (y < kHeaderH && x >= 195 && x < 230) {
      snprintf(json, sizeof(json),
               "{\"cmd\":\"panel_lock\",\"enabled\":%s}",
               s.head.panelLocked ? "false" : "true");
      sendCommand(json);
    } else if (y < kHeaderH && x >= 233 && x < 273) {
      menuSelected_ = MenuWifi;
      menuScroll_ = clampValue<int16_t>(menuSelected_ - 4, 0,
                                        kMenuItemCount - kMenuRows);
      page_ = Page::Menu;
    } else if (y < kHeaderH && x >= 86 && x < 125) {
      const auto mode = cycleMode(activeMode(s.head), 1, s.profile);
      snprintf(json, sizeof(json), "{\"cmd\":\"mode\",\"value\":\"%s\"}",
               g90::modeName(mode));
      sendCommand(json);
    }
  } else if (page_ == Page::Menu && y >= kMenuButtonsY) {
    if (x < 64) {
      menuSelected_ = clampValue<int16_t>(menuSelected_ - 1, 0,
                                           kMenuItemCount - 1);
    } else if (x < 128) {
      menuSelected_ = clampValue<int16_t>(menuSelected_ + 1, 0,
                                           kMenuItemCount - 1);
    } else if (x < 192) {
      adjustMenuItem(static_cast<uint8_t>(menuSelected_), -1, nowMs);
    } else if (x < 256) {
      adjustMenuItem(static_cast<uint8_t>(menuSelected_), 1, nowMs);
    } else {
      page_ = Page::Radio;
      clearRfHistory_ = true;
    }
    if (menuSelected_ < menuScroll_) menuScroll_ = menuSelected_;
    if (menuSelected_ >= menuScroll_ + kMenuRows) {
      menuScroll_ = menuSelected_ - kMenuRows + 1;
    }
  } else if (page_ == Page::Menu && y >= kMenuY && y < kMenuButtonsY) {
    const int16_t slot = (y - kMenuY) / kMenuRowH;
    const int16_t item = menuScroll_ + slot;
    if (slot >= 0 && slot < kMenuRows && item < kMenuItemCount) {
      menuSelected_ = item;
      const RuntimeSnapshot s = state_.snapshot(nowMs);
      switch (static_cast<MenuItem>(item)) {
        case MenuStep: openQuickControl(QuickControl::TuneStep, s, nowMs); break;
        case MenuFilterLow:
        case MenuFilterHigh: openQuickControl(QuickControl::Filter, s, nowMs); break;
        case MenuVolume: openQuickControl(QuickControl::Volume, s, nowMs); break;
        case MenuSquelch: openQuickControl(QuickControl::Squelch, s, nowMs); break;
        case MenuRfGain: openQuickControl(QuickControl::RfGain, s, nowMs); break;
        case MenuRit: openQuickControl(QuickControl::Rit, s, nowMs); break;
        case MenuNoiseBlankerLevel: openQuickControl(QuickControl::NoiseBlankerLevel, s, nowMs); break;
        case MenuNoiseBlankerWidth: openQuickControl(QuickControl::NoiseBlankerWidth, s, nowMs); break;
        case MenuRfPower: openQuickControl(QuickControl::RfPower, s, nowMs); break;
        case MenuMicGain: openQuickControl(QuickControl::MicGain, s, nowMs); break;
        case MenuSwrThreshold: openQuickControl(QuickControl::SwrThreshold, s, nowMs); break;
        case MenuCwSpeed: openQuickControl(QuickControl::CwSpeed, s, nowMs); break;
        case MenuCwQskTime: openQuickControl(QuickControl::CwQskTime, s, nowMs); break;
        case MenuCwRatio: openQuickControl(QuickControl::CwRatio, s, nowMs); break;
        case MenuAuxIn: openQuickControl(QuickControl::AuxIn, s, nowMs); break;
        case MenuAuxOut: openQuickControl(QuickControl::AuxOut, s, nowMs); break;
        case MenuBrightness: openQuickControl(QuickControl::Brightness, s, nowMs); break;
        case MenuWaterfallLow: openQuickControl(QuickControl::WaterfallLow, s, nowMs); break;
        case MenuWaterfallHigh: openQuickControl(QuickControl::WaterfallHigh, s, nowMs); break;
        default: break;
      }
    }
  }
  redrawAll_ = true;
}

bool CydDisplay::sendCommand(const char* json) {
  if (!json) return false;
  String response;
  return controller_.handleCommand(json, strlen(json), kLocalClientId, response);
}

void CydDisplay::draw(uint32_t nowMs, size_t webClients) {
  if (!frameReady_) {
    if (redrawAll_) {
      tft_.fillScreen(TFT_BLACK);
      tft_.setTextColor(kRed, TFT_BLACK);
      tft_.setTextSize(2);
      tft_.setCursor(18, 105);
      tft_.print("BRAK RAM DLA TFT");
    }
    redrawAll_ = false;
    return;
  }
  const RuntimeSnapshot s = state_.snapshot(nowMs);
  const bool basic = settings_.get().tftPolicy == 1 ||
      (settings_.get().tftPolicy == 0 && webClients > 0 &&
       ESP.getFreeHeap() < 130000);
  drawHeader(s, basic);
  if (swrOverlay_) {
    drawSwrScanner(s);
    frame_.pushSprite(0, 0);
    redrawAll_ = false;
    return;
  }
  switch (page_) {
    case Page::Radio: drawRadio(s, basic); break;
    case Page::Menu: drawMenu(s); break;
  }
  if (quickControl_ != QuickControl::None) drawQuickControl(s);
  // A complete frame appears in one transfer. No clear operation is ever
  // visible on the ILI9342, which removes the previous full-screen flashing.
  frame_.pushSprite(0, 0);
  redrawAll_ = false;
}

void CydDisplay::drawHeader(const RuntimeSnapshot& s, bool basic) {
  (void)basic;
  frame_.fillRect(0, 0, 320, kHeaderH, kSurface);
  frame_.drawFastHLine(0, kHeaderH - 1, 320, kDarkBorder);
  frame_.setFont(&lgfx::fonts::DejaVu12);
  frame_.setTextSize(1.0f);
  frame_.setTextDatum(lgfx::textdatum::middle_center);

  if (page_ == Page::Menu) {
    frame_.fillTriangle(6, 10, 14, 3, 14, 17, kBlue);
    frame_.fillRoundRect(12, 8, 11, 5, 2, kBlue);
    frame_.setTextDatum(lgfx::textdatum::middle_left);
    frame_.setTextColor(kBlue, kSurface);
    frame_.drawString("USTAWIENIA", 27, 10);
    char pageText[20];
    snprintf(pageText, sizeof(pageText), "%d / %u", menuSelected_ + 1,
             kMenuItemCount);
    frame_.setTextDatum(lgfx::textdatum::middle_right);
    frame_.setTextColor(kGrey, kSurface);
    frame_.drawString(pageText, 315, 10);
  } else {
    // The top strip is deliberately divided into fixed fields.  Nothing is
    // positioned after a variable-width label, so even the widest values can
    // never run into the next field on the physical 320 px panel.
    const bool transmitting = s.ptt || s.tune;
    const uint16_t rxColor = transmitting ? kRed
        : (s.baseConnected ? kGreen : 0x6000);
    frame_.fillRoundRect(3, 2, 33, 16, 3, rxColor);
    frame_.setFont(&lgfx::fonts::DejaVu12);
    frame_.setTextSize(1.0f);
    frame_.setTextColor(transmitting || s.baseConnected ? TFT_BLACK : TFT_WHITE,
                        rxColor);
    frame_.setTextDatum(lgfx::textdatum::middle_center);
    frame_.drawString(s.tune ? "TU" : (s.ptt ? "TX" : "RX"), 19, 10);

    auto field = [&](int16_t x, int16_t w, const char* label,
                     uint16_t color, bool active = false) {
      frame_.setFont(&lgfx::fonts::DejaVu9);
      frame_.setTextSize(1.0f);
      frame_.setTextColor(color, kSurface);
      frame_.setTextDatum(lgfx::textdatum::middle_center);
      frame_.drawString(label, x + w / 2, 9);
      if (active) frame_.fillRect(x + 5, 17, w - 10, 2, color);
    };
    field(39, 44, s.head.activeVfoB ? "VFO B" : "VFO A", kBlue, true);
    field(86, 38, g90::modeName(activeMode(s.head)), kOrange, true);
    field(127, 33, bandName(activeFrequency(s.head)), TFT_WHITE);
    // Filled status glyphs are deliberately separated into fixed 20 px cells.
    const uint16_t splitColor = s.head.splitEnabled ? kBlue : kGrey;
    drawSplitGlyph(frame_, 170, 3, splitColor);

    const uint16_t lockColor = s.head.panelLocked ? kOrange : kGrey;
    drawLockGlyph(frame_, 210, 2, lockColor, kSurface);

    const uint16_t radioLink = s.baseConnected ? kGreen : kRed;
    drawLinkGlyph(frame_, 229, 4, radioLink, kSurface);
    const uint16_t wifiColor = WiFi.status() == WL_CONNECTED ? kBlue : kGrey;
    drawWifiGlyph(frame_, 260, 8, wifiColor);

    char voltage[12];
    snprintf(voltage, sizeof(voltage), "%.1f V", s.body.voltageV());
    const uint16_t voltageColor = !s.baseConnected ? kGrey
        : (s.body.voltageV() >= 11.5f ? kGreen : kRed);
    frame_.setFont(&lgfx::fonts::DejaVu9);
    frame_.setTextSize(1.0f);
    frame_.setTextColor(voltageColor, kSurface);
    frame_.setTextDatum(lgfx::textdatum::middle_right);
    frame_.drawString(voltage, 317, 9);
  }

  frame_.setFont(&lgfx::fonts::Font0);
  frame_.setTextSize(1.0f);
  frame_.setTextDatum(lgfx::textdatum::top_left);
}

void CydDisplay::drawRadio(const RuntimeSnapshot& s, bool basic) {
  (void)basic;
  if (clearRfHistory_) {
    clearWaterfall();
    lastFftSequence_ = 0;
  }

  char text[64];
  frame_.fillRect(0, kControlRowY, 320, kMainSpectrumY - kControlRowY,
                  TFT_BLACK);

  // Second row: a thin instrument strip, not a row of boxed web buttons.
  static const char* agcNames[] = {"AGC-O", "AGC-F", "AGC-S", "AGC-A"};
  auto control = [&](int16_t x, int16_t w, const char* label, bool active,
                      uint16_t activeColor = kBlue) {
    const uint16_t fill = TFT_BLACK;
    frame_.drawFastVLine(x + w - 1, 24, 11, kDarkBorder);
    if (active) frame_.fillRect(x + 5, 37, w - 10, 2, activeColor);
    frame_.setFont(&lgfx::fonts::DejaVu9);
    frame_.setTextSize(1.0f);
    frame_.setTextDatum(lgfx::textdatum::middle_center);
    frame_.setTextColor(active ? TFT_WHITE : kGrey, fill);
    frame_.drawString(label, x + w / 2, 29);
  };
  control(3, 43, "PRE", s.head.attMode == 1);
  control(47, 44, "ATT", s.head.attMode == 2, kOrange);
  control(92, 44, agcNames[s.head.agc % 4U], s.head.agc != 0);
  control(137, 44, "NB", s.head.noiseBlankerEnabled);
  control(182, 44, "CMP", s.head.compressorEnabled, kOrange);
  control(227, 44, "ATU", s.head.tunerEnabled, kOrange);
  snprintf(text, sizeof(text), "%u W", s.head.rfPower);
  control(272, 46, text, true, kBlue);

  // Frequency is the visual anchor.  Use one natural-size font (never a
  // fractional stretch) and reserve the complete left 204 px for it.
  const uint32_t hz = activeFrequency(s.head);
  char coarse[20];
  char fine[8];
  snprintf(coarse, sizeof(coarse), "%lu.%03lu",
           static_cast<unsigned long>(hz / 1000000UL),
           static_cast<unsigned long>((hz / 1000UL) % 1000UL));
  snprintf(fine, sizeof(fine), ".%03lu",
           static_cast<unsigned long>(hz % 1000UL));
  frame_.setTextDatum(lgfx::textdatum::top_left);
  frame_.setFont(&lgfx::fonts::DejaVu40);
  frame_.setTextSize(1.0f);
  if (frame_.textWidth(coarse) + frame_.textWidth(fine) > 202) {
    frame_.setFont(&lgfx::fonts::DejaVu24);
  }
  int16_t frequencyX = 4;
  frame_.setTextColor(s.ptt || s.tune ? kRed : TFT_WHITE, TFT_BLACK);
  frame_.drawString(coarse, frequencyX, 43);
  frequencyX += frame_.textWidth(coarse);
  frame_.setTextColor(s.ptt || s.tune ? kRed : kBlue, TFT_BLACK);
  frame_.drawString(fine, frequencyX, 43);

  frame_.setFont(&lgfx::fonts::DejaVu9);
  frame_.setTextSize(1.0f);
  frame_.setTextDatum(lgfx::textdatum::top_left);
  const uint32_t otherHz = s.head.activeVfoB ? s.head.freqAHz : s.head.freqBHz;
  const g90::RadioMode otherMode = s.head.activeVfoB ? s.head.modeA : s.head.modeB;
  snprintf(text, sizeof(text), "%c %lu.%03lu.%03lu %s",
           s.head.activeVfoB ? 'A' : 'B',
           static_cast<unsigned long>(otherHz / 1000000UL),
           static_cast<unsigned long>((otherHz / 1000UL) % 1000UL),
           static_cast<unsigned long>(otherHz % 1000UL),
           g90::modeName(otherMode));
  frame_.setTextColor(0x5D17, TFT_BLACK);
  frame_.drawString(text, 4, 80);
  if (settings_.get().tuneStepHz >= 1000U) {
    snprintf(text, sizeof(text), "STEP %luk",
             static_cast<unsigned long>(settings_.get().tuneStepHz / 1000U));
  } else {
    snprintf(text, sizeof(text), "STEP %lu",
             static_cast<unsigned long>(settings_.get().tuneStepHz));
  }
  frame_.setTextColor(kOrange, TFT_BLACK);
  frame_.setTextDatum(lgfx::textdatum::top_right);
  frame_.drawString(text, 203, 80);

  // Filter card and passband silhouette.
  constexpr int16_t filterX = 210;
  frame_.fillRoundRect(filterX, 43, 108, 42, 3, 0x0209);
  frame_.drawRoundRect(filterX, 43, 108, 42, 3, kDarkBorder);
  frame_.drawLine(220, 65, 231, 49, kBlue);
  frame_.drawFastHLine(231, 49, 66, kBlue);
  frame_.drawLine(297, 49, 308, 65, kBlue);
  const uint16_t bandwidth = s.head.filterHighHz >= s.head.filterLowHz
      ? s.head.filterHighHz - s.head.filterLowHz : 0;
  snprintf(text, sizeof(text), "%.1f kHz", bandwidth / 1000.0f);
  frame_.setFont(&lgfx::fonts::DejaVu18);
  frame_.setTextSize(1.0f);
  frame_.setTextDatum(lgfx::textdatum::middle_center);
  frame_.setTextColor(kBlue, 0x0209);
  frame_.drawString(text, 264, 61);
  frame_.setFont(&lgfx::fonts::DejaVu9);
  frame_.setTextSize(1.0f);
  frame_.setTextColor(TFT_WHITE, 0x0209);
  frame_.setTextDatum(lgfx::textdatum::bottom_left);
  snprintf(text, sizeof(text), "F-L %u", s.head.filterLowHz);
  frame_.drawString(text, 214, 83);
  frame_.setTextDatum(lgfx::textdatum::bottom_right);
  snprintf(text, sizeof(text), "F-H %u", s.head.filterHighHz);
  frame_.drawString(text, 314, 83);

  // RX uses the calibrated S scale; TX switches the same strip to forward PO.
  const bool transmitting = s.ptt || s.tune;
  const float dbm = clampValue(s.baseConnected
      ? static_cast<float>(s.body.sMeter) : -127.0f, -140.0f, -20.0f);
  const float powerW = clampValue(s.body.powerW(), 0.0f, 25.5f);
  if (!meterInitialized_) {
    meterEma_ = dbm;
    powerEma_ = powerW;
    swrEma_ = 1.0f;
    meterInitialized_ = true;
  } else {
    // Fast attack makes voice peaks visible; slower release keeps both meters
    // readable without the nervous full-frame jumping of the previous meter.
    const float sAlpha = dbm > meterEma_ ? 0.58f : 0.12f;
    meterEma_ += (dbm - meterEma_) * sAlpha;
    const float pAlpha = powerW > powerEma_ ? 0.62f : 0.18f;
    powerEma_ += (powerW - powerEma_) * pAlpha;
  }
  // 18 segments cover S0..S9 at 6 dB/S; the last 8 cover S9+0..+40 dB.
  const float rxSegments = meterEma_ <= -73.0f
      ? clampValue((meterEma_ + 127.0f) / 6.0f * 2.0f, 0.0f, 18.0f)
      : 18.0f + clampValue((meterEma_ + 73.0f) / 5.0f, 0.0f, 8.0f);
  const float normalized = transmitting
      ? clampValue(powerEma_ / 20.0f, 0.0f, 1.0f)
      : rxSegments / 26.0f;
  frame_.setFont(&lgfx::fonts::DejaVu12);
  frame_.setTextSize(1.0f);
  frame_.setTextDatum(lgfx::textdatum::top_left);
  frame_.setTextColor(TFT_WHITE, TFT_BLACK);
  frame_.drawString(transmitting ? "PO" : "S", 4, 88);
  constexpr int meterX = 35;
  constexpr int meterSegments = 26;
  constexpr int segmentW = 7;
  constexpr int segmentPitch = 8;
  for (int i = 0; i < meterSegments; ++i) {
    const bool lit = (static_cast<float>(i + 1) / meterSegments) <= normalized;
    uint16_t color = lit ? kBlue : 0x10E5;
    if (transmitting && i >= 22 && lit) color = kRed;
    else if (!transmitting && i >= 18 && lit) color = kOrange;
    frame_.fillRect(meterX + i * segmentPitch, 90, segmentW, 6, color);
  }
  frame_.setFont(&lgfx::fonts::Font0);
  frame_.setTextSize(1.0f);
  frame_.setTextDatum(lgfx::textdatum::top_center);
  static const char* rxMeterLabels[] = {"1", "3", "5", "7", "9", "+20", "+40"};
  static const char* txMeterLabels[] = {"2", "5", "8", "11", "14", "17", "20 W"};
  static const int meterLabelX[] = {47, 78, 111, 143, 176, 207, 239};
  for (size_t i = 0; i < 7; ++i) {
    frame_.setTextColor(transmitting && i >= 5 ? kRed : kGrey, TFT_BLACK);
    frame_.drawString(transmitting ? txMeterLabels[i] : rxMeterLabels[i],
                      meterLabelX[i], 98);
  }
  frame_.setTextSize(1.0f);
  frame_.setTextDatum(lgfx::textdatum::top_right);
  frame_.setTextColor(TFT_WHITE, TFT_BLACK);
  if (transmitting) {
    snprintf(text, sizeof(text), "%.1f W", powerEma_);
  } else if (!s.baseConnected) {
    snprintf(text, sizeof(text), "--");
  } else if (meterEma_ > -73.0f) {
    const int plusDb = clampValue<int>(
        static_cast<int>(lroundf(meterEma_ + 73.0f)), 0, 60);
    snprintf(text, sizeof(text), "S9+%d %.0f", plusDb, meterEma_);
  } else {
    const int sValue = clampValue<int>(
        static_cast<int>(lroundf(9.0f + (meterEma_ + 73.0f) / 6.0f)), 0, 9);
    snprintf(text, sizeof(text), "S%d %.0f dBm", sValue, meterEma_);
  }
    frame_.drawString(text, 317, 87);

  // Live SWR indication; tapping either meter strip opens the SWR plot.
  frame_.setFont(&lgfx::fonts::Font0);
  frame_.setTextSize(1.0f);
  frame_.setTextDatum(lgfx::textdatum::top_left);
  frame_.setTextColor(kGrey, TFT_BLACK);
  frame_.drawString("SWR", 4, 107);
  const bool swrValid = transmitting && s.baseConnected && s.body.swrRaw >= 10;
  const float swrNow = swrValid ? s.body.swrRaw / 10.0f : 1.0f;
  if (swrValid) {
    const float swrAlpha = swrNow > swrEma_ ? 0.55f : 0.20f;
    swrEma_ += (swrNow - swrEma_) * swrAlpha;
  } else {
    swrEma_ = 1.0f;
  }
  const float swrNorm = swrValid
      ? clampValue((swrEma_ - 1.0f) / 4.0f, 0.0f, 1.0f) : 0.0f;
  frame_.fillRect(36, 109, 244, 4, 0x10E5);
  const uint16_t swrColor = swrEma_ < 2.0f ? kGreen
      : (swrEma_ < 3.0f ? kOrange : kRed);
  frame_.fillRect(36, 109, static_cast<int16_t>(244.0f * swrNorm), 4, swrColor);
  frame_.setTextDatum(lgfx::textdatum::top_right);
  frame_.setTextColor(swrValid ? swrColor : kGrey, TFT_BLACK);
  if (swrValid) snprintf(text, sizeof(text), "%.1f", swrEma_);
  else snprintf(text, sizeof(text), "--");
  frame_.drawString(text, 317, 105);

  const bool freshFft = s.fftSequence != 0 && s.fftSequence != lastFftSequence_;
  if (freshFft) {
    updateSpectrum(s);
    captureWaterfallRow();
    lastFftSequence_ = s.fftSequence;
  }
  drawWaterfall(kMainWaterfallY, kMainWaterfallH);
  if (s.head.cwDisplayEnabled && s.body.cwText[0] != '\0') {
    frame_.fillRoundRect(5, kMainWaterfallY + 9, 310, 38, 5, 0x0209);
    frame_.drawRoundRect(5, kMainWaterfallY + 9, 310, 38, 5, kBlue);
    frame_.setFont(&lgfx::fonts::DejaVu12);
    frame_.setTextSize(1.0f);
    frame_.setTextDatum(lgfx::textdatum::middle_left);
    frame_.setTextColor(TFT_WHITE, 0x0209);
    frame_.drawString("CW", 12, kMainWaterfallY + 18);
    frame_.setFont(&lgfx::fonts::DejaVu9);
    frame_.drawString(s.body.cwText, 12, kMainWaterfallY + 36);
  }
  drawSpectrumTrace(kMainSpectrumY, kMainSpectrumH, s);
  frame_.drawFastHLine(0, kMainWaterfallY - 1, 320, kDarkBorder);
  frame_.drawFastVLine(160, kMainSpectrumY, kMainSpectrumH, kRed);
  frame_.drawFastVLine(160, kMainWaterfallY, kMainWaterfallH, 0x7800);

  // Thin hardware-style shortcut rail.  Icons keep it readable at native size.
  frame_.fillRect(0, kSoftkeyY, 320, kSoftkeyH, kSurface);
  auto softkeyBase = [&](int16_t slot, uint16_t color, bool active = false) {
    const int16_t x = slot * 64 + 1;
    const uint16_t fill = active ? 0x3000 : kSurface;
    frame_.fillRoundRect(x + 2, kSoftkeyY + 2, 58, kSoftkeyH - 3, 5, fill);
    if (active) frame_.fillRoundRect(x + 16, kSoftkeyY, 28, 2, 1, color);
    return fill;
  };
  uint16_t railFill = softkeyBase(0, kBlue);
  drawSpeakerGlyph(frame_, 6, 223, kBlue);
  frame_.fillRoundRect(39, 224, 20, 14, 6, 0x1084);
  snprintf(text, sizeof(text), "%u", s.head.volume);
  frame_.setFont(&lgfx::fonts::DejaVu9);
  frame_.setTextSize(1.0f);
  frame_.setTextDatum(lgfx::textdatum::middle_center);
  frame_.setTextColor(TFT_WHITE, 0x1084);
  frame_.drawString(text, 49, 231);

  railFill = softkeyBase(1, TFT_WHITE);
  drawBandGlyph(frame_, 68, 224, kBlue);
  frame_.setFont(&lgfx::fonts::DejaVu9);
  frame_.setTextDatum(lgfx::textdatum::middle_center);
  frame_.setTextColor(TFT_WHITE, railFill);
  frame_.drawString(bandName(activeFrequency(s.head)), 108, 231);

  railFill = softkeyBase(2, TFT_WHITE);
  drawModeGlyph(frame_, 132, 224, kOrange);
  frame_.setTextColor(TFT_WHITE, railFill);
  frame_.drawString(g90::modeName(activeMode(s.head)), 174, 231);

  railFill = softkeyBase(3, s.tune ? kRed : kOrange, s.tune);
  const uint16_t tuneColor = s.tune ? kRed : kOrange;
  drawTuneGlyph(frame_, 220, 231, tuneColor, railFill);

  railFill = softkeyBase(4, kBlue);
  drawGearGlyph(frame_, 294, 231, kBlue, railFill);

  frame_.setFont(&lgfx::fonts::Font0);
  frame_.setTextSize(1.0f);
  frame_.setTextDatum(lgfx::textdatum::top_left);
  clearRfHistory_ = false;
}

void CydDisplay::openQuickControl(QuickControl control,
                                  const RuntimeSnapshot& s,
                                  uint32_t nowMs) {
  quickControl_ = control;
  quickTouch_ = false;
  filterHandle_ = FilterHandle::None;
  switch (control) {
    case QuickControl::Volume: quickTouchValue_ = s.head.volume; break;
    case QuickControl::RfPower: quickTouchValue_ = s.head.rfPower; break;
    case QuickControl::TuneStep:
      quickTouchValue_ = static_cast<uint16_t>(settings_.get().tuneStepHz);
      break;
    case QuickControl::Filter: {
      filterLowTouch_ = s.head.filterLowHz;
      filterHighTouch_ = s.head.filterHighHz;
      const auto mode = activeMode(s.head);
      filterUiMaxHz_ = (mode == g90::RadioMode::AM ||
                        mode == g90::RadioMode::NFM) ? 12750U : 5000U;
      if (filterHighTouch_ > filterUiMaxHz_) {
        filterUiMaxHz_ = static_cast<uint16_t>(
            ((filterHighTouch_ + 249U) / 250U) * 250U);
      }
      break;
    }
    case QuickControl::MicGain: quickTouchValue_ = s.head.micGain; break;
    case QuickControl::Squelch: quickTouchValue_ = s.head.sqlLevel; break;
    case QuickControl::Brightness:
      quickTouchValue_ = settings_.get().brightness;
      break;
    case QuickControl::WaterfallLow:
      quickTouchValue_ = settings_.get().waterfallLowDb;
      break;
    case QuickControl::WaterfallHigh:
      quickTouchValue_ = settings_.get().waterfallHighDb;
      break;
    case QuickControl::RfGain: quickTouchValue_ = s.head.rfGain; break;
    case QuickControl::NoiseBlankerLevel: quickTouchValue_ = s.head.nbLevel; break;
    case QuickControl::NoiseBlankerWidth: quickTouchValue_ = s.head.nbWidth; break;
    case QuickControl::Rit:
      quickTouchValue_ = static_cast<uint16_t>(s.head.ritHz + 500);
      break;
    case QuickControl::SwrThreshold:
      quickTouchValue_ = s.head.swrThresholdRaw;
      break;
    case QuickControl::CwSpeed: quickTouchValue_ = s.head.cwWpm; break;
    case QuickControl::CwQskTime:
      quickTouchValue_ = s.head.cwQskTimeRaw;
      break;
    case QuickControl::CwRatio: quickTouchValue_ = s.head.cwRatioRaw; break;
    case QuickControl::AuxIn: quickTouchValue_ = s.head.auxInVolume; break;
    case QuickControl::AuxOut: quickTouchValue_ = s.head.auxOutVolume; break;
    case QuickControl::None: break;
  }
  quickOverlayUntilMs_ = nowMs + 2000U;
  redrawAll_ = true;
}

void CydDisplay::drawQuickControl(const RuntimeSnapshot& s) {
  (void)s;
  constexpr int16_t panelX = 3;
  constexpr int16_t panelY = 194;
  constexpr int16_t panelW = 314;
  constexpr int16_t panelH = 44;
  constexpr int16_t trackX = 82;
  constexpr int16_t trackY = 210;
  constexpr int16_t trackW = 222;
  constexpr int16_t trackH = 10;

  frame_.fillRoundRect(panelX, panelY, panelW, panelH, 7, 0x0209);
  frame_.drawRoundRect(panelX, panelY, panelW, panelH, 7, kDarkBorder);

  const char* label = "";
  uint16_t minimum = 0;
  uint16_t maximum = 1;
  uint16_t value = quickTouchValue_;
  uint16_t accent = kBlue;
  switch (quickControl_) {
    case QuickControl::Volume: label = "VOL"; maximum = 28; break;
    case QuickControl::RfPower:
      label = "MOC"; minimum = 1; maximum = 20; accent = kRed; break;
    case QuickControl::TuneStep: label = "KROK"; maximum = 5; break;
    case QuickControl::Filter: label = "FILTR"; maximum = filterUiMaxHz_; break;
    case QuickControl::MicGain: label = "MIC"; maximum = 20; accent = kOrange; break;
    case QuickControl::Squelch: label = "SQL"; maximum = 10; break;
    case QuickControl::Brightness:
      label = "JASN."; minimum = 16; maximum = 255; accent = kOrange; break;
    case QuickControl::WaterfallLow:
      label = "WF DOL"; minimum = 8;
      maximum = settings_.get().waterfallHighDb - 6; accent = kGreen; break;
    case QuickControl::WaterfallHigh:
      label = "WF GORA"; minimum = settings_.get().waterfallLowDb + 6;
      maximum = 72; accent = kOrange; break;
    case QuickControl::RfGain: label = "RF GAIN"; maximum = 100; break;
    case QuickControl::NoiseBlankerLevel: label = "NB LEVEL"; maximum = 10; break;
    case QuickControl::NoiseBlankerWidth: label = "NB WIDTH"; maximum = 10; break;
    case QuickControl::Rit: label = "RIT"; maximum = 1000; accent = kOrange; break;
    case QuickControl::SwrThreshold: label = "SWR PROT"; maximum = 9; accent = kRed; break;
    case QuickControl::CwSpeed: label = "CW WPM"; minimum = 5; maximum = 50; break;
    case QuickControl::CwQskTime: label = "QSK TIME"; maximum = 20; break;
    case QuickControl::CwRatio: label = "CW RATIO"; maximum = 15; break;
    case QuickControl::AuxIn: label = "LINE IN"; maximum = 15; break;
    case QuickControl::AuxOut: label = "LINE OUT"; maximum = 15; break;
    case QuickControl::None: return;
  }

  if (quickControl_ == QuickControl::Volume) {
    drawSpeakerGlyph(frame_, 9, 204, accent);
  } else {
    frame_.fillRoundRect(12, 208, 12, 12, 3, accent);
    frame_.fillRoundRect(16, 203, 4, 22, 2, accent);
  }

  frame_.setFont(&lgfx::fonts::DejaVu9);
  frame_.setTextSize(1.0f);
  frame_.setTextDatum(lgfx::textdatum::top_center);
  frame_.setTextColor(kGrey, 0x0209);
  frame_.drawString(label, 55, 198);
  char text[24];
  if (quickControl_ == QuickControl::TuneStep) {
    if (value >= 1000U) snprintf(text, sizeof(text), "%u k", value / 1000U);
    else snprintf(text, sizeof(text), "%u", value);
  } else if (quickControl_ == QuickControl::RfPower) {
    snprintf(text, sizeof(text), "%u W", value);
  } else if (quickControl_ == QuickControl::Filter) {
    snprintf(text, sizeof(text), "%u-%u", filterLowTouch_,
             filterHighTouch_);
  } else if (quickControl_ == QuickControl::WaterfallLow ||
             quickControl_ == QuickControl::WaterfallHigh) {
    snprintf(text, sizeof(text), "%u dB", value);
  } else if (quickControl_ == QuickControl::RfGain) {
    snprintf(text, sizeof(text), "%u%%", value);
  } else if (quickControl_ == QuickControl::Rit) {
    snprintf(text, sizeof(text), "%+d Hz", static_cast<int>(value) - 500);
  } else if (quickControl_ == QuickControl::SwrThreshold) {
    snprintf(text, sizeof(text), "%.1f", 1.8f + value * 0.2f);
  } else if (quickControl_ == QuickControl::CwSpeed) {
    snprintf(text, sizeof(text), "%u WPM", value);
  } else if (quickControl_ == QuickControl::CwQskTime) {
    snprintf(text, sizeof(text), "%u ms", value * 100U);
  } else if (quickControl_ == QuickControl::CwRatio) {
    snprintf(text, sizeof(text), "1:%.1f", 2.0f + value / 10.0f);
  } else {
    snprintf(text, sizeof(text), "%u", value);
  }
  frame_.setFont(&lgfx::fonts::DejaVu18);
  frame_.setTextDatum(lgfx::textdatum::middle_center);
  frame_.setTextColor(TFT_WHITE, 0x0209);
  frame_.drawString(text, 55, 220);

  frame_.fillRoundRect(trackX, trackY, trackW, trackH, 5, 0x10A4);

  static const uint32_t steps[] = {10, 100, 500, 1000, 5000, 10000};
  if (quickControl_ == QuickControl::Filter) {
    const int16_t lowX = trackX + static_cast<int16_t>(
        static_cast<uint32_t>(filterLowTouch_) * (trackW - 1) / maximum);
    const int16_t highX = trackX + static_cast<int16_t>(
        static_cast<uint32_t>(filterHighTouch_) * (trackW - 1) / maximum);
    if (highX > lowX) {
      frame_.fillRoundRect(lowX, trackY, highX - lowX + 1, trackH, 5,
                           accent);
    }
    frame_.fillCircle(lowX, trackY + trackH / 2, 7, TFT_WHITE);
    frame_.fillCircle(lowX, trackY + trackH / 2, 4, kGreen);
    frame_.fillCircle(highX, trackY + trackH / 2, 7, TFT_WHITE);
    frame_.fillCircle(highX, trackY + trackH / 2, 4, accent);
  } else {
    uint16_t sliderValue = value;
    uint16_t sliderMin = minimum;
    uint16_t sliderMax = maximum;
    uint8_t tickCount = 4;
    if (quickControl_ == QuickControl::TuneStep) {
      size_t index = 0;
      while (index < 6U && steps[index] != value) ++index;
      if (index >= 6U) index = 3U;
      sliderValue = static_cast<uint16_t>(index);
      sliderMin = 0;
      sliderMax = 5;
      tickCount = 5;
    }
    const uint16_t sliderRange = sliderMax > sliderMin
        ? sliderMax - sliderMin : 1U;
    const int16_t activeW = static_cast<int16_t>(
        static_cast<uint32_t>(sliderValue - sliderMin) * (trackW - 1) /
        sliderRange);
    if (activeW > 0) {
      frame_.fillRoundRect(trackX, trackY, activeW + 1, trackH, 5, accent);
    }
    for (uint8_t tick = 0; tick <= tickCount; ++tick) {
      const int16_t tickX = trackX + tick * (trackW - 1) / tickCount;
      frame_.drawFastVLine(tickX, trackY + 2, trackH - 4, 0x6B4D);
    }
    const int16_t thumbX = trackX + activeW;
    frame_.fillCircle(thumbX, trackY + trackH / 2, 7, TFT_WHITE);
    frame_.fillCircle(thumbX, trackY + trackH / 2, 4, accent);
  }

  frame_.setFont(&lgfx::fonts::DejaVu9);
  frame_.setTextDatum(lgfx::textdatum::top_left);
  frame_.setTextColor(kGrey, 0x0209);
  if (quickControl_ == QuickControl::Filter) {
    snprintf(text, sizeof(text), "F-L %u", filterLowTouch_);
  } else if (quickControl_ == QuickControl::TuneStep) {
    snprintf(text, sizeof(text), "10 Hz");
  } else {
    snprintf(text, sizeof(text), "%u", minimum);
  }
  frame_.drawString(text, trackX, 224);
  frame_.setTextDatum(lgfx::textdatum::top_right);
  if (quickControl_ == QuickControl::Filter) {
    snprintf(text, sizeof(text), "F-H %u", filterHighTouch_);
  } else if (quickControl_ == QuickControl::TuneStep) {
    snprintf(text, sizeof(text), "10 kHz");
  } else {
    snprintf(text, sizeof(text), "%u", maximum);
  }
  frame_.drawString(text, trackX + trackW, 224);
}

void CydDisplay::setQuickControlFromTouch(int16_t x, int16_t y,
                                          uint32_t nowMs,
                                          bool beginTouch) {
  (void)y;
  constexpr int16_t trackX = 82;
  constexpr int16_t trackW = 222;
  const int16_t position = clampValue<int16_t>(x - trackX, 0, trackW - 1);
  char json[96];
  json[0] = '\0';

  if (quickControl_ == QuickControl::Filter) {
    const int16_t lowX = static_cast<int16_t>(
        static_cast<uint32_t>(filterLowTouch_) * (trackW - 1) /
        filterUiMaxHz_);
    const int16_t highX = static_cast<int16_t>(
        static_cast<uint32_t>(filterHighTouch_) * (trackW - 1) /
        filterUiMaxHz_);
    if (beginTouch || filterHandle_ == FilterHandle::None) {
      filterHandle_ = abs(position - lowX) <= abs(position - highX)
          ? FilterHandle::Low : FilterHandle::High;
    }
    uint16_t next = static_cast<uint16_t>(
        (static_cast<uint32_t>(position) * filterUiMaxHz_ +
         (trackW - 1) / 2U) / (trackW - 1));
    next = static_cast<uint16_t>(((next + 25U) / 50U) * 50U);
    if (next > filterUiMaxHz_) next = filterUiMaxHz_;
    uint16_t low = filterLowTouch_;
    uint16_t high = filterHighTouch_;
    if (filterHandle_ == FilterHandle::Low) low = min(next, high);
    else high = max(next, low);
    if (low != filterLowTouch_ || high != filterHighTouch_) {
      snprintf(json, sizeof(json),
               "{\"cmd\":\"filter\",\"low\":%u,\"high\":%u}", low, high);
      if (sendCommand(json)) {
        filterLowTouch_ = low;
        filterHighTouch_ = high;
      }
    }
  } else {
    uint16_t minimum = 0;
    uint16_t maximum = 1;
    const char* command = nullptr;
    switch (quickControl_) {
      case QuickControl::Volume: maximum = 28; command = "volume"; break;
      case QuickControl::RfPower:
        minimum = 1; maximum = 20; command = "rf_power"; break;
      case QuickControl::MicGain: maximum = 20; command = "mic_gain"; break;
      case QuickControl::Squelch: maximum = 10; command = "sql"; break;
      case QuickControl::Brightness: minimum = 16; maximum = 255; break;
      case QuickControl::WaterfallLow:
        minimum = 8; maximum = settings_.get().waterfallHighDb - 6; break;
      case QuickControl::WaterfallHigh:
        minimum = settings_.get().waterfallLowDb + 6; maximum = 72; break;
      case QuickControl::RfGain: maximum = 100; command = "rf_gain"; break;
      case QuickControl::NoiseBlankerLevel:
        maximum = 10; command = "nb_level"; break;
      case QuickControl::NoiseBlankerWidth:
        maximum = 10; command = "nb_width"; break;
      case QuickControl::Rit: maximum = 1000; break;
      case QuickControl::SwrThreshold:
        maximum = 9; command = "swr_threshold"; break;
      case QuickControl::CwSpeed:
        minimum = 5; maximum = 50; command = "cw_speed"; break;
      case QuickControl::CwQskTime:
        maximum = 20; command = "cw_qsk_time"; break;
      case QuickControl::CwRatio:
        maximum = 15; command = "cw_ratio"; break;
      case QuickControl::AuxIn:
        maximum = 15; command = "aux_in"; break;
      case QuickControl::AuxOut:
        maximum = 15; command = "aux_out"; break;
      case QuickControl::TuneStep: break;
      case QuickControl::Filter:
      case QuickControl::None: return;
    }
    uint16_t value = 0;
    if (quickControl_ == QuickControl::TuneStep) {
      static const uint32_t steps[] = {10, 100, 500, 1000, 5000, 10000};
      const uint8_t index = static_cast<uint8_t>(
          (static_cast<uint32_t>(position) * 5U + (trackW - 1) / 2U) /
          (trackW - 1));
      value = static_cast<uint16_t>(steps[index]);
      if (value != quickTouchValue_) {
        snprintf(json, sizeof(json),
                 "{\"cmd\":\"tune_step\",\"value\":%u}", value);
      }
    } else {
      value = static_cast<uint16_t>(minimum +
          (static_cast<uint32_t>(position) * (maximum - minimum) +
           (trackW - 1) / 2U) / (trackW - 1));
      if (value != quickTouchValue_) {
        if (quickControl_ == QuickControl::Brightness) {
          snprintf(json, sizeof(json),
                   "{\"cmd\":\"tft_settings\",\"policy\":%u,"
                   "\"brightness\":%u}", settings_.get().tftPolicy, value);
        } else if (quickControl_ == QuickControl::WaterfallLow) {
          snprintf(json, sizeof(json),
                   "{\"cmd\":\"waterfall_levels\",\"low\":%u,\"high\":%u}",
                   value, settings_.get().waterfallHighDb);
        } else if (quickControl_ == QuickControl::WaterfallHigh) {
          snprintf(json, sizeof(json),
                   "{\"cmd\":\"waterfall_levels\",\"low\":%u,\"high\":%u}",
                   settings_.get().waterfallLowDb, value);
        } else if (quickControl_ == QuickControl::Rit) {
          snprintf(json, sizeof(json),
                   "{\"cmd\":\"rit\",\"value\":%d}",
                   static_cast<int>(value) - 500);
        } else if (command != nullptr) {
          snprintf(json, sizeof(json),
                   "{\"cmd\":\"%s\",\"value\":%u}", command, value);
        }
      }
    }
    if (json[0] != '\0' && sendCommand(json)) quickTouchValue_ = value;
  }
  quickOverlayUntilMs_ = nowMs + 2000U;
  redrawAll_ = true;
}

bool CydDisplay::inQuickControl(int16_t x, int16_t y) const {
  return quickControl_ != QuickControl::None &&
         x >= 74 && x < 314 && y >= 194 && y < kContentBottom;
}

void CydDisplay::drawSwrScanner(const RuntimeSnapshot& s) {
  frame_.fillScreen(TFT_BLACK);
  frame_.fillRect(0, 0, 320, 22, 0x0209);
  frame_.setFont(&lgfx::fonts::DejaVu12);
  frame_.setTextSize(1.0f);
  frame_.setTextDatum(lgfx::textdatum::middle_left);
  frame_.setTextColor(kBlue, 0x0209);
  char scanTitle[32];
  if (swrScanMode_ == SwrScanMode::HfHam) {
    snprintf(scanTitle, sizeof(scanTitle), "SWR KF HAM");
  } else {
    const uint32_t spanHz = kSwrLocalSpansHz[
        swrScanSpanIndex_ % kSwrLocalSpanCount];
    if (spanHz >= 1000000U) {
      snprintf(scanTitle, sizeof(scanTitle), "SKAN SWR %.1f MHz",
               spanHz / 1000000.0f);
    } else {
      snprintf(scanTitle, sizeof(scanTitle), "SKAN SWR %lu kHz",
               static_cast<unsigned long>(spanHz / 1000U));
    }
  }
  frame_.drawString(scanTitle, 6, 11);
  frame_.setFont(&lgfx::fonts::DejaVu9);
  frame_.setTextSize(1.0f);
  frame_.setTextDatum(lgfx::textdatum::middle_right);
  frame_.setTextColor(s.head.tunerEnabled ? kOrange : kGrey, 0x0209);
  frame_.drawString(s.head.tunerEnabled ? "ATU W TORZE" : "ATU POMINIETY",
                    314, 11);

  char text[48];
  const uint32_t endHz = swrScanCount_ ? swrScanHz_[swrScanCount_ - 1U]
                                      : swrScanStartHz_;

  constexpr int graphX = 29, graphY = 28, graphW = 283, graphH = 124;
  uint8_t measuredPoints = 0;
  uint8_t maximumRaw = 10;
  for (uint8_t i = 0; i < swrScanCount_; ++i) {
    if (swrScanRaw_[i] == 0) continue;
    ++measuredPoints;
    if (swrScanRaw_[i] > maximumRaw) maximumRaw = swrScanRaw_[i];
  }
  // A fixed 1.0-3.5 scale made a folded-back, badly mismatched antenna
  // (4:1 and above) look like an empty graph. Expand the scale with the data.
  float graphMaxSwr = ceilf(maximumRaw / 10.0f);
  if (graphMaxSwr < 3.0f) graphMaxSwr = 3.0f;
  if (graphMaxSwr > 25.0f) graphMaxSwr = 25.0f;
  frame_.setFont(&lgfx::fonts::DejaVu9);
  frame_.setTextSize(1.0f);
  frame_.setTextDatum(lgfx::textdatum::middle_right);
  for (uint8_t line = 0; line < 5; ++line) {
    const float ratio = 1.0f + (graphMaxSwr - 1.0f) * line / 4.0f;
    const int y = graphY + graphH - 1 -
        static_cast<int>((ratio - 1.0f) * (graphH - 3) /
                         (graphMaxSwr - 1.0f));
    frame_.drawFastHLine(graphX, y, graphW, kDarkBorder);
    snprintf(text, sizeof(text), "%.1f", ratio);
    frame_.setTextColor(kGrey, TFT_BLACK);
    frame_.drawString(text, graphX - 4, y);
  }

  int oldX = graphX;
  int oldY = graphY + graphH - 2;
  bool haveOld = false;
  for (uint8_t i = 0; i < swrScanCount_; ++i) {
    if (swrScanRaw_[i] == 0) {
      haveOld = false;
      continue;
    }
    const float ratio = clampValue(swrScanRaw_[i] / 10.0f, 1.0f,
                                   graphMaxSwr);
    const int x = graphX + static_cast<int>(i) * (graphW - 1) /
                                    (swrScanCount_ > 1 ? swrScanCount_ - 1 : 1);
    const int y = graphY + graphH - 2 - static_cast<int>(
        (ratio - 1.0f) * (graphH - 3) / (graphMaxSwr - 1.0f));
    if (haveOld && (i == 0 || swrScanBand_[i] == swrScanBand_[i - 1U])) {
      frame_.drawLine(oldX, oldY, x, y, kGreen);
    }
    frame_.fillCircle(x, y, 2, kGreen);
    oldX = x; oldY = y; haveOld = true;
  }

  frame_.setTextDatum(lgfx::textdatum::top_right);
  frame_.setTextColor(measuredPoints ? kGreen : kGrey, TFT_BLACK);
  snprintf(text, sizeof(text), "%u/%u PKT",
           static_cast<unsigned>(measuredPoints),
           static_cast<unsigned>(swrScanCount_));
  frame_.drawString(text, graphX + graphW - 3, graphY + 3);

  if (swrScanCount_ > 1) {
    const uint8_t markerPoint = swrScanActive_ ? swrScanPoint_ : 0;
    const int markerX = graphX + static_cast<int>(markerPoint) *
                                     (graphW - 1) / (swrScanCount_ - 1);
    for (int y = graphY; y < graphY + graphH; y += 5) {
      frame_.drawFastVLine(markerX, y, 3, kOrange);
    }
  }

  frame_.setFont(&lgfx::fonts::DejaVu9);
  frame_.setTextSize(1.0f);
  frame_.setTextColor(kGrey, TFT_BLACK);
  frame_.setTextDatum(lgfx::textdatum::top_left);
  snprintf(text, sizeof(text), "%.3f",
           (swrScanCount_ ? swrScanHz_[0] : swrScanStartHz_) / 1000000.0f);
  frame_.drawString(text, graphX, 154);
  frame_.setTextDatum(lgfx::textdatum::top_center);
  if (swrScanMode_ == SwrScanMode::HfHam) {
    snprintf(text, sizeof(text), "9 PASM");
  } else {
    snprintf(text, sizeof(text), "%.3f",
             (swrScanHz_[0] + endHz) / 2000000.0f);
  }
  frame_.drawString(text, graphX + graphW / 2, 154);
  frame_.setTextDatum(lgfx::textdatum::top_right);
  snprintf(text, sizeof(text), "%.3f", endHz / 1000000.0f);
  frame_.drawString(text, graphX + graphW, 154);

  auto card = [&](int x, int w, const char* label, const char* value,
                  uint16_t color) {
    frame_.fillRoundRect(x, 171, w, 39, 3, 0x0209);
    frame_.setFont(&lgfx::fonts::DejaVu9);
    frame_.setTextSize(1.0f);
    frame_.setTextDatum(lgfx::textdatum::top_left);
    frame_.setTextColor(kGrey, 0x0209);
    frame_.drawString(label, x + 5, 174);
    frame_.setFont(&lgfx::fonts::DejaVu12);
    frame_.setTextSize(1.0f);
    frame_.setTextColor(color, 0x0209);
    frame_.drawString(value, x + 5, 187);
  };
  char minimum[12];
  char minimumHz[20];
  char power[16];
  if (swrScanMinRaw_ != 255) {
    snprintf(minimum, sizeof(minimum), "%.2f", swrScanMinRaw_ / 10.0f);
    snprintf(minimumHz, sizeof(minimumHz), "%.3f",
             swrScanMinHz_ / 1000000.0f);
  } else {
    snprintf(minimum, sizeof(minimum), "--");
    snprintf(minimumHz, sizeof(minimumHz), "--");
  }
  if (swrScanPowerRaw_ > 0) {
    snprintf(power, sizeof(power), "%.1f W", swrScanPowerRaw_ / 10.0f);
  } else if (swrScanActive_ || swrScanWaitingRekey_) {
    snprintf(power, sizeof(power), "WAIT");
  } else {
    snprintf(power, sizeof(power), "--");
  }
  card(5, 101, "MINIMUM SWR", minimum, kGreen);
  card(110, 108, "CZESTOTLIWOSC", minimumHz, TFT_WHITE);
  card(222, 93, "MOC TX", power,
       swrScanPowerRaw_ > 0 ? kOrange : kGrey);

  const char* buttons[] = {
      "TRYB",
      swrScanMode_ == SwrScanMode::HfHam ? "--" : "SZER. -",
      swrScanMode_ == SwrScanMode::HfHam ? "--" : "SZER. +",
      "START", "STOP"};
  for (int i = 0; i < 5; ++i) {
    const int x = i * 64 + 1;
    frame_.fillRoundRect(x, 215, 62, 24, 2, 0x0209);
    frame_.drawRoundRect(x, 215, 62, 24, 2,
                         (i == 3 && swrScanActive_) ? kGreen : kDarkBorder);
    frame_.setFont(&lgfx::fonts::DejaVu9);
    frame_.setTextSize(1.0f);
    frame_.setTextDatum(lgfx::textdatum::middle_center);
    frame_.setTextColor(TFT_WHITE, 0x0209);
    frame_.drawString(buttons[i], x + 31, 227);
  }
  frame_.setFont(&lgfx::fonts::Font0);
  frame_.setTextSize(1.0f);
  frame_.setTextDatum(lgfx::textdatum::top_left);
}

void CydDisplay::updateSpectrum(const RuntimeSnapshot& s) {
  float db[g90::kFftBins];
  float spatial[g90::kFftBins];
  float sortedSpatial[g90::kFftBins];
  for (size_t i = 0; i < g90::kFftBins; ++i) {
    db[i] = 20.0f * log10f(static_cast<float>(s.fft[i] > 0 ? s.fft[i] : 1));
  }
  // The G90 FFT commonly contains a narrow DC/LO spur at the exact VFO
  // centre (between bins 79 and 80).  The three-bin spatial smoothing below
  // otherwise turns that one receiver artefact into a permanent hill on the
  // middle of the display.  Remove it only when both shoulders are flat and
  // the centre is clearly isolated; a real, wider signal is left untouched.
  constexpr size_t kCenterLeft = g90::kFftBins / 2U - 1U;
  constexpr size_t kCenterRight = g90::kFftBins / 2U;
  const float leftShoulder =
      (db[kCenterLeft - 3U] + db[kCenterLeft - 2U] +
       db[kCenterLeft - 1U]) / 3.0f;
  const float rightShoulder =
      (db[kCenterRight + 1U] + db[kCenterRight + 2U] +
       db[kCenterRight + 3U]) / 3.0f;
  const float centrePeak = fmaxf(db[kCenterLeft], db[kCenterRight]);
  if (fabsf(leftShoulder - rightShoulder) < 3.0f &&
      centrePeak - fmaxf(leftShoulder, rightShoulder) > 6.0f) {
    const float replacement =
        (db[kCenterLeft - 1U] + db[kCenterRight + 1U]) * 0.5f;
    db[kCenterLeft] = replacement;
    db[kCenterRight] = replacement;
  }
  for (size_t i = 0; i < g90::kFftBins; ++i) {
    const size_t left = i == 0 ? 0 : i - 1;
    const size_t right = i + 1U < g90::kFftBins ? i + 1U : i;
    spatial[i] = (db[left] + db[i] * 2.0f + db[right]) * 0.25f;
    sortedSpatial[i] = spatial[i];
  }
  // The initial percentile is used only to avoid teaching persistent carriers
  // to the per-bin noise estimator as if they were the receiver background.
  for (size_t i = 1; i < g90::kFftBins; ++i) {
    const float value = sortedSpatial[i];
    size_t j = i;
    while (j > 0 && sortedSpatial[j - 1] > value) {
      sortedSpatial[j] = sortedSpatial[j - 1];
      --j;
    }
    sortedSpatial[j] = value;
  }
  const float initialFloor = sortedSpatial[(g90::kFftBins * 28) / 100];
  const uint32_t frequencyHz = activeFrequency(s.head);
  const uint32_t frequencyDelta = frequencyHz > fftReferenceHz_
      ? frequencyHz - fftReferenceHz_ : fftReferenceHz_ - frequencyHz;
  const bool resetDsp = !fftDspReady_ || lastFftSequence_ == 0 ||
                        fftReferenceHz_ == 0 || frequencyDelta >= 24000U;

  if (!resetDsp && frequencyHz != fftReferenceHz_) {
    // The FFT bins are relative to the VFO.  When the encoder moves the VFO,
    // carry the learned envelopes to their new bin positions.  Keeping the
    // old values at the same indexes produced the wide diagonal fans visible
    // in the tuning video.
    const float binShift =
        static_cast<float>(static_cast<int64_t>(frequencyHz) -
                           static_cast<int64_t>(fftReferenceHz_)) *
        static_cast<float>(g90::kFftBins - 1U) / 48000.0f;
    auto reproject = [&](float* values, uint8_t edgeMode) {
      memcpy(db, values, sizeof(db));
      for (size_t destination = 0; destination < g90::kFftBins;
           ++destination) {
        const float source = static_cast<float>(destination) + binShift;
        if (source >= 0.0f &&
            source <= static_cast<float>(g90::kFftBins - 1U)) {
          const size_t left = static_cast<size_t>(floorf(source));
          const size_t right = left + 1U < g90::kFftBins ? left + 1U : left;
          const float fraction = source - static_cast<float>(left);
          values[destination] = db[left] + (db[right] - db[left]) * fraction;
        } else if (edgeMode == 0U) {
          values[destination] = spatial[destination];
        } else if (edgeMode == 1U) {
          values[destination] =
              fminf(spatial[destination], initialFloor + 1.5f);
        } else {
          values[destination] = fmaxf(
              0.0f, spatial[destination] - fftNoise_[destination] - 0.45f);
        }
      }
    };
    reproject(fftSmoothed_, 0U);
    reproject(fftNoise_, 1U);
    reproject(fftEnhanced_, 2U);
  }

  for (size_t i = 0; i < g90::kFftBins; ++i) {
    if (resetDsp) {
      fftSmoothed_[i] = spatial[i];
      // Preserve peaks present in the first frame instead of swallowing them
      // into the learned background.
      fftNoise_[i] = fminf(spatial[i], initialFloor + 1.5f);
      fftEnhanced_[i] = fmaxf(0.0f, spatial[i] - fftNoise_[i] - 0.45f);
    } else {
      const float envelopeAlpha = spatial[i] > fftSmoothed_[i] ? 0.58f : 0.20f;
      fftSmoothed_[i] += (spatial[i] - fftSmoothed_[i]) * envelopeAlpha;

      // Follow a falling noise floor quickly, but learn upward very slowly.
      // A CW carrier or a long SSB over must remain a signal, not background.
      const float noiseDelta = fftSmoothed_[i] - fftNoise_[i];
      const float noiseAlpha = noiseDelta < 0.0f ? 0.11f
          : (noiseDelta < 1.5f ? 0.012f : 0.0015f);
      fftNoise_[i] += noiseDelta * noiseAlpha;
      const float target = fmaxf(0.0f,
                                 fftSmoothed_[i] - fftNoise_[i] - 0.45f);
      const float signalAlpha = target > fftEnhanced_[i] ? 0.68f : 0.16f;
      fftEnhanced_[i] += (target - fftEnhanced_[i]) * signalAlpha;
    }
  }
  fftReferenceHz_ = frequencyHz;
  fftDspReady_ = true;
}

float CydDisplay::normalizedSpectrumLevel(float value) const {
  const float floorDb = settings_.get().waterfallLowDb;
  const float ceilingDb = settings_.get().waterfallHighDb;
  const float linear = clampValue(
      (value - floorDb) / (ceilingDb - floorDb),
      0.0f, 1.0f);
  return powf(linear, kSpectrumDisplayGamma);
}

static float linearSpectrumLevel(float value, uint8_t lowDb,
                                 uint8_t highDb) {
  const float span = static_cast<float>(highDb > lowDb ? highDb - lowDb : 1);
  return clampValue((value - static_cast<float>(lowDb)) / span, 0.0f, 1.0f);
}

void CydDisplay::drawSpectrumTrace(int16_t y, int16_t height,
                                   const RuntimeSnapshot& s) {
  frame_.fillRect(0, y, 320, height, TFT_BLACK);
  for (int x = 0; x <= 320; x += 80) {
    frame_.drawFastVLine(x == 320 ? 319 : x, y, height, 0x10A4);
  }
  frame_.drawFastHLine(0, y + height / 2, 320, 0x10A4);

  int32_t low = s.head.filterLowHz;
  int32_t high = s.head.filterHighHz;
  const g90::RadioMode mode = activeMode(s.head);
  if (mode == g90::RadioMode::LSB ||
      mode == g90::RadioMode::LD ||
      mode == g90::RadioMode::CWR) {
    const int32_t oldLow = low;
    low = -high;
    high = -oldLow;
  } else if (mode == g90::RadioMode::CW) {
    low = -static_cast<int32_t>(s.head.filterHighHz) / 2;
    high = static_cast<int32_t>(s.head.filterHighHz) / 2;
  }
  const int passbandX0 = clampValue<int>(160 + low * 320 / 48000, 0, 319);
  const int passbandX1 = clampValue<int>(160 + high * 320 / 48000, 0, 319);
  if (passbandX1 > passbandX0) {
    frame_.fillRect(passbandX0, y + 1, passbandX1 - passbandX0 + 1,
                    height - 2, 0x0947);
  }

  int prevX = 0;
  int prevY = y + height - 2;
  for (size_t i = 0; i < g90::kFftBins; ++i) {
    // Keep height linear with the configured LOW/HIGH thresholds. Palette
    // gamma remains separate, so changing the range visibly changes bar
    // height instead of only shifting its colour.
    const float n = linearSpectrumLevel(fftSmoothed_[i],
                                        settings_.get().waterfallLowDb,
                                        settings_.get().waterfallHighDb);
    const int x = static_cast<int>(i * 319U / (g90::kFftBins - 1U));
    const int pointY = y + height - 2 - static_cast<int>(n * (height - 4));
    const uint16_t fill = x >= passbandX0 && x <= passbandX1
        ? 0x12CB : kSpectrumFill;
    frame_.fillRect(x, pointY, 3, y + height - 1 - pointY, fill);
    if (i) frame_.drawLine(prevX, prevY, x, pointY, 0x6E7F);
    prevX = x;
    prevY = pointY;
  }
  frame_.setFont(&lgfx::fonts::DejaVu9);
  frame_.setTextSize(1.0f);
  frame_.setTextColor(kGrey, TFT_BLACK);
  frame_.setTextDatum(lgfx::textdatum::top_left);
  frame_.drawString("-24k", 2, y + 2);
  frame_.setTextDatum(lgfx::textdatum::top_right);
  frame_.drawString("+24k", 317, y + 2);
}

void CydDisplay::captureWaterfallRow() {
  waterfallHead_ = static_cast<uint8_t>(
      (waterfallHead_ + kWaterfallRows - 1U) % kWaterfallRows);
  waterfallCenterHz_[waterfallHead_] = fftReferenceHz_;
  for (size_t bin = 0; bin < g90::kFftBins; ++bin) {
    waterfallHistory_[waterfallHead_][bin] = static_cast<uint8_t>(
        clampValue<int>(static_cast<int>(fftSmoothed_[bin] * 2.0f + 0.5f),
                        0, 255));
  }
  if (waterfallRowsUsed_ < kWaterfallRows) ++waterfallRowsUsed_;
}

void CydDisplay::drawWaterfall(int16_t y, int16_t height) {
  frame_.fillRect(1, y, 318, height, TFT_BLACK);
  const uint8_t rows = static_cast<uint8_t>(
      clampValue<int16_t>(height, 0, kWaterfallRows));
  constexpr int64_t kBinStepQ16 =
      (static_cast<int64_t>(g90::kFftBins - 1U) << 16U) / 317LL;
  constexpr int64_t kLastBinQ16 =
      static_cast<int64_t>(g90::kFftBins - 1U) << 16U;
  for (uint8_t row = 0; row < rows && row < waterfallRowsUsed_; ++row) {
    const uint8_t historyRow = static_cast<uint8_t>(
        (waterfallHead_ + row) % kWaterfallRows);
    const uint32_t rowCenterHz = waterfallCenterHz_[historyRow];
    if (rowCenterHz == 0U || fftReferenceHz_ == 0U) continue;
    // Draw every stored line on the current absolute-frequency axis.  One
    // kilohertz of tuning therefore moves old data by ~3.3 FFT bins instead
    // of leaving stale bins behind as diagonal/triangular smears.
    const int64_t centerDeltaHz =
        static_cast<int64_t>(fftReferenceHz_) - rowCenterHz;
    int64_t sourceQ16 = centerDeltaHz *
        static_cast<int64_t>(g90::kFftBins - 1U) * 65536LL / 48000LL;
    for (uint16_t x = 0; x < 318U; ++x) {
      if (sourceQ16 >= 0 && sourceQ16 <= kLastBinQ16) {
        const size_t left = static_cast<size_t>(sourceQ16 >> 16U);
        const size_t right = left + 1U < g90::kFftBins ? left + 1U : left;
        const uint32_t fraction = static_cast<uint32_t>(sourceQ16 & 0xFFFFU);
        const uint16_t level = static_cast<uint16_t>(
            (static_cast<uint32_t>(waterfallHistory_[historyRow][left]) *
                 (65536U - fraction) +
             static_cast<uint32_t>(waterfallHistory_[historyRow][right]) *
                 fraction + 32768U) >> 16U);
        const uint8_t paletteIndex = static_cast<uint8_t>(
            normalizedSpectrumLevel(level * 0.5f) * 255.0f + 0.5f);
        frame_.drawPixel(x + 1, y + row,
                         waterfallPalette_[paletteIndex]);
      }
      sourceQ16 += kBinStepQ16;
    }
  }
}

void CydDisplay::clearWaterfall() {
  memset(waterfallHistory_, 0, sizeof(waterfallHistory_));
  memset(waterfallCenterHz_, 0, sizeof(waterfallCenterHz_));
  waterfallHead_ = 0;
  waterfallRowsUsed_ = 0;
}

void CydDisplay::rebuildWaterfallPalette() {
  for (uint16_t i = 0; i < 256U; ++i) {
    waterfallPalette_[i] = waterfallColor(i / 255.0f);
  }
}

void CydDisplay::drawMenu(const RuntimeSnapshot& s) {
  frame_.fillRect(0, kHeaderH, 320, kContentBottom - kHeaderH, TFT_BLACK);
  static const char* frontEndNames[] = {"IPO", "PREAMP", "ATT"};
  static const char* agcNames[] = {"OFF", "FAST", "SLOW", "AUTO"};
  static const char* tftNames[] = {"AUTO", "ECO", "SMOOTH"};
  static const char* themeNames[] = {"CYAN", "AMBER", "GREEN"};

  for (int16_t slot = 0; slot < kMenuRows; ++slot) {
    const uint8_t item = static_cast<uint8_t>(menuScroll_ + slot);
    if (item >= kMenuItemCount) break;
    const int16_t y = kMenuY + slot * kMenuRowH;
    const bool selected = item == menuSelected_;
    const uint16_t rowBg = selected ? 0x1266 : TFT_BLACK;
    uint16_t category = kBlue;
    if (item >= MenuFilterLow && item <= MenuAgc) category = kGreen;
    else if (item >= MenuRfPower && item <= MenuTuner) category = kRed;
    else if (item == MenuSwrAnalyzer || item == MenuSwrHf) category = kOrange;
    else if (item >= MenuProfile) category = kGrey;
    if (selected) {
      frame_.fillRoundRect(4, y + 1, 312, kMenuRowH - 2, 5, rowBg);
      frame_.fillRoundRect(4, y + 4, 3, kMenuRowH - 8, 1, category);
    }

    const char* label = "";
    const char* actionText = nullptr;
    char value[40]{};
    switch (static_cast<MenuItem>(item)) {
      case MenuVfoA:
        label = "VFO A";
        snprintf(value, sizeof(value), "%lu.%03lu.%03lu",
                 static_cast<unsigned long>(s.head.freqAHz / 1000000UL),
                 static_cast<unsigned long>((s.head.freqAHz / 1000UL) % 1000UL),
                 static_cast<unsigned long>(s.head.freqAHz % 1000UL));
        break;
      case MenuBand: label = "ACTIVE BAND"; snprintf(value, sizeof(value), "%s", bandName(activeFrequency(s.head))); break;
      case MenuModeA: label = "MODE A"; snprintf(value, sizeof(value), "%s", g90::modeName(s.head.modeA)); break;
      case MenuVfoB:
        label = "VFO B";
        snprintf(value, sizeof(value), "%lu.%03lu.%03lu",
                 static_cast<unsigned long>(s.head.freqBHz / 1000000UL),
                 static_cast<unsigned long>((s.head.freqBHz / 1000UL) % 1000UL),
                 static_cast<unsigned long>(s.head.freqBHz % 1000UL));
        break;
      case MenuModeB: label = "MODE B"; snprintf(value, sizeof(value), "%s", g90::modeName(s.head.modeB)); break;
      case MenuStep:
        label = "TUNING STEP";
        if (settings_.get().tuneStepHz >= 1000U) {
          snprintf(value, sizeof(value), "%lu kHz",
                   static_cast<unsigned long>(settings_.get().tuneStepHz / 1000U));
        } else {
          snprintf(value, sizeof(value), "%lu Hz",
                   static_cast<unsigned long>(settings_.get().tuneStepHz));
        }
        break;
      case MenuFilterLow: label = "FILTER LOW"; snprintf(value, sizeof(value), "%u Hz", s.head.filterLowHz); break;
      case MenuFilterHigh: label = "FILTER HIGH"; snprintf(value, sizeof(value), "%u Hz", s.head.filterHighHz); break;
      case MenuVolume: label = "AF VOLUME"; snprintf(value, sizeof(value), "%u / 28", s.head.volume); break;
      case MenuSquelch: label = "SQUELCH"; snprintf(value, sizeof(value), "%u / 10", s.head.sqlLevel); break;
      case MenuFrontEnd: label = "RF FRONT END"; snprintf(value, sizeof(value), "%s", frontEndNames[s.head.attMode % 3U]); break;
      case MenuAgc: label = "AGC"; snprintf(value, sizeof(value), "%s", agcNames[s.head.agc % 4U]); break;
      case MenuRfGain: label = "RF GAIN"; snprintf(value, sizeof(value), "%u%%", s.head.rfGain); break;
      case MenuRit: label = "RIT"; snprintf(value, sizeof(value), "%+d Hz", s.head.ritHz); break;
      case MenuNoiseBlanker: label = "NOISE BLANKER"; snprintf(value, sizeof(value), "%s", s.head.noiseBlankerEnabled ? "ON" : "OFF"); break;
      case MenuNoiseBlankerLevel: label = "NB LEVEL"; snprintf(value, sizeof(value), "%u / 10", s.head.nbLevel); break;
      case MenuNoiseBlankerWidth: label = "NB WIDTH"; snprintf(value, sizeof(value), "%u / 10", s.head.nbWidth); break;
      case MenuCompressor: label = "MIC COMPRESSOR"; snprintf(value, sizeof(value), "%s", s.head.compressorEnabled ? "ON" : "OFF"); break;
      case MenuRfPower: label = "RF POWER"; snprintf(value, sizeof(value), "%u W", s.head.rfPower); break;
      case MenuMicGain: label = "MIC GAIN"; snprintf(value, sizeof(value), "%u / 20", s.head.micGain); break;
      case MenuSwrThreshold: label = "SWR PROTECTION"; snprintf(value, sizeof(value), "%.1f", 1.8f + s.head.swrThresholdRaw * 0.2f); break;
      case MenuTuner: label = "ANTENNA TUNER"; snprintf(value, sizeof(value), "%s", s.head.tunerEnabled ? "ATU IN LINE" : "BYPASS / ANT"); break;
      case MenuSwrAnalyzer: label = "SWR ANALYZER"; snprintf(value, sizeof(value), "5 W / %s", s.head.tunerEnabled ? "ATU" : "ANT"); actionText = "OPEN"; break;
      case MenuSwrHf: label = "SWR KF HAM"; snprintf(value, sizeof(value), "9 PASM / 5 W"); actionText = "OPEN"; break;
      case MenuProfile: label = "G90 FW PROFILE"; snprintf(value, sizeof(value), "%s", g90::profileName(s.profile)); break;
      case MenuFftScale:
        label = "FFT SCALE (FW 1.78)";
        if (s.profile == g90::FirmwareProfile::V178) snprintf(value, sizeof(value), "%u / 10", s.head.fftScale);
        else snprintf(value, sizeof(value), "FIXED");
        break;
      case MenuCwSpeed: label = "CW SPEED"; snprintf(value, sizeof(value), "%u WPM", s.head.cwWpm); break;
      case MenuCwQsk: label = "CW QSK"; snprintf(value, sizeof(value), "%s", s.head.cwQskEnabled ? "ON" : "OFF"); break;
      case MenuCwQskTime: label = "CW QSK TIME"; snprintf(value, sizeof(value), "%u ms", s.head.cwQskTimeRaw * 100U); break;
      case MenuCwRatio: label = "CW DOT/DASH"; snprintf(value, sizeof(value), "1:%.1f", 2.0f + s.head.cwRatioRaw / 10.0f); break;
      case MenuCwKeyerMode: {
        static const char* keyerNames[] = {"MANUAL", "AUTO-L", "AUTO-R"};
        label = "CW KEYER";
        snprintf(value, sizeof(value), "%s", keyerNames[s.head.cwKeyerMode % 3U]);
        break;
      }
      case MenuCwMode: label = "CW IAMBIC"; snprintf(value, sizeof(value), "MODE %c", s.head.cwModeB ? 'B' : 'A'); break;
      case MenuCwDisplay: label = "CW DECODER"; snprintf(value, sizeof(value), "%s", s.head.cwDisplayEnabled ? "ON" : "OFF"); break;
      case MenuBeep: label = "KEY BEEP"; snprintf(value, sizeof(value), "%s", s.head.beepEnabled ? "ON" : "OFF"); break;
      case MenuAuxIn: label = "LINE IN LEVEL"; snprintf(value, sizeof(value), "%u / 15", s.head.auxInVolume); break;
      case MenuAuxOut: label = "LINE OUT LEVEL"; snprintf(value, sizeof(value), "%u / 15", s.head.auxOutVolume); break;
      case MenuTftPolicy: label = "DISPLAY MODE"; snprintf(value, sizeof(value), "%s", tftNames[settings_.get().tftPolicy % 3U]); break;
      case MenuBrightness: label = "BRIGHTNESS"; snprintf(value, sizeof(value), "%u / 255", settings_.get().brightness); break;
      case MenuColorTheme: label = "COLOR THEME"; snprintf(value, sizeof(value), "%s", themeNames[settings_.get().colorTheme % 3U]); break;
      case MenuWaterfallLow: label = "WATERFALL LOW"; snprintf(value, sizeof(value), "%u dB", settings_.get().waterfallLowDb); break;
      case MenuWaterfallHigh: label = "WATERFALL HIGH"; snprintf(value, sizeof(value), "%u dB", settings_.get().waterfallHighDb); break;
      case MenuUartRx: label = "G90 UART RX"; snprintf(value, sizeof(value), "GPIO %u", stagedRxPin_); break;
      case MenuUartTx: label = "G90 UART TX"; snprintf(value, sizeof(value), "GPIO %u", stagedTxPin_); break;
      case MenuApplyUart: label = "UART PINS"; snprintf(value, sizeof(value), "RX%u  TX%u", stagedRxPin_, stagedTxPin_); actionText = "APPLY"; break;
      case MenuTouchCal: label = "TOUCH CALIBRATION"; snprintf(value, sizeof(value), "4 points"); actionText = "START"; break;
      case MenuWifi:
        label = "WI-FI STATUS";
        if (WiFi.status() == WL_CONNECTED) snprintf(value, sizeof(value), "%d dBm  %s", WiFi.RSSI(), WiFi.localIP().toString().c_str());
        else snprintf(value, sizeof(value), "OFFLINE");
        break;
      case MenuItemCount: break;
    }

    (void)actionText;
    frame_.setFont(&lgfx::fonts::DejaVu9);
    frame_.setTextSize(1.0f);
    frame_.setTextDatum(lgfx::textdatum::middle_left);
    frame_.setTextColor(selected ? TFT_WHITE : kGrey, rowBg);
    if (!selected) frame_.fillCircle(8, y + kMenuRowH / 2, 2, category);
    frame_.drawString(label, 14, y + kMenuRowH / 2);
    frame_.setTextDatum(lgfx::textdatum::middle_right);
    frame_.setTextColor(selected ? kOrange : TFT_WHITE, rowBg);
    frame_.drawString(value, 313, y + kMenuRowH / 2);
  }

  // Thin scrollbar gives an immediate sense of position without wasting width.
  constexpr int16_t trackY = kMenuY;
  constexpr int16_t trackH = kMenuRows * kMenuRowH - 2;
  const int16_t maxScroll = kMenuItemCount - kMenuRows;
  const int16_t thumbH = (trackH * kMenuRows) / kMenuItemCount;
  const int16_t thumbY = trackY + (maxScroll ? menuScroll_ * (trackH - thumbH) / maxScroll : 0);
  frame_.fillRect(319, trackY, 1, trackH, 0x2945);
  frame_.fillRect(319, thumbY, 1, thumbH, kOrange);

  frame_.fillRect(0, kMenuButtonsY, 320, 26, 0x0209);
  for (int i = 0; i < 5; ++i) {
    const int x = i * 64 + 1;
    const int16_t cx = x + 31;
    const int16_t cy = kMenuButtonsY + 13;
    frame_.fillRoundRect(x + 5, kMenuButtonsY + 3, 52, 20, 7, kPanel);
    if (i == 0) {
      frame_.fillTriangle(cx, cy - 6, cx - 6, cy + 3, cx + 6, cy + 3,
                          kBlue);
    } else if (i == 1) {
      frame_.fillTriangle(cx, cy + 6, cx - 6, cy - 3, cx + 6, cy - 3,
                          kBlue);
    } else if (i == 2) {
      frame_.fillRoundRect(cx - 7, cy - 2, 14, 4, 2, kOrange);
    } else if (i == 3) {
      frame_.fillRoundRect(cx - 7, cy - 2, 14, 4, 2, kGreen);
      frame_.fillRoundRect(cx - 2, cy - 7, 4, 14, 2, kGreen);
    } else {
      // Home icon: explicit return to the radio screen, no ambiguous hamburger.
      frame_.fillTriangle(cx, cy - 7, cx - 9, cy, cx + 9, cy, kBlue);
      frame_.fillRoundRect(cx - 7, cy - 1, 14, 8, 2, kBlue);
      frame_.fillRect(cx - 2, cy + 2, 4, 5, kPanel);
    }
  }
  frame_.setFont(&lgfx::fonts::Font0);
  frame_.setTextSize(1.0f);
  frame_.setTextDatum(lgfx::textdatum::top_left);
}

void CydDisplay::adjustMenuItem(uint8_t item, int8_t direction,
                                uint32_t nowMs) {
  const RuntimeSnapshot s = state_.snapshot(nowMs);
  char json[128];
  switch (static_cast<MenuItem>(item)) {
    case MenuVfoA: {
      const int32_t delta = static_cast<int32_t>(settings_.get().tuneStepHz) * direction;
      const int64_t next = clampValue<int64_t>(
          static_cast<int64_t>(s.head.freqAHz) + delta,
          100000LL, 60000000LL);
      snprintf(json, sizeof(json), "{\"cmd\":\"frequency_a\",\"hz\":%lu}",
               static_cast<unsigned long>(next));
      sendCommand(json);
      break;
    }
    case MenuBand:
      snprintf(json, sizeof(json), "{\"cmd\":\"frequency\",\"hz\":%lu}",
               static_cast<unsigned long>(
                   adjacentBandFrequency(activeFrequency(s.head), direction)));
      sendCommand(json);
      break;
    case MenuModeA: {
      const auto mode = cycleMode(s.head.modeA, direction, s.profile);
      snprintf(json, sizeof(json), "{\"cmd\":\"mode_a\",\"value\":\"%s\"}", g90::modeName(mode));
      sendCommand(json);
      break;
    }
    case MenuVfoB: {
      const int64_t next = clampValue<int64_t>(
          static_cast<int64_t>(s.head.freqBHz) +
              static_cast<int64_t>(settings_.get().tuneStepHz) * direction,
          100000LL, 60000000LL);
      snprintf(json, sizeof(json), "{\"cmd\":\"frequency_b\",\"hz\":%lu}", static_cast<unsigned long>(next));
      sendCommand(json);
      break;
    }
    case MenuModeB: {
      const auto mode = cycleMode(s.head.modeB, direction, s.profile);
      snprintf(json, sizeof(json), "{\"cmd\":\"mode_b\",\"value\":\"%s\"}", g90::modeName(mode));
      sendCommand(json);
      break;
    }
    case MenuStep: {
      static const uint32_t steps[] = {10, 100, 500, 1000, 5000, 10000};
      size_t index = 0;
      while (index < 6 && steps[index] != settings_.get().tuneStepHz) ++index;
      if (index >= 6) index = 3;
      const uint32_t next = steps[wrappedIndex(index, direction, 6)];
      snprintf(json, sizeof(json), "{\"cmd\":\"tune_step\",\"value\":%lu}", static_cast<unsigned long>(next));
      sendCommand(json);
      break;
    }
    case MenuFilterLow: {
      const int low = clampValue<int>(static_cast<int>(s.head.filterLowHz) + direction * 50,
                                      0, s.head.filterHighHz);
      snprintf(json, sizeof(json), "{\"cmd\":\"filter\",\"low\":%d,\"high\":%u}", low, s.head.filterHighHz);
      sendCommand(json);
      break;
    }
    case MenuFilterHigh: {
      const int high = clampValue<int>(static_cast<int>(s.head.filterHighHz) + direction * 50,
                                       s.head.filterLowHz, 12750);
      snprintf(json, sizeof(json), "{\"cmd\":\"filter\",\"low\":%u,\"high\":%d}", s.head.filterLowHz, high);
      sendCommand(json);
      break;
    }
    case MenuVolume:
      snprintf(json, sizeof(json), "{\"cmd\":\"volume\",\"value\":%d}",
               clampValue<int>(static_cast<int>(s.head.volume) + direction, 0, 28));
      sendCommand(json); break;
    case MenuSquelch:
      snprintf(json, sizeof(json), "{\"cmd\":\"sql\",\"value\":%d}",
               clampValue<int>(static_cast<int>(s.head.sqlLevel) + direction, 0, 10));
      sendCommand(json); break;
    case MenuFrontEnd:
      snprintf(json, sizeof(json), "{\"cmd\":\"att\",\"value\":%u}",
               static_cast<unsigned>(wrappedIndex(s.head.attMode % 3U, direction, 3)));
      sendCommand(json); break;
    case MenuAgc:
      snprintf(json, sizeof(json), "{\"cmd\":\"agc\",\"value\":%u}",
               static_cast<unsigned>(wrappedIndex(s.head.agc % 4U, direction, 4)));
      sendCommand(json); break;
    case MenuRfGain:
      snprintf(json, sizeof(json), "{\"cmd\":\"rf_gain\",\"value\":%d}",
               clampValue<int>(static_cast<int>(s.head.rfGain) + direction, 0, 100));
      sendCommand(json); break;
    case MenuRit:
      snprintf(json, sizeof(json), "{\"cmd\":\"rit\",\"value\":%d}",
               clampValue<int>(static_cast<int>(s.head.ritHz) + direction * 10, -500, 500));
      sendCommand(json); break;
    case MenuNoiseBlanker:
      snprintf(json, sizeof(json),
               "{\"cmd\":\"noise_blanker\",\"enabled\":%s}",
               s.head.noiseBlankerEnabled ? "false" : "true");
      sendCommand(json); break;
    case MenuNoiseBlankerLevel:
      snprintf(json, sizeof(json), "{\"cmd\":\"nb_level\",\"value\":%d}",
               clampValue<int>(static_cast<int>(s.head.nbLevel) + direction, 0, 10));
      sendCommand(json); break;
    case MenuNoiseBlankerWidth:
      snprintf(json, sizeof(json), "{\"cmd\":\"nb_width\",\"value\":%d}",
               clampValue<int>(static_cast<int>(s.head.nbWidth) + direction, 0, 10));
      sendCommand(json); break;
    case MenuCompressor:
      snprintf(json, sizeof(json),
               "{\"cmd\":\"compressor\",\"enabled\":%s}",
               s.head.compressorEnabled ? "false" : "true");
      sendCommand(json); break;
    case MenuRfPower:
      snprintf(json, sizeof(json), "{\"cmd\":\"rf_power\",\"value\":%d}",
               clampValue<int>(static_cast<int>(s.head.rfPower) + direction, 1, 20));
      sendCommand(json); break;
    case MenuMicGain:
      snprintf(json, sizeof(json), "{\"cmd\":\"mic_gain\",\"value\":%d}",
               clampValue<int>(static_cast<int>(s.head.micGain) + direction, 0, 20));
      sendCommand(json); break;
    case MenuSwrThreshold:
      snprintf(json, sizeof(json), "{\"cmd\":\"swr_threshold\",\"value\":%d}",
               clampValue<int>(static_cast<int>(s.head.swrThresholdRaw) + direction, 0, 9));
      sendCommand(json); break;
    case MenuTuner:
      snprintf(json, sizeof(json), "{\"cmd\":\"tuner\",\"enabled\":%s}",
               s.head.tunerEnabled ? "false" : "true");
      sendCommand(json); break;
    case MenuSwrAnalyzer:
      swrScanMode_ = SwrScanMode::Local;
      swrOverlay_ = true;
      startSwrScanner(nowMs);
      break;
    case MenuSwrHf:
      swrScanMode_ = SwrScanMode::HfHam;
      swrOverlay_ = true;
      startSwrScanner(nowMs);
      break;
    case MenuProfile: {
      const size_t next = wrappedIndex(static_cast<size_t>(s.profile), direction, 3);
      const auto profile = static_cast<g90::FirmwareProfile>(next);
      snprintf(json, sizeof(json), "{\"cmd\":\"profile\",\"value\":\"%s\"}", g90::profileName(profile));
      sendCommand(json);
      break;
    }
    case MenuFftScale:
      if (s.profile == g90::FirmwareProfile::V178) {
        const int next = clampValue<int>(static_cast<int>(s.head.fftScale) + direction, 1, 10);
        snprintf(json, sizeof(json), "{\"cmd\":\"fft_scale\",\"value\":%d}", next);
        sendCommand(json);
      }
      break;
    case MenuCwSpeed:
      snprintf(json, sizeof(json), "{\"cmd\":\"cw_speed\",\"value\":%d}",
               clampValue<int>(static_cast<int>(s.head.cwWpm) + direction, 5, 50));
      sendCommand(json); break;
    case MenuCwQsk:
      snprintf(json, sizeof(json), "{\"cmd\":\"cw_qsk\",\"enabled\":%s}",
               s.head.cwQskEnabled ? "false" : "true");
      sendCommand(json); break;
    case MenuCwQskTime:
      snprintf(json, sizeof(json), "{\"cmd\":\"cw_qsk_time\",\"value\":%d}",
               clampValue<int>(static_cast<int>(s.head.cwQskTimeRaw) + direction, 0, 20));
      sendCommand(json); break;
    case MenuCwRatio:
      snprintf(json, sizeof(json), "{\"cmd\":\"cw_ratio\",\"value\":%d}",
               clampValue<int>(static_cast<int>(s.head.cwRatioRaw) + direction, 0, 15));
      sendCommand(json); break;
    case MenuCwKeyerMode:
      snprintf(json, sizeof(json), "{\"cmd\":\"cw_keyer_mode\",\"value\":%u}",
               static_cast<unsigned>(wrappedIndex(s.head.cwKeyerMode % 3U, direction, 3)));
      sendCommand(json); break;
    case MenuCwMode:
      snprintf(json, sizeof(json), "{\"cmd\":\"cw_mode_b\",\"enabled\":%s}",
               s.head.cwModeB ? "false" : "true");
      sendCommand(json); break;
    case MenuCwDisplay:
      snprintf(json, sizeof(json), "{\"cmd\":\"cw_display\",\"enabled\":%s}",
               s.head.cwDisplayEnabled ? "false" : "true");
      sendCommand(json); break;
    case MenuBeep:
      snprintf(json, sizeof(json), "{\"cmd\":\"beep\",\"enabled\":%s}",
               s.head.beepEnabled ? "false" : "true");
      sendCommand(json); break;
    case MenuAuxIn:
      snprintf(json, sizeof(json), "{\"cmd\":\"aux_in\",\"value\":%d}",
               clampValue<int>(static_cast<int>(s.head.auxInVolume) + direction, 0, 15));
      sendCommand(json); break;
    case MenuAuxOut:
      snprintf(json, sizeof(json), "{\"cmd\":\"aux_out\",\"value\":%d}",
               clampValue<int>(static_cast<int>(s.head.auxOutVolume) + direction, 0, 15));
      sendCommand(json); break;
    case MenuTftPolicy: {
      const size_t next = wrappedIndex(settings_.get().tftPolicy % 3U, direction, 3);
      snprintf(json, sizeof(json), "{\"cmd\":\"tft_settings\",\"policy\":%u,\"brightness\":%u}",
               static_cast<unsigned>(next), settings_.get().brightness);
      sendCommand(json);
      break;
    }
    case MenuBrightness: {
      const int next = clampValue<int>(static_cast<int>(settings_.get().brightness) + direction * 8, 16, 255);
      snprintf(json, sizeof(json), "{\"cmd\":\"tft_settings\",\"policy\":%u,\"brightness\":%d}",
               settings_.get().tftPolicy, next);
      sendCommand(json);
      break;
    }
    case MenuColorTheme: {
      const size_t next = wrappedIndex(settings_.get().colorTheme % 3U,
                                       direction, 3);
      snprintf(json, sizeof(json), "{\"cmd\":\"tft_theme\",\"value\":%u}",
               static_cast<unsigned>(next));
      sendCommand(json);
      break;
    }
    case MenuWaterfallLow: {
      const int next = clampValue<int>(
          static_cast<int>(settings_.get().waterfallLowDb) + direction,
          8, settings_.get().waterfallHighDb - 6);
      snprintf(json, sizeof(json),
               "{\"cmd\":\"waterfall_levels\",\"low\":%d,\"high\":%u}",
               next, settings_.get().waterfallHighDb);
      sendCommand(json);
      break;
    }
    case MenuWaterfallHigh: {
      const int next = clampValue<int>(
          static_cast<int>(settings_.get().waterfallHighDb) + direction,
          settings_.get().waterfallLowDb + 6, 72);
      snprintf(json, sizeof(json),
               "{\"cmd\":\"waterfall_levels\",\"low\":%u,\"high\":%d}",
               settings_.get().waterfallLowDb, next);
      sendCommand(json);
      break;
    }
    case MenuUartRx: {
      static const uint8_t pins[] = {4, 17, 34};
      size_t index = 0;
      while (index < sizeof(pins) && pins[index] != stagedRxPin_) ++index;
      if (index >= sizeof(pins)) index = 0;
      do { index = wrappedIndex(index, direction, sizeof(pins)); }
      while (pins[index] == stagedTxPin_);
      stagedRxPin_ = pins[index];
      break;
    }
    case MenuUartTx: {
      static const uint8_t pins[] = {4, 17};
      size_t index = 0;
      while (index < sizeof(pins) && pins[index] != stagedTxPin_) ++index;
      if (index >= sizeof(pins)) index = 0;
      do { index = wrappedIndex(index, direction, sizeof(pins)); }
      while (pins[index] == stagedRxPin_);
      stagedTxPin_ = pins[index];
      break;
    }
    case MenuApplyUart:
      snprintf(json, sizeof(json), "{\"cmd\":\"uart_pins\",\"rx\":%u,\"tx\":%u}", stagedRxPin_, stagedTxPin_);
      sendCommand(json);
      break;
    case MenuTouchCal: calibrateTouch(); break;
    case MenuWifi:
    case MenuItemCount: break;
  }
}

void CydDisplay::drawButton(int16_t x, int16_t y, int16_t w, int16_t h,
                            const char* text, uint16_t color, bool active) {
  const uint16_t fill = active ? color : kPanel;
  const uint16_t foreground = active && color != kOrange ? TFT_WHITE : color;
  frame_.fillRoundRect(x, y, w, h, 5, fill);
  frame_.drawRoundRect(x, y, w, h, 5, color);
  frame_.setTextSize(h >= 50 ? 3 : ((h >= 30 || strlen(text) == 1) ? 2 : 1));
  frame_.setTextColor(foreground, fill);
  const int textWidth = frame_.textWidth(text);
  const int textHeight = frame_.fontHeight();
  frame_.setCursor(x + (w - textWidth) / 2, y + (h - textHeight) / 2);
  frame_.print(text);
}

void CydDisplay::prepareSwrScanPoints() {
  memset(swrScanRaw_, 0, sizeof(swrScanRaw_));
  memset(swrScanBand_, 0, sizeof(swrScanBand_));
  memset(swrScanHz_, 0, sizeof(swrScanHz_));

  if (swrScanMode_ == SwrScanMode::HfHam) {
    swrScanCount_ = 0;
    for (uint8_t band = 0;
         band < sizeof(kHfScanBands) / sizeof(kHfScanBands[0]); ++band) {
      const uint32_t width = kHfScanBands[band].highHz -
                             kHfScanBands[band].lowHz;
      for (uint8_t point = 0; point < kHfScanPointsPerBand; ++point) {
        const uint8_t index = swrScanCount_++;
        swrScanHz_[index] = kHfScanBands[band].lowHz +
            width * point / (kHfScanPointsPerBand - 1U);
        swrScanBand_[index] = band;
      }
    }
    swrScanStartHz_ = swrScanHz_[0];
    swrScanStepHz_ = 0;
    return;
  }

  swrScanSpanIndex_ %= kSwrLocalSpanCount;
  const uint32_t span = kSwrLocalSpansHz[swrScanSpanIndex_];
  swrScanStepHz_ = kSwrLocalStepsHz[swrScanSpanIndex_];
  const uint16_t count = static_cast<uint16_t>(span / swrScanStepHz_ + 1U);
  swrScanCount_ = static_cast<uint8_t>(count > 151 ? 151 : count);

  const uint32_t covered = (swrScanCount_ - 1U) * swrScanStepHz_;
  const uint32_t originalHz = activeFrequency(swrScanOriginal_);
  swrScanStartHz_ = originalHz > covered / 2U
      ? originalHz - covered / 2U : 100000U;
  if (swrScanStartHz_ < 100000U) swrScanStartHz_ = 100000U;
  if (swrScanStartHz_ + covered > 60000000U) {
    swrScanStartHz_ = 60000000U - covered;
  }
  for (uint8_t i = 0; i < swrScanCount_; ++i) {
    swrScanHz_[i] = swrScanStartHz_ + i * swrScanStepHz_;
  }
}

void CydDisplay::startSwrScanner(uint32_t nowMs) {
  if (swrScanActive_ || swrScanWaitingRekey_) return;
  const RuntimeSnapshot initial = state_.snapshot(nowMs);
  if (!initial.baseConnected || initial.ptt || initial.tune) {
    state_.setWarning("SWR SCAN: PTT zajete lub brak BASE");
    return;
  }
  swrScanOriginal_ = state_.headSnapshot();
  swrScanHasOriginal_ = true;
  prepareSwrScanPoints();
  if (swrScanCount_ == 0) {
    swrScanHasOriginal_ = false;
    state_.setWarning("SWR SCAN: brak punktow");
    return;
  }

  swrScanPoint_ = 0;
  swrScanMinRaw_ = 255;
  swrScanMinHz_ = 0;
  swrScanPowerRaw_ = 0;
  swrScanInvalidPoints_ = 0;

  // With SPLIT active the BASE can transmit from the other VFO while the
  // graph advances the receive VFO. Stock-style analysis must measure the
  // frequency shown by the marker, so disable SPLIT only for the sweep.
  state_.setSplitEnabled(false);
  state_.setFrequency(swrScanHz_[0]);
  // The original head changes the sweep filter to roughly 650-4800 Hz and the
  // protection threshold to 1.8. A plain CW PTT does not key a carrier. AM
  // gives the BASE a steady unmodulated carrier without asserting the ATU-tune
  // bit, so tunerEnabled remains exactly as selected by the operator.
  state_.setMode(g90::RadioMode::AM);
  state_.setFilter(650, 4800);
  state_.setSwrThresholdRaw(0);
  state_.setRfPower(5);
  // Give the BASE several complete RX head frames with the new frequency,
  // AM mode, filter and power before keying. Sending all changes together
  // with PTT made the first meter status race the mode/frequency transition.
  swrScanActive_ = true;
  swrScanWaitingRekey_ = true;
  swrScanPointStartedMs_ = nowMs;
  swrScanBodySequence_ = state_.snapshot(nowMs).bodyFramesOk;
  swrScanNextMs_ = nowMs + 250U;
  redrawAll_ = true;
}

void CydDisplay::stopSwrScanner(bool restoreRadio) {
  if (swrScanActive_ || swrScanWaitingRekey_) {
    sendCommand("{\"cmd\":\"ptt\",\"enabled\":false}");
  }
  swrScanActive_ = false;
  swrScanWaitingRekey_ = false;
  swrScanPowerRaw_ = 0;
  if (restoreRadio && swrScanHasOriginal_) {
    state_.restoreHeadState(swrScanOriginal_);
    settings_.setRadio(swrScanOriginal_);
  }
  swrScanHasOriginal_ = false;
  redrawAll_ = true;
}

void CydDisplay::advanceSwrScanPoint(uint32_t nowMs) {
  const uint8_t previousBand = swrScanBand_[swrScanPoint_];
  ++swrScanPoint_;
  if (swrScanPoint_ >= swrScanCount_) swrScanPoint_ = 0;
  const bool bandJump = swrScanBand_[swrScanPoint_] != previousBand;

  if (bandJump && swrScanMode_ == SwrScanMode::HfHam) {
    // Never jump several MHz while keyed. Return to RX, move to the next
    // licensed band, allow the BASE to settle, and then key again.
    sendCommand("{\"cmd\":\"ptt\",\"enabled\":false}");
    swrScanWaitingRekey_ = true;
  }
  state_.setFrequency(swrScanHz_[swrScanPoint_]);
  swrScanPointStartedMs_ = nowMs;
  swrScanBodySequence_ = state_.snapshot(nowMs).bodyFramesOk;
  swrScanPowerRaw_ = 0;
  swrScanNextMs_ = nowMs + (swrScanWaitingRekey_
      ? 300U : (swrScanFast_ ? 160U : 280U));
}

void CydDisplay::updateSwrScanner(uint32_t nowMs) {
  if (!swrScanActive_ && !swrScanWaitingRekey_) return;

  if (swrScanWaitingRekey_) {
    if (static_cast<int32_t>(nowMs - swrScanNextMs_) < 0) return;
    if (!sendCommand("{\"cmd\":\"ptt\",\"enabled\":true}")) {
      stopSwrScanner();
      state_.setWarning("SWR KF: nie mozna ponownie wlaczyc TX");
      return;
    }
    swrScanWaitingRekey_ = false;
    swrScanPointStartedMs_ = nowMs;
    swrScanBodySequence_ = state_.snapshot(nowMs).bodyFramesOk;
    swrScanNextMs_ = nowMs + 400U;
    lastKeepaliveMs_ = nowMs;
    return;
  }

  if (static_cast<uint32_t>(nowMs - lastKeepaliveMs_) >= 200U) {
    if (!sendCommand("{\"cmd\":\"ptt_keepalive\"}")) {
      stopSwrScanner();
      return;
    }
    lastKeepaliveMs_ = nowMs;
  }
  if (static_cast<int32_t>(nowMs - swrScanNextMs_) < 0) return;

  const RuntimeSnapshot snapshot = state_.snapshot(nowMs);
  if (!snapshot.baseConnected || !snapshot.ptt) {
    stopSwrScanner();
    state_.setWarning(snapshot.baseConnected
        ? "SWR SCAN: TX przerwany" : "SWR SCAN: utrata BASE");
    return;
  }
  if (snapshot.bodyFramesOk == swrScanBodySequence_) {
    swrScanNextMs_ = nowMs + 30U;
    return;
  }

  swrScanPowerRaw_ = snapshot.body.powerRaw;
  const uint32_t pointAge = static_cast<uint32_t>(nowMs - swrScanPointStartedMs_);
  // With the ATU bypassed a badly mismatched antenna makes the G90 fold its
  // output back hard; values around 0.4 W are still a real carrier and are
  // exactly what the analyzer must be allowed to measure. Abort only when the
  // BASE reports no RF at all for the whole startup window.
  if (snapshot.body.powerRaw == 0U) {
    if (pointAge < 1200U) {
      swrScanNextMs_ = nowMs + 80U;
      return;
    }
    stopSwrScanner();
    state_.setWarning("SWR SCAN: brak nosnej TX - pomiar przerwany");
    return;
  }

  const uint8_t baseRaw = snapshot.body.swrRaw;
  // Live V1.79 BASE measurements at 14.224 MHz returned raw 5..8 with a
  // stable 5.1 W carrier. The stock graph clamps that sub-unity detector
  // range to its physical display minimum of 1.0:1. It is valid whenever
  // forward power is present; only Po=0 means that no measurement was made.
  const uint8_t raw = baseRaw < 10U ? 10U : baseRaw;
  swrScanRaw_[swrScanPoint_] = raw;
  const uint32_t measuredHz = swrScanHz_[swrScanPoint_];
  Serial.printf("[SWR] point=%u/%u freq=%lu Po=%.1fW "
                "SWR=%.1f raw=%u ATU=%u\n",
                static_cast<unsigned>(swrScanPoint_ + 1U),
                static_cast<unsigned>(swrScanCount_),
                static_cast<unsigned long>(measuredHz),
                snapshot.body.powerRaw / 10.0f, raw / 10.0f,
                static_cast<unsigned>(baseRaw),
                snapshot.head.tunerEnabled ? 1U : 0U);
  if (raw < swrScanMinRaw_) {
    swrScanMinRaw_ = raw;
    swrScanMinHz_ = measuredHz;
  }

  advanceSwrScanPoint(nowMs);
  redrawAll_ = true;
}

void CydDisplay::calibrateTouch() {
  state_.forceRx("Kalibracja dotyku - RX");
  uint16_t calibration[8]{};
  tft_.fillScreen(TFT_BLACK);
  tft_.setTextSize(2);
  tft_.setTextColor(TFT_WHITE, TFT_BLACK);
  tft_.setCursor(35, 100);
  tft_.print("DOTKNIJ ZNACZNIKOW");
  delay(500);
  tft_.calibrateTouch(calibration, TFT_MAGENTA, TFT_BLACK, 15);
  settings_.setTouchCalibration(calibration);
  tft_.setTouchCalibrate(calibration);
  clearRfHistory_ = true;
  redrawAll_ = true;
}

bool CydDisplay::inPttButton(int16_t x, int16_t y) const {
  return page_ == Page::Radio && x >= 3 && x < 37 &&
         y >= 0 && y < kHeaderH;
}

bool CydDisplay::inTuneButton(int16_t x, int16_t y) const {
  return page_ == Page::Radio && x >= 192 && x < 256 &&
         y >= kSoftkeyY && y < kContentBottom;
}

uint16_t CydDisplay::waterfallColor(float value) {
  value = clampValue(value, 0.0f, 1.0f);
  uint8_t r = 0, g = 0, b = 0;
  if (gColorTheme == 1) {
    // Amber: black/brown noise floor, orange carriers, white-hot peaks.
    if (value < 0.25f) {
      const float x = value / 0.25f;
      r = static_cast<uint8_t>(12.0f + x * 58.0f);
      g = static_cast<uint8_t>(x * 18.0f);
    } else if (value < 0.65f) {
      const float x = (value - 0.25f) / 0.40f;
      r = static_cast<uint8_t>(70.0f + x * 170.0f);
      g = static_cast<uint8_t>(18.0f + x * 115.0f);
    } else if (value < 0.86f) {
      const float x = (value - 0.65f) / 0.21f;
      r = 255;
      g = static_cast<uint8_t>(133.0f + x * 112.0f);
      b = static_cast<uint8_t>(x * 35.0f);
    } else {
      const float x = (value - 0.86f) / 0.14f;
      r = 255;
      g = 245;
      b = static_cast<uint8_t>(35.0f + x * 220.0f);
    }
    return static_cast<uint16_t>(((r & 0xF8U) << 8U) |
                                 ((g & 0xFCU) << 3U) | (b >> 3U));
  }
  if (gColorTheme == 2) {
    // Green phosphor: subdued background and a yellow/white peak range.
    if (value < 0.30f) {
      g = static_cast<uint8_t>(8.0f + value / 0.30f * 62.0f);
      b = static_cast<uint8_t>(value / 0.30f * 18.0f);
    } else if (value < 0.72f) {
      const float x = (value - 0.30f) / 0.42f;
      r = static_cast<uint8_t>(x * 80.0f);
      g = static_cast<uint8_t>(70.0f + x * 170.0f);
      b = static_cast<uint8_t>(18.0f - x * 18.0f);
    } else if (value < 0.90f) {
      const float x = (value - 0.72f) / 0.18f;
      r = static_cast<uint8_t>(80.0f + x * 175.0f);
      g = 255;
      b = static_cast<uint8_t>(x * 35.0f);
    } else {
      const float x = (value - 0.90f) / 0.10f;
      r = 255;
      g = 255;
      b = static_cast<uint8_t>(35.0f + x * 220.0f);
    }
    return static_cast<uint16_t>(((r & 0xF8U) << 8U) |
                                 ((g & 0xFCU) << 3U) | (b >> 3U));
  }
  if (value < 0.18f) {
    b = static_cast<uint8_t>(18.0f + value / 0.18f * 54.0f);
  } else if (value < 0.42f) {
    const float x = (value - 0.18f) / 0.24f;
    g = static_cast<uint8_t>(x * 90.0f);
    b = static_cast<uint8_t>(72.0f + x * 183.0f);
  } else if (value < 0.65f) {
    const float x = (value - 0.42f) / 0.23f;
    g = static_cast<uint8_t>(90.0f + x * 165.0f);
    b = 255;
  } else if (value < 0.82f) {
    const float x = (value - 0.65f) / 0.17f;
    r = static_cast<uint8_t>(x * 255.0f);
    g = 255;
    b = static_cast<uint8_t>((1.0f - x) * 255.0f);
  } else {
    const float x = (value - 0.82f) / 0.18f;
    r = 255;
    g = static_cast<uint8_t>(255.0f - x * 220.0f);
    b = static_cast<uint8_t>(x * 80.0f);
  }
  return static_cast<uint16_t>(((r & 0xF8U) << 8U) |
                               ((g & 0xFCU) << 3U) | (b >> 3U));
}

}  // namespace g90app
