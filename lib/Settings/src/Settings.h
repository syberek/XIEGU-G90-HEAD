#pragma once

#include <AppConfig.h>
#include <Arduino.h>
#include <G90Protocol.h>
#include <Preferences.h>

namespace g90app {

struct DeviceSettings {
  g90::FirmwareProfile profile = g90::FirmwareProfile::V181;
  bool demoMode = false;
  g90::HeadState radio{};
  char apPassword[64] = "SP7THC-G90";
  bool staEnabled = true;
  char staSsid[33] = "YOUR_WIFI_SSID";
  char staPassword[64] = "YOUR_WIFI_PASSWORD";
  char otaPassword[64] = "change-g90-ota";
  uint8_t uartRxPin = appcfg::kUartRxPin;
  uint8_t uartTxPin = appcfg::kUartTxPin;
  uint8_t tftPolicy = appcfg::kDefaultTftPolicy;
  uint8_t brightness = appcfg::kDefaultBrightness;
  uint8_t colorTheme = 0;
  uint8_t waterfallLowDb = appcfg::kDefaultWaterfallLowDb;
  uint8_t waterfallHighDb = appcfg::kDefaultWaterfallHighDb;
  uint32_t tuneStepHz = 1000;
  bool touchCalValid = false;
  uint16_t touchCal[8]{};
};

class Settings {
 public:
  bool begin();
  const DeviceSettings& get() const { return settings_; }
  void setProfile(g90::FirmwareProfile profile);
  void setDemoMode(bool enabled);
  void setRadio(const g90::HeadState& radio);
  void loop(uint32_t nowMs);
  bool setNetwork(const char* apPassword, bool staEnabled, const char* staSsid,
                  const char* staPassword, const char* otaPassword);
  bool setUartPins(uint8_t rxPin, uint8_t txPin);
  void setTftPolicy(uint8_t policy);
  void setBrightness(uint8_t value);
  void setColorTheme(uint8_t value);
  bool setWaterfallLevels(uint8_t lowDb, uint8_t highDb);
  void setTuneStep(uint32_t value);
  void setTouchCalibration(const uint16_t calibration[8]);
  static bool validRxPin(uint8_t pin);
  static bool validTxPin(uint8_t pin);
  bool save();

 private:
  Preferences preferences_;
  DeviceSettings settings_{};
  bool radioDirty_ = false;
  uint32_t radioDirtySinceMs_ = 0;
  bool displayDirty_ = false;
  uint32_t displayDirtySinceMs_ = 0;
};

}  // namespace g90app
