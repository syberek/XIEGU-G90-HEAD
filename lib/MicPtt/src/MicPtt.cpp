#include "MicPtt.h"

#include <AppConfig.h>

namespace g90app {

namespace {

bool readPressed() {
  const bool level = digitalRead(appcfg::kMicPttPin) != LOW;
  return appcfg::kMicPttActiveLow ? !level : level;
}

}  // namespace

void MicPtt::begin() {
  // GPIO35 has no internal pull-up. The external 22k/33k divider provides a
  // valid 3.0 V idle level from the microphone's 5 V PTT line.
  pinMode(appcfg::kMicPttPin, INPUT);
  const uint32_t nowMs = millis();
  rawPressed_ = readPressed();
  stablePressed_ = rawPressed_;
  armed_ = false;
  controllingTx_ = false;
  rejectionLogged_ = false;
  rawChangedMs_ = nowMs;
  bootReadyMs_ = nowMs + appcfg::kMicPttBootSettleMs;
  releaseStableSinceMs_ = stablePressed_ ? 0U : nowMs;
  nextRequestMs_ = bootReadyMs_;
  diagnostics_.note("INFO", "MIC PTT GPIO35 started; qualifying idle level");
  if (stablePressed_) {
    diagnostics_.note("WARN", "MIC PTT LOW at boot; release required before TX");
  }
}

void MicPtt::loop(uint32_t nowMs) {
  const bool pressed = readPressed();
  if (pressed != rawPressed_) {
    rawPressed_ = pressed;
    rawChangedMs_ = nowMs;
  }

  if (rawPressed_ != stablePressed_ &&
      static_cast<uint32_t>(nowMs - rawChangedMs_) >=
          appcfg::kMicPttDebounceMs) {
    stablePressed_ = rawPressed_;
    if (stablePressed_) {
      releaseStableSinceMs_ = 0;
      nextRequestMs_ = nowMs;
      rejectionLogged_ = false;
      if (!armed_) diagnostics_.note("WARN", "MIC PTT press ignored; input not armed");
    } else {
      if (controllingTx_) {
        controller_.requestPtt(kSourceId, false, nowMs);
        diagnostics_.note("INFO", "MIC PTT OFF");
      }
      controllingTx_ = false;
      armed_ = false;
      rejectionLogged_ = false;
      releaseStableSinceMs_ = nowMs;
    }
  }

  // Never arm from the instantaneous power-up sample. GPIO35 and the external
  // divider first have to show a continuously released state. This avoids
  // random boot lows while still allowing a normal press shortly after boot.
  if (!rawPressed_ && !stablePressed_ && !armed_ &&
      static_cast<int32_t>(nowMs - bootReadyMs_) >= 0 &&
      static_cast<uint32_t>(nowMs - releaseStableSinceMs_) >=
          appcfg::kMicPttReleaseArmMs) {
    armed_ = true;
    diagnostics_.note("INFO", "MIC PTT armed after stable release");
  }

  // A press made just before the first valid BASE frame used to be rejected
  // permanently. Retry only while the same physically held, already-armed
  // press remains active; release still terminates TX immediately.
  if (stablePressed_ && armed_ && !controllingTx_ &&
      static_cast<int32_t>(nowMs - nextRequestMs_) >= 0) {
    if (controller_.requestPtt(kSourceId, true, nowMs)) {
      controllingTx_ = true;
      lastKeepAliveMs_ = nowMs;
      rejectionLogged_ = false;
      diagnostics_.note("WARN", "MIC PTT ON");
    } else if (!rejectionLogged_) {
      diagnostics_.note("INFO", "MIC PTT waiting for BASE/PTT owner");
      rejectionLogged_ = true;
    }
    nextRequestMs_ = nowMs + appcfg::kMicPttRequestRetryMs;
  }

  if (stablePressed_ && controllingTx_ &&
      static_cast<uint32_t>(nowMs - lastKeepAliveMs_) >=
          appcfg::kMicPttKeepAliveMs) {
    if (!controller_.keepTxAlive(kSourceId, nowMs)) {
      controllingTx_ = false;
      armed_ = false;
      diagnostics_.note("WARN", "MIC PTT lost TX control; release required");
    }
    lastKeepAliveMs_ = nowMs;
  }
}

}  // namespace g90app
