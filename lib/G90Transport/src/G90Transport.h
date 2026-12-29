#pragma once

#include <Arduino.h>
#include <Diagnostics.h>
#include <G90Spectrum.h>
#include <G90State.h>

namespace g90app {

class G90Transport {
 public:
  G90Transport(G90State& state, Diagnostics& diagnostics, G90Spectrum& spectrum);
  bool begin(int rxPin, int txPin, uint32_t baud);
  bool requestPins(int rxPin, int txPin);
  int rxPin() const { return rxPin_; }
  int txPin() const { return txPin_; }

 private:
  static void taskEntry(void* context);
  void taskLoop();
  void applyPendingPins();
  void processLiveRx();
  void sendHeadFrame(const RuntimeSnapshot& snapshot);
  void produceDemoFrame(uint32_t nowMs);

  G90State& state_;
  Diagnostics& diagnostics_;
  G90Spectrum& spectrum_;
  HardwareSerial serial_{2};
  TaskHandle_t task_ = nullptr;
  g90::BodyFrameSynchronizer synchronizer_{};
  uint32_t lastHeadMs_ = 0;
  uint32_t lastDemoMs_ = 0;
  uint32_t demoPhase_ = 0;
  portMUX_TYPE pinMux_ = portMUX_INITIALIZER_UNLOCKED;
  int rxPin_ = -1;
  int txPin_ = -1;
  int pendingRxPin_ = -1;
  int pendingTxPin_ = -1;
  uint32_t baud_ = 115200;
  bool pinsPending_ = false;
};

}  // namespace g90app
