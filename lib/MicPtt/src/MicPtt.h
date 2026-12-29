#pragma once

#include <Arduino.h>
#include <Diagnostics.h>
#include <G90Controller.h>

namespace g90app {

class MicPtt {
 public:
  MicPtt(G90Controller& controller, Diagnostics& diagnostics)
      : controller_(controller), diagnostics_(diagnostics) {}

  void begin();
  void loop(uint32_t nowMs);
  bool pressed() const { return stablePressed_; }
  bool rawPressed() const { return rawPressed_; }
  bool armed() const { return armed_; }
  bool controllingTx() const { return controllingTx_; }

 private:
  static constexpr uint32_t kSourceId = 0x4D494301UL;  // "MIC" + 1

  G90Controller& controller_;
  Diagnostics& diagnostics_;
  bool rawPressed_ = false;
  bool stablePressed_ = false;
  bool armed_ = false;
  bool controllingTx_ = false;
  bool rejectionLogged_ = false;
  uint32_t rawChangedMs_ = 0;
  uint32_t bootReadyMs_ = 0;
  uint32_t releaseStableSinceMs_ = 0;
  uint32_t nextRequestMs_ = 0;
  uint32_t lastKeepAliveMs_ = 0;
};

}  // namespace g90app
