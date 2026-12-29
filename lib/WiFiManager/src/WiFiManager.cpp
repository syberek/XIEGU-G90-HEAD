#include "WiFiManager.h"

#include <AppConfig.h>
#include <ArduinoOTA.h>
#include <ESPmDNS.h>
#include <WiFi.h>

namespace g90app {

WiFiManager::WiFiManager(Settings& settings, Diagnostics& diagnostics)
    : settings_(settings), diagnostics_(diagnostics) {}

bool WiFiManager::begin() {
  const DeviceSettings& config = settings_.get();
  if (!config.staEnabled || !config.staSsid[0]) {
    diagnostics_.note("ERROR", "STA-only mode requires an SSID");
    Serial.println("WIFI ERROR: STA-only mode requires an SSID");
    return false;
  }

  WiFi.persistent(false);
  WiFi.setSleep(false);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(config.staSsid, config.staPassword);
  diagnostics_.note("INFO", "STA-only connection started; AP disabled");
  Serial.printf("WIFI STA: connecting to %s (AP disabled)\n", config.staSsid);
  lastStatus_ = WiFi.status();

  // Give DHCP a short startup window. If it takes longer, loop() completes it.
  const uint32_t startedMs = millis();
  while (WiFi.status() != WL_CONNECTED &&
         static_cast<uint32_t>(millis() - startedMs) < 15000) {
    delay(100);
  }
  if (WiFi.status() == WL_CONNECTED) startNetworkServices();
  else Serial.println("WIFI STA: not connected yet; retry continues in background");
  return true;
}

void WiFiManager::startNetworkServices() {
  if (networkServicesStarted_ || WiFi.status() != WL_CONNECTED) return;
  networkServicesStarted_ = true;

  const DeviceSettings& config = settings_.get();
  Serial.printf("WIFI STA: connected, IP=%s RSSI=%d dBm\n",
                WiFi.localIP().toString().c_str(), WiFi.RSSI());
  diagnostics_.note("INFO", "STA connected; AP remains disabled");
  if (MDNS.begin(appcfg::kDefaultMdnsHost)) {
    MDNS.addService("http", "tcp", 80);
    diagnostics_.note("INFO", "mDNS g90.local active");
  } else {
    diagnostics_.note("WARN", "mDNS startup failed");
  }

  ArduinoOTA.setHostname(appcfg::kDefaultMdnsHost);
  ArduinoOTA.setPassword(config.otaPassword);
  ArduinoOTA.onStart([this]() { diagnostics_.note("WARN", "Protected OTA update started"); });
  ArduinoOTA.onEnd([this]() { diagnostics_.note("INFO", "OTA update completed"); });
  ArduinoOTA.onError([this](ota_error_t) { diagnostics_.note("ERROR", "OTA update failed"); });
  ArduinoOTA.begin();
}

void WiFiManager::loop() {
  const wl_status_t status = WiFi.status();
  if (status == WL_CONNECTED && !networkServicesStarted_) startNetworkServices();
  if (status != lastStatus_) {
    if (status == WL_CONNECTED) {
      Serial.printf("WIFI STA: link up, IP=%s\n", WiFi.localIP().toString().c_str());
    } else if (lastStatus_ == WL_CONNECTED) {
      Serial.println("WIFI STA: link lost, automatic reconnect active");
    }
    lastStatus_ = status;
  }
  if (networkServicesStarted_) ArduinoOTA.handle();
}

String WiFiManager::statusJson() const {
  String json = "{\"mode\":\"STA\",\"apIp\":\"\",\"staConnected\":";
  json += WiFi.status() == WL_CONNECTED ? "true" : "false";
  json += ",\"staIp\":\"";
  json += WiFi.localIP().toString();
  json += "\",\"rssi\":";
  json += WiFi.status() == WL_CONNECTED ? WiFi.RSSI() : 0;
  json += '}';
  return json;
}

}  // namespace g90app
