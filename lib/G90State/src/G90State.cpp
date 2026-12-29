#include "G90State.h"

#include <string.h>

namespace g90app {
namespace {

void copyWarning(char* destination, const char* text) {
  if (!text) text = "";
  strncpy(destination, text, 127);
  destination[127] = '\0';
}

}  // namespace

G90State::G90State() {
  state_.profile = g90::FirmwareProfile::V181;
  state_.demoMode = true;
  copyWarning(state_.warning, "DEMO: pomiary sa symulowane");
}

RuntimeSnapshot G90State::snapshot(uint32_t nowMs) const {
  RuntimeSnapshot result;
  portENTER_CRITICAL(&mux_);
  result = state_;
  portEXIT_CRITICAL(&mux_);
  result.baseConnected = result.demoMode ||
      (result.lastBodyMs != 0 && static_cast<uint32_t>(nowMs - result.lastBodyMs) <= 750);
  return result;
}

g90::HeadState G90State::headSnapshot() const {
  portENTER_CRITICAL(&mux_);
  const g90::HeadState result = state_.head;
  portEXIT_CRITICAL(&mux_);
  return result;
}

void G90State::restoreHeadState(const g90::HeadState& head) {
  portENTER_CRITICAL(&mux_);
  state_.head = head;
  state_.ptt = false;
  state_.tune = false;
  portEXIT_CRITICAL(&mux_);
}

void G90State::setProfile(g90::FirmwareProfile profile) {
  portENTER_CRITICAL(&mux_);
  state_.profile = profile;
  if (profile == g90::FirmwareProfile::V178) {
    if (state_.head.modeA == g90::RadioMode::LD ||
        state_.head.modeA == g90::RadioMode::UD) {
      state_.head.modeA = g90::RadioMode::USB;
    }
    if (state_.head.modeB == g90::RadioMode::LD ||
        state_.head.modeB == g90::RadioMode::UD) {
      state_.head.modeB = g90::RadioMode::LSB;
    }
  }
  state_.head.fftScale = 1;
  portEXIT_CRITICAL(&mux_);
}

void G90State::setDemoMode(bool enabled) {
  portENTER_CRITICAL(&mux_);
  state_.demoMode = enabled;
  state_.ptt = false;
  state_.tune = false;
  state_.lastBodyMs = 0;
  copyWarning(state_.warning, enabled ? "DEMO: pomiary sa symulowane" : "Tryb LIVE");
  portEXIT_CRITICAL(&mux_);
}

void G90State::setFrequency(uint32_t hz) {
  if (hz < 100000 || hz > 60000000) return;
  portENTER_CRITICAL(&mux_);
  if (state_.head.activeVfoB) state_.head.freqBHz = hz;
  else state_.head.freqAHz = hz;
  portEXIT_CRITICAL(&mux_);
}

void G90State::setFrequencyA(uint32_t hz) {
  if (hz < 100000 || hz > 60000000) return;
  portENTER_CRITICAL(&mux_);
  state_.head.freqAHz = hz;
  portEXIT_CRITICAL(&mux_);
}

void G90State::setFrequencyB(uint32_t hz) {
  if (hz < 100000 || hz > 60000000) return;
  portENTER_CRITICAL(&mux_);
  state_.head.freqBHz = hz;
  portEXIT_CRITICAL(&mux_);
}

bool G90State::setMode(g90::RadioMode mode) {
  portENTER_CRITICAL(&mux_);
  uint8_t ignored = 0;
  const bool valid = g90::modeWireValue(state_.profile, mode, ignored);
  if (valid) {
    if (state_.head.activeVfoB) state_.head.modeB = mode;
    else state_.head.modeA = mode;
  }
  portEXIT_CRITICAL(&mux_);
  return valid;
}

bool G90State::setModeA(g90::RadioMode mode) {
  portENTER_CRITICAL(&mux_);
  uint8_t ignored = 0;
  const bool valid = g90::modeWireValue(state_.profile, mode, ignored);
  if (valid) state_.head.modeA = mode;
  portEXIT_CRITICAL(&mux_);
  return valid;
}

bool G90State::setModeB(g90::RadioMode mode) {
  portENTER_CRITICAL(&mux_);
  uint8_t ignored = 0;
  const bool valid = g90::modeWireValue(state_.profile, mode, ignored);
  if (valid) state_.head.modeB = mode;
  portEXIT_CRITICAL(&mux_);
  return valid;
}

bool G90State::setFftScale(uint8_t value) {
  portENTER_CRITICAL(&mux_);
  const bool valid = state_.profile == g90::FirmwareProfile::V178
      ? value >= 1 && value <= 10 : value == 1;
  if (valid) state_.head.fftScale = value;
  portEXIT_CRITICAL(&mux_);
  return valid;
}

void G90State::setFilter(uint16_t lowHz, uint16_t highHz) {
  if (lowHz > highHz || highHz > 12750) return;
  portENTER_CRITICAL(&mux_);
  state_.head.filterLowHz = lowHz;
  state_.head.filterHighHz = highHz;
  portEXIT_CRITICAL(&mux_);
}

void G90State::setVolume(uint8_t value) {
  portENTER_CRITICAL(&mux_);
  state_.head.volume = value > 28 ? 28 : value;
  portEXIT_CRITICAL(&mux_);
}

void G90State::setRfPower(uint8_t value) {
  portENTER_CRITICAL(&mux_);
  state_.head.rfPower = value > 20 ? 20 : (value == 0 ? 1 : value);
  portEXIT_CRITICAL(&mux_);
}

void G90State::setSwrThresholdRaw(uint8_t value) {
  portENTER_CRITICAL(&mux_);
  state_.head.swrThresholdRaw = value > 9 ? 9 : value;
  portEXIT_CRITICAL(&mux_);
}

void G90State::setMicGain(uint8_t value) {
  portENTER_CRITICAL(&mux_);
  state_.head.micGain = value > 20 ? 20 : value;
  portEXIT_CRITICAL(&mux_);
}

void G90State::setRfGain(uint8_t value) {
  portENTER_CRITICAL(&mux_);
  state_.head.rfGain = value > 100 ? 100 : value;
  portEXIT_CRITICAL(&mux_);
}

void G90State::setAttMode(uint8_t value) {
  portENTER_CRITICAL(&mux_);
  state_.head.attMode = value > 2 ? 0 : value;
  portEXIT_CRITICAL(&mux_);
}

void G90State::setAgc(uint8_t value) {
  portENTER_CRITICAL(&mux_);
  state_.head.agc = value > 3 ? 0 : value;
  portEXIT_CRITICAL(&mux_);
}

void G90State::setSql(uint8_t value) {
  portENTER_CRITICAL(&mux_);
  state_.head.sqlLevel = value > 10 ? 10 : value;
  portEXIT_CRITICAL(&mux_);
}

void G90State::setNoiseBlankerLevel(uint8_t value) {
  portENTER_CRITICAL(&mux_);
  state_.head.nbLevel = value > 10 ? 10 : value;
  portEXIT_CRITICAL(&mux_);
}

void G90State::setNoiseBlankerWidth(uint8_t value) {
  portENTER_CRITICAL(&mux_);
  state_.head.nbWidth = value > 10 ? 10 : value;
  portEXIT_CRITICAL(&mux_);
}

void G90State::setRitHz(int16_t value) {
  portENTER_CRITICAL(&mux_);
  state_.head.ritHz = value < -500 ? -500 : (value > 500 ? 500 : value);
  portEXIT_CRITICAL(&mux_);
}

void G90State::setSwrThreshold(uint8_t value) {
  setSwrThresholdRaw(value > 9 ? 9 : value);
}

void G90State::setCwWpm(uint8_t value) {
  portENTER_CRITICAL(&mux_);
  state_.head.cwWpm = value < 5 ? 5 : (value > 50 ? 50 : value);
  portEXIT_CRITICAL(&mux_);
}

void G90State::setCwQskEnabled(bool enabled) {
  portENTER_CRITICAL(&mux_);
  state_.head.cwQskEnabled = enabled;
  portEXIT_CRITICAL(&mux_);
}

void G90State::setCwQskTimeRaw(uint8_t value) {
  portENTER_CRITICAL(&mux_);
  state_.head.cwQskTimeRaw = value > 20 ? 20 : value;
  portEXIT_CRITICAL(&mux_);
}

void G90State::setCwRatioRaw(uint8_t value) {
  portENTER_CRITICAL(&mux_);
  state_.head.cwRatioRaw = value > 15 ? 15 : value;
  portEXIT_CRITICAL(&mux_);
}

void G90State::setCwKeyerMode(uint8_t value) {
  portENTER_CRITICAL(&mux_);
  state_.head.cwKeyerMode = value > 2 ? 1 : value;
  portEXIT_CRITICAL(&mux_);
}

void G90State::setCwModeB(bool enabled) {
  portENTER_CRITICAL(&mux_);
  state_.head.cwModeB = enabled;
  portEXIT_CRITICAL(&mux_);
}

void G90State::setCwDisplayEnabled(bool enabled) {
  portENTER_CRITICAL(&mux_);
  state_.head.cwDisplayEnabled = enabled;
  portEXIT_CRITICAL(&mux_);
}

void G90State::setBeepEnabled(bool enabled) {
  portENTER_CRITICAL(&mux_);
  state_.head.beepEnabled = enabled;
  portEXIT_CRITICAL(&mux_);
}

void G90State::setAuxInVolume(uint8_t value) {
  portENTER_CRITICAL(&mux_);
  state_.head.auxInVolume = value > 15 ? 15 : value;
  portEXIT_CRITICAL(&mux_);
}

void G90State::setAuxOutVolume(uint8_t value) {
  portENTER_CRITICAL(&mux_);
  state_.head.auxOutVolume = value > 15 ? 15 : value;
  portEXIT_CRITICAL(&mux_);
}

void G90State::setTunerEnabled(bool enabled) {
  portENTER_CRITICAL(&mux_);
  state_.head.tunerEnabled = enabled;
  portEXIT_CRITICAL(&mux_);
}

void G90State::setNoiseBlankerEnabled(bool enabled) {
  portENTER_CRITICAL(&mux_);
  state_.head.noiseBlankerEnabled = enabled;
  portEXIT_CRITICAL(&mux_);
}

void G90State::setCompressorEnabled(bool enabled) {
  portENTER_CRITICAL(&mux_);
  state_.head.compressorEnabled = enabled;
  portEXIT_CRITICAL(&mux_);
}

void G90State::setSplitEnabled(bool enabled) {
  portENTER_CRITICAL(&mux_);
  state_.head.splitEnabled = enabled;
  portEXIT_CRITICAL(&mux_);
}

void G90State::setPanelLocked(bool enabled) {
  portENTER_CRITICAL(&mux_);
  state_.head.panelLocked = enabled;
  portEXIT_CRITICAL(&mux_);
}

void G90State::setActiveVfoB(bool enabled) {
  portENTER_CRITICAL(&mux_);
  state_.head.activeVfoB = enabled;
  portEXIT_CRITICAL(&mux_);
}

void G90State::updateBody(const g90::DecodedBodyFrame& body, uint32_t nowMs) {
  portENTER_CRITICAL(&mux_);
  state_.body = body.status;
  memcpy(state_.fft, body.fft, sizeof(state_.fft));
  state_.lastBodyMs = nowMs;
  ++state_.fftSequence;
  ++state_.bodyFramesOk;
  state_.baseConnected = true;
  portEXIT_CRITICAL(&mux_);
}

void G90State::countHeadFrame() {
  portENTER_CRITICAL(&mux_);
  ++state_.headFrames;
  portEXIT_CRITICAL(&mux_);
}

void G90State::countBadBody() {
  portENTER_CRITICAL(&mux_);
  ++state_.bodyFramesBad;
  portEXIT_CRITICAL(&mux_);
}

void G90State::countResyncDrop(uint32_t droppedBytes) {
  portENTER_CRITICAL(&mux_);
  state_.resyncDrops += droppedBytes;
  portEXIT_CRITICAL(&mux_);
}

void G90State::forceRx(const char* reason) {
  portENTER_CRITICAL(&mux_);
  state_.ptt = false;
  state_.tune = false;
  copyWarning(state_.warning, reason ? reason : "RX");
  portEXIT_CRITICAL(&mux_);
}

bool G90State::setPtt(bool enabled, uint32_t nowMs) {
  bool accepted = false;
  portENTER_CRITICAL(&mux_);
  if (!enabled) {
    state_.ptt = false;
    accepted = true;
  } else if (!state_.demoMode && state_.lastBodyMs != 0 &&
             static_cast<uint32_t>(nowMs - state_.lastBodyMs) <= 750) {
    state_.tune = false;
    state_.ptt = true;
    lastPttKeepAliveMs_ = nowMs;
    accepted = true;
  }
  portEXIT_CRITICAL(&mux_);
  return accepted;
}

bool G90State::setTune(bool enabled, uint32_t nowMs) {
  bool accepted = false;
  portENTER_CRITICAL(&mux_);
  if (!enabled) {
    state_.tune = false;
    accepted = true;
  } else if (!state_.demoMode && state_.lastBodyMs != 0 &&
             static_cast<uint32_t>(nowMs - state_.lastBodyMs) <= 750) {
    state_.ptt = false;
    state_.tune = true;
    lastPttKeepAliveMs_ = nowMs;
    accepted = true;
  }
  portEXIT_CRITICAL(&mux_);
  return accepted;
}

void G90State::pttKeepAlive(uint32_t nowMs) {
  portENTER_CRITICAL(&mux_);
  if (state_.ptt || state_.tune) lastPttKeepAliveMs_ = nowMs;
  portEXIT_CRITICAL(&mux_);
}

void G90State::enforceSafety(uint32_t nowMs, uint32_t pttDeadmanMs,
                             uint32_t linkTimeoutMs) {
  portENTER_CRITICAL(&mux_);
  const bool linkLost = !state_.demoMode &&
      (state_.lastBodyMs == 0 || static_cast<uint32_t>(nowMs - state_.lastBodyMs) > linkTimeoutMs);
  const bool pttExpired = (state_.ptt || state_.tune) &&
      static_cast<uint32_t>(nowMs - lastPttKeepAliveMs_) > pttDeadmanMs;
  if (linkLost || pttExpired || state_.demoMode) {
    state_.ptt = false;
    state_.tune = false;
    if (linkLost) copyWarning(state_.warning, "Utrata lacza BASE - powrot do RX");
    else if (pttExpired) copyWarning(state_.warning, "PTT watchdog: powrot do RX");
  }
  state_.baseConnected = !linkLost;
  portEXIT_CRITICAL(&mux_);
}

void G90State::setWarning(const char* warning) {
  portENTER_CRITICAL(&mux_);
  copyWarning(state_.warning, warning);
  portEXIT_CRITICAL(&mux_);
}

}  // namespace g90app
