#pragma once

#include <Arduino.h>
#include <G90Controller.h>
#include <G90State.h>
#include <Settings.h>

#include "CydHardware.h"

namespace g90app {

class CydDisplay {
 public:
  CydDisplay(G90State& state, G90Controller& controller, Settings& settings);
  bool begin();
  void loop(uint32_t nowMs, size_t webClients);
  String encoderDiagnosticsJson() const;

 private:
  enum class Page : uint8_t { Radio, Menu };
  enum class SwrScanMode : uint8_t { Local, HfHam };
  enum class QuickControl : uint8_t {
    None, Volume, RfPower, TuneStep, Filter, MicGain, Squelch, Brightness,
    WaterfallLow, WaterfallHigh, RfGain, NoiseBlankerLevel,
    NoiseBlankerWidth, Rit, SwrThreshold, CwSpeed, CwQskTime, CwRatio,
    AuxIn, AuxOut
  };
  enum class FilterHandle : uint8_t { None, Low, High };

  void handleTouch(uint32_t nowMs);
  void handleTap(int16_t x, int16_t y, uint32_t nowMs);
  void handleEncoder(uint32_t nowMs);
  void handleEncoderTurn(int8_t direction, uint32_t nowMs);
  static void IRAM_ATTR encoderIsrThunk();
  void IRAM_ATTR encoderIsr();
  bool sendCommand(const char* json);
  void draw(uint32_t nowMs, size_t webClients);
  void drawHeader(const RuntimeSnapshot& s, bool basic);
  void drawRadio(const RuntimeSnapshot& s, bool basic);
  void drawSwrScanner(const RuntimeSnapshot& s);
  void drawMenu(const RuntimeSnapshot& s);
  void adjustMenuItem(uint8_t item, int8_t direction, uint32_t nowMs);
  void drawButton(int16_t x, int16_t y, int16_t w, int16_t h,
                  const char* text, uint16_t color, bool active = false);
  void updateSpectrum(const RuntimeSnapshot& s);
  float normalizedSpectrumLevel(float value) const;
  void drawSpectrumTrace(int16_t y, int16_t height,
                         const RuntimeSnapshot& s);
  void openQuickControl(QuickControl control, const RuntimeSnapshot& s,
                        uint32_t nowMs);
  void drawQuickControl(const RuntimeSnapshot& s);
  void setQuickControlFromTouch(int16_t x, int16_t y, uint32_t nowMs,
                                bool beginTouch = false);
  bool inQuickControl(int16_t x, int16_t y) const;
  void captureWaterfallRow();
  void drawWaterfall(int16_t y, int16_t height);
  void clearWaterfall();
  void rebuildWaterfallPalette();
  void calibrateTouch();
  void startSwrScanner(uint32_t nowMs);
  void stopSwrScanner(bool restoreRadio = true);
  void updateSwrScanner(uint32_t nowMs);
  void prepareSwrScanPoints();
  void advanceSwrScanPoint(uint32_t nowMs);
  bool inPttButton(int16_t x, int16_t y) const;
  bool inTuneButton(int16_t x, int16_t y) const;
  static uint16_t waterfallColor(float value);

  G90State& state_;
  G90Controller& controller_;
  Settings& settings_;
  CydHardware tft_;
  lgfx::LGFX_Sprite frame_{&tft_};
  bool frameReady_ = false;
  Page page_ = Page::Radio;
  bool touching_ = false;
  bool touchArmed_ = false;
  bool pttTouch_ = false;
  bool quickTouch_ = false;
  QuickControl quickControl_ = QuickControl::None;
  FilterHandle filterHandle_ = FilterHandle::None;
  bool tuneLatched_ = false;
  bool swrOverlay_ = false;
  int16_t touchStartX_ = 0;
  int16_t touchStartY_ = 0;
  int16_t touchLastY_ = 0;
  int16_t menuDragPixels_ = 0;
  int16_t menuScroll_ = 0;
  int16_t menuSelected_ = 0;
  bool menuDragged_ = false;
  uint32_t lastDrawMs_ = 0;
  uint32_t lastKeepaliveMs_ = 0;
  static CydDisplay* encoderInstance_;
  mutable portMUX_TYPE encoderMux_ = portMUX_INITIALIZER_UNLOCKED;
  volatile uint8_t encoderPrevAb_ = 0;
  volatile int8_t encoderAccumulator_ = 0;
  volatile int16_t encoderPendingSteps_ = 0;
  volatile uint32_t encoderChanges_ = 0;
  volatile uint32_t encoderAEdges_ = 0;
  volatile uint32_t encoderBEdges_ = 0;
  volatile uint32_t encoderValidTransitions_ = 0;
  volatile uint32_t encoderInvalidTransitions_ = 0;
  volatile uint32_t encoderDetents_ = 0;
  uint32_t touchReleasedMs_ = 0;
  uint32_t quickOverlayUntilMs_ = 0;
  uint16_t quickTouchValue_ = 0;
  uint16_t filterLowTouch_ = 0;
  uint16_t filterHighTouch_ = 0;
  uint16_t filterUiMaxHz_ = 5000;
  uint32_t lastFftSequence_ = 0;
  uint8_t appliedBrightness_ = 0;
  uint8_t appliedTheme_ = 255;
  uint8_t stagedRxPin_ = 4;
  uint8_t stagedTxPin_ = 17;
  float meterEma_ = 0.0f;
  float powerEma_ = 0.0f;
  float swrEma_ = 1.0f;
  bool meterInitialized_ = false;
  float fftSmoothed_[g90::kFftBins]{};
  float fftNoise_[g90::kFftBins]{};
  float fftEnhanced_[g90::kFftBins]{};
  uint32_t fftReferenceHz_ = 0;
  bool fftDspReady_ = false;
  static constexpr uint8_t kWaterfallRows = 61;
  uint8_t waterfallHistory_[kWaterfallRows][g90::kFftBins]{};
  uint32_t waterfallCenterHz_[kWaterfallRows]{};
  uint16_t waterfallPalette_[256]{};
  uint8_t waterfallHead_ = 0;
  uint8_t waterfallRowsUsed_ = 0;
  bool swrScanActive_ = false;
  bool swrScanWaitingRekey_ = false;
  bool swrScanFast_ = true;
  bool swrScanHasOriginal_ = false;
  SwrScanMode swrScanMode_ = SwrScanMode::Local;
  uint8_t swrScanSpanIndex_ = 0;
  uint8_t swrScanRaw_[151]{};
  uint8_t swrScanBand_[151]{};
  uint32_t swrScanHz_[151]{};
  uint8_t swrScanCount_ = 0;
  uint8_t swrScanPoint_ = 0;
  uint8_t swrScanMinRaw_ = 255;
  uint8_t swrScanPowerRaw_ = 0;
  uint8_t swrScanInvalidPoints_ = 0;
  uint32_t swrScanMinHz_ = 0;
  uint32_t swrScanStartHz_ = 0;
  uint32_t swrScanStepHz_ = 1000;
  uint32_t swrScanNextMs_ = 0;
  uint32_t swrScanPointStartedMs_ = 0;
  uint32_t swrScanBodySequence_ = 0;
  g90::HeadState swrScanOriginal_{};
  bool redrawAll_ = true;
  bool clearRfHistory_ = true;
};

}  // namespace g90app
