#pragma once

#include <Arduino.h>
#include <Diagnostics.h>
#include <Settings.h>
#include <WiFi.h>

namespace g90app {

class WiFiManager {
 public:
  WiFiManager(Settings& settings, Diagnostics& diagnostics);
  bool begin();
  void loop();
 String statusJson() const;

 private:
  void startNetworkServices();

  Settings& settings_;
  Diagnostics& diagnostics_;
  bool networkServicesStarted_ = false;
  wl_status_t lastStatus_ = WL_NO_SHIELD;
};

}  // namespace g90app
