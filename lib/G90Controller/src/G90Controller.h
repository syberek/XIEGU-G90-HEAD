#pragma once

#include <Arduino.h>
#include <Diagnostics.h>
#include <G90State.h>
#include <G90Transport.h>
#include <Settings.h>

namespace g90app {

class G90Controller {
 public:
  G90Controller(G90State& state, Settings& settings, Diagnostics& diagnostics,
                G90Transport& transport);
  bool handleCommand(const char* json, size_t length, uint32_t clientId,
                     String& response);
  String statusJson(uint32_t nowMs) const;
  void clientDisconnected(uint32_t clientId);
  void loop(uint32_t nowMs);

  // Shared TX ownership path for local hardware controls. The microphone,
  // touchscreen and web UI all use the same PTT state and deadman timer.
  bool requestPtt(uint32_t sourceId, bool enabled, uint32_t nowMs);
  bool requestTune(uint32_t sourceId, bool enabled, uint32_t nowMs);
  bool keepTxAlive(uint32_t sourceId, uint32_t nowMs);

 private:
  bool error(String& response, const char* message) const;
  bool ok(String& response, const char* message = "ok") const;

  G90State& state_;
  Settings& settings_;
  Diagnostics& diagnostics_;
  G90Transport& transport_;
  mutable portMUX_TYPE ownerMux_ = portMUX_INITIALIZER_UNLOCKED;
  uint32_t pttOwner_ = 0;
  uint32_t tuneStartedMs_ = 0;
};

}  // namespace g90app
