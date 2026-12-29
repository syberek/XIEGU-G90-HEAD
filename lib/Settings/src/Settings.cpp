#include "Settings.h"

#include <AppConfig.h>
#include <string.h>

namespace g90app {
namespace {

void copyText(char* out, size_t outSize, const String& value, const char* fallback) {
  const char* source = value.length() ? value.c_str() : fallback;
  strncpy(out, source ? source : "", outSize - 1);
  out[outSize - 1] = '\0';
}

bool sameRadio(const g90::HeadState& a, const g90::HeadState& b) {
  return a.freqAHz == b.freqAHz && a.freqBHz == b.freqBHz &&
      a.modeA == b.modeA && a.modeB == b.modeB &&
      a.filterHighHz == b.filterHighHz && a.filterLowHz == b.filterLowHz &&
      a.fftScale == b.fftScale && a.attMode == b.attMode && a.agc == b.agc &&
      a.volume == b.volume && a.micGain == b.micGain &&
      a.rfPower == b.rfPower && a.sqlLevel == b.sqlLevel &&
      a.rfGain == b.rfGain && a.nbLevel == b.nbLevel &&
      a.nbWidth == b.nbWidth && a.ritHz == b.ritHz &&
      a.swrThresholdRaw == b.swrThresholdRaw &&
      a.cwWpm == b.cwWpm && a.cwQskEnabled == b.cwQskEnabled &&
      a.cwQskTimeRaw == b.cwQskTimeRaw &&
      a.cwRatioRaw == b.cwRatioRaw &&
      a.cwKeyerMode == b.cwKeyerMode && a.cwModeB == b.cwModeB &&
      a.cwDisplayEnabled == b.cwDisplayEnabled &&
      a.beepEnabled == b.beepEnabled &&
      a.auxInVolume == b.auxInVolume &&
      a.auxOutVolume == b.auxOutVolume &&
      a.tunerEnabled == b.tunerEnabled &&
      a.noiseBlankerEnabled == b.noiseBlankerEnabled &&
      a.compressorEnabled == b.compressorEnabled &&
      a.splitEnabled == b.splitEnabled && a.panelLocked == b.panelLocked &&
      a.activeVfoB == b.activeVfoB;
}

String readText(Preferences& preferences, const char* key,
                const char* fallback) {
  return preferences.isKey(key) ? preferences.getString(key, fallback)
                                : String(fallback);
}

}  // namespace

bool Settings::begin() {
  if (!preferences_.begin("g90cyd", false)) return false;
  g90::FirmwareProfile parsed = g90::FirmwareProfile::V181;
  const String profile = readText(preferences_, "profile", "1.81");
  if (g90::parseProfile(profile.c_str(), parsed)) settings_.profile = parsed;
  settings_.demoMode = preferences_.getBool("demo", appcfg::kDefaultDemoMode);
  settings_.radio.freqAHz = preferences_.getUInt("freq_a", 14225000);
  settings_.radio.freqBHz = preferences_.getUInt("freq_b", 7175000);
  g90::RadioMode mode;
  if (g90::parseMode(readText(preferences_, "mode_a", "USB").c_str(), mode)) {
    settings_.radio.modeA = mode;
  }
  if (g90::parseMode(readText(preferences_, "mode_b", "LSB").c_str(), mode)) {
    settings_.radio.modeB = mode;
  }
  settings_.radio.filterHighHz = preferences_.getUShort("filt_hi", 2700);
  settings_.radio.filterLowHz = preferences_.getUShort("filt_lo", 200);
  settings_.radio.fftScale = preferences_.getUChar("fft_scale", 1);
  if (settings_.profile != g90::FirmwareProfile::V178) settings_.radio.fftScale = 1;
  else if (settings_.radio.fftScale < 1 || settings_.radio.fftScale > 10) settings_.radio.fftScale = 1;
  settings_.radio.attMode = preferences_.getUChar("att", 0);
  settings_.radio.agc = preferences_.getUChar("agc", 0);
  settings_.radio.volume = preferences_.getUChar("volume", 8);
  settings_.radio.micGain = preferences_.getUChar("mic_gain", 10);
  settings_.radio.rfPower = preferences_.getUChar("rf_power", 1);
  settings_.radio.sqlLevel = preferences_.getUChar("sql", 0);
  if (settings_.radio.sqlLevel > 10) settings_.radio.sqlLevel = 0;
  settings_.radio.rfGain = preferences_.getUChar("rf_gain", 15);
  if (settings_.radio.rfGain > 100) settings_.radio.rfGain = 100;
  settings_.radio.nbLevel = preferences_.getUChar("nb_lvl", 3);
  if (settings_.radio.nbLevel > 10) settings_.radio.nbLevel = 3;
  settings_.radio.nbWidth = preferences_.getUChar("nb_wid", 3);
  if (settings_.radio.nbWidth > 10) settings_.radio.nbWidth = 3;
  settings_.radio.ritHz = preferences_.getShort("rit_hz", 0);
  if (settings_.radio.ritHz < -500 || settings_.radio.ritHz > 500) {
    settings_.radio.ritHz = 0;
  }
  settings_.radio.swrThresholdRaw = preferences_.getUChar("swr_thr", 1);
  if (settings_.radio.swrThresholdRaw > 9) settings_.radio.swrThresholdRaw = 1;
  settings_.radio.cwWpm = preferences_.getUChar("cw_wpm", 10);
  if (settings_.radio.cwWpm < 5 || settings_.radio.cwWpm > 50) {
    settings_.radio.cwWpm = 10;
  }
  settings_.radio.cwQskEnabled = preferences_.getBool("cw_qsk", true);
  settings_.radio.cwQskTimeRaw = preferences_.getUChar("cw_qsk_t", 2);
  if (settings_.radio.cwQskTimeRaw > 20) settings_.radio.cwQskTimeRaw = 2;
  settings_.radio.cwRatioRaw = preferences_.getUChar("cw_ratio", 0);
  if (settings_.radio.cwRatioRaw > 15) settings_.radio.cwRatioRaw = 0;
  settings_.radio.cwKeyerMode = preferences_.getUChar("cw_keyer", 1);
  if (settings_.radio.cwKeyerMode > 2) settings_.radio.cwKeyerMode = 1;
  settings_.radio.cwModeB = preferences_.getBool("cw_mode_b", false);
  settings_.radio.cwDisplayEnabled = preferences_.getBool("cw_disp", false);
  settings_.radio.beepEnabled = preferences_.getBool("beep_en", true);
  settings_.radio.auxInVolume = preferences_.getUChar("aux_in", 8);
  if (settings_.radio.auxInVolume > 15) settings_.radio.auxInVolume = 8;
  settings_.radio.auxOutVolume = preferences_.getUChar("aux_out", 9);
  if (settings_.radio.auxOutVolume > 15) settings_.radio.auxOutVolume = 9;
  settings_.radio.tunerEnabled = preferences_.getBool("tuner_en", false);
  settings_.radio.noiseBlankerEnabled = preferences_.getBool("nb_en", false);
  settings_.radio.compressorEnabled = preferences_.getBool("cmp_en", false);
  settings_.radio.splitEnabled = preferences_.getBool("split_en", false);
  settings_.radio.panelLocked = preferences_.getBool("lock_en", false);
  settings_.radio.activeVfoB = preferences_.getBool("vfo_b", false);
  copyText(settings_.apPassword, sizeof(settings_.apPassword),
           readText(preferences_, "ap_pass", appcfg::kDefaultApPassword),
           appcfg::kDefaultApPassword);
  settings_.staEnabled = preferences_.getBool("sta_en", appcfg::kDefaultStaEnabled);
  copyText(settings_.staSsid, sizeof(settings_.staSsid),
           readText(preferences_, "sta_ssid", appcfg::kDefaultStaSsid),
           appcfg::kDefaultStaSsid);
  copyText(settings_.staPassword, sizeof(settings_.staPassword),
           readText(preferences_, "sta_pass", appcfg::kDefaultStaPassword),
           appcfg::kDefaultStaPassword);
  copyText(settings_.otaPassword, sizeof(settings_.otaPassword),
           readText(preferences_, "ota_pass", appcfg::kDefaultOtaPassword),
           appcfg::kDefaultOtaPassword);
  const uint8_t rxPin = preferences_.getUChar("uart_rx", appcfg::kUartRxPin);
  const uint8_t txPin = preferences_.getUChar("uart_tx", appcfg::kUartTxPin);
  if (validRxPin(rxPin) && validTxPin(txPin) && rxPin != txPin) {
    settings_.uartRxPin = rxPin;
    settings_.uartTxPin = txPin;
  }
  settings_.tftPolicy = preferences_.getUChar("tft_policy", appcfg::kDefaultTftPolicy);
  if (settings_.tftPolicy > 2) settings_.tftPolicy = appcfg::kDefaultTftPolicy;
  settings_.brightness = preferences_.getUChar("brightness", appcfg::kDefaultBrightness);
  settings_.colorTheme = preferences_.getUChar("ui_theme", 0);
  if (settings_.colorTheme > 2) settings_.colorTheme = 0;
  settings_.waterfallLowDb = preferences_.getUChar(
      "wf_low", appcfg::kDefaultWaterfallLowDb);
  settings_.waterfallHighDb = preferences_.getUChar(
      "wf_high", appcfg::kDefaultWaterfallHighDb);
  if (settings_.waterfallLowDb < 8 || settings_.waterfallHighDb > 72 ||
      settings_.waterfallHighDb < settings_.waterfallLowDb + 6) {
    settings_.waterfallLowDb = appcfg::kDefaultWaterfallLowDb;
    settings_.waterfallHighDb = appcfg::kDefaultWaterfallHighDb;
  }
  settings_.tuneStepHz = preferences_.getUInt("tune_step", 1000);
  switch (settings_.tuneStepHz) {
    case 10: case 100: case 500: case 1000: case 5000: case 10000: break;
    default: settings_.tuneStepHz = 1000;
  }
  if (preferences_.getBytesLength("touch_cal") == sizeof(settings_.touchCal)) {
    preferences_.getBytes("touch_cal", settings_.touchCal, sizeof(settings_.touchCal));
    settings_.touchCalValid = true;
  }
  return true;
}

void Settings::setProfile(g90::FirmwareProfile profile) {
  settings_.profile = profile;
  save();
}

void Settings::setDemoMode(bool enabled) {
  settings_.demoMode = enabled;
  save();
}

void Settings::setRadio(const g90::HeadState& radio) {
  if (sameRadio(settings_.radio, radio)) return;
  settings_.radio = radio;
  radioDirty_ = true;
  radioDirtySinceMs_ = millis();
}

void Settings::loop(uint32_t nowMs) {
  const bool radioDue = radioDirty_ &&
      static_cast<uint32_t>(nowMs - radioDirtySinceMs_) >= 2000;
  const bool displayDue = displayDirty_ &&
      static_cast<uint32_t>(nowMs - displayDirtySinceMs_) >= 1200;
  if (radioDue || displayDue) {
    save();
  }
}

bool Settings::setNetwork(const char* apPassword, bool staEnabled, const char* staSsid,
                          const char* staPassword, const char* otaPassword) {
  if (!apPassword || strlen(apPassword) < 8 || strlen(apPassword) >= sizeof(settings_.apPassword)) {
    return false;
  }
  if (!otaPassword || strlen(otaPassword) < 8 || strlen(otaPassword) >= sizeof(settings_.otaPassword)) {
    return false;
  }
  if (staEnabled && (!staSsid || strlen(staSsid) == 0 || strlen(staSsid) >= sizeof(settings_.staSsid))) {
    return false;
  }
  strncpy(settings_.apPassword, apPassword, sizeof(settings_.apPassword) - 1);
  settings_.apPassword[sizeof(settings_.apPassword) - 1] = '\0';
  settings_.staEnabled = staEnabled;
  strncpy(settings_.staSsid, staSsid ? staSsid : "", sizeof(settings_.staSsid) - 1);
  settings_.staSsid[sizeof(settings_.staSsid) - 1] = '\0';
  strncpy(settings_.staPassword, staPassword ? staPassword : "", sizeof(settings_.staPassword) - 1);
  settings_.staPassword[sizeof(settings_.staPassword) - 1] = '\0';
  strncpy(settings_.otaPassword, otaPassword, sizeof(settings_.otaPassword) - 1);
  settings_.otaPassword[sizeof(settings_.otaPassword) - 1] = '\0';
  return save();
}

bool Settings::validRxPin(uint8_t pin) {
  switch (pin) {
    // GPIO35 is microphone PTT; GPIO0/34 are the rotary encoder.
    case 4: case 17: return true;
    default: return false;
  }
}

bool Settings::validTxPin(uint8_t pin) {
  switch (pin) {
    case 4: case 17: return true;
    default: return false;
  }
}

bool Settings::setUartPins(uint8_t rxPin, uint8_t txPin) {
  if (!validRxPin(rxPin) || !validTxPin(txPin) || rxPin == txPin) return false;
  settings_.uartRxPin = rxPin;
  settings_.uartTxPin = txPin;
  return save();
}

void Settings::setTftPolicy(uint8_t policy) {
  settings_.tftPolicy = policy > 2 ? 0 : policy;
  save();
}

void Settings::setBrightness(uint8_t value) {
  settings_.brightness = value;
  save();
}

void Settings::setColorTheme(uint8_t value) {
  settings_.colorTheme = value > 2 ? 0 : value;
  save();
}

bool Settings::setWaterfallLevels(uint8_t lowDb, uint8_t highDb) {
  if (lowDb < 8 || highDb > 72 || highDb < lowDb + 6) return false;
  if (settings_.waterfallLowDb == lowDb &&
      settings_.waterfallHighDb == highDb) return true;
  settings_.waterfallLowDb = lowDb;
  settings_.waterfallHighDb = highDb;
  displayDirty_ = true;
  displayDirtySinceMs_ = millis();
  return true;
}

void Settings::setTuneStep(uint32_t value) {
  switch (value) {
    case 10: case 100: case 500: case 1000: case 5000: case 10000:
      settings_.tuneStepHz = value;
      save();
      break;
    default: break;
  }
}

void Settings::setTouchCalibration(const uint16_t calibration[8]) {
  if (!calibration) return;
  memcpy(settings_.touchCal, calibration, sizeof(settings_.touchCal));
  settings_.touchCalValid = true;
  save();
}

bool Settings::save() {
  bool ok = true;
  ok &= preferences_.putString("profile", g90::profileName(settings_.profile)) > 0;
  ok &= preferences_.putBool("demo", settings_.demoMode) > 0;
  ok &= preferences_.putUInt("freq_a", settings_.radio.freqAHz) > 0;
  ok &= preferences_.putUInt("freq_b", settings_.radio.freqBHz) > 0;
  ok &= preferences_.putString("mode_a", g90::modeName(settings_.radio.modeA)) > 0;
  ok &= preferences_.putString("mode_b", g90::modeName(settings_.radio.modeB)) > 0;
  ok &= preferences_.putUShort("filt_hi", settings_.radio.filterHighHz) > 0;
  ok &= preferences_.putUShort("filt_lo", settings_.radio.filterLowHz) > 0;
  ok &= preferences_.putUChar("fft_scale", settings_.radio.fftScale) > 0;
  ok &= preferences_.putUChar("att", settings_.radio.attMode) > 0;
  ok &= preferences_.putUChar("agc", settings_.radio.agc) > 0;
  ok &= preferences_.putUChar("volume", settings_.radio.volume) > 0;
  ok &= preferences_.putUChar("mic_gain", settings_.radio.micGain) > 0;
  ok &= preferences_.putUChar("rf_power", settings_.radio.rfPower) > 0;
  ok &= preferences_.putUChar("sql", settings_.radio.sqlLevel) > 0;
  ok &= preferences_.putUChar("rf_gain", settings_.radio.rfGain) > 0;
  ok &= preferences_.putUChar("nb_lvl", settings_.radio.nbLevel) > 0;
  ok &= preferences_.putUChar("nb_wid", settings_.radio.nbWidth) > 0;
  ok &= preferences_.putShort("rit_hz", settings_.radio.ritHz) > 0;
  ok &= preferences_.putUChar("swr_thr", settings_.radio.swrThresholdRaw) > 0;
  ok &= preferences_.putUChar("cw_wpm", settings_.radio.cwWpm) > 0;
  ok &= preferences_.putBool("cw_qsk", settings_.radio.cwQskEnabled) > 0;
  ok &= preferences_.putUChar("cw_qsk_t", settings_.radio.cwQskTimeRaw) > 0;
  ok &= preferences_.putUChar("cw_ratio", settings_.radio.cwRatioRaw) > 0;
  ok &= preferences_.putUChar("cw_keyer", settings_.radio.cwKeyerMode) > 0;
  ok &= preferences_.putBool("cw_mode_b", settings_.radio.cwModeB) > 0;
  ok &= preferences_.putBool("cw_disp", settings_.radio.cwDisplayEnabled) > 0;
  ok &= preferences_.putBool("beep_en", settings_.radio.beepEnabled) > 0;
  ok &= preferences_.putUChar("aux_in", settings_.radio.auxInVolume) > 0;
  ok &= preferences_.putUChar("aux_out", settings_.radio.auxOutVolume) > 0;
  ok &= preferences_.putBool("tuner_en", settings_.radio.tunerEnabled) > 0;
  ok &= preferences_.putBool("nb_en", settings_.radio.noiseBlankerEnabled) > 0;
  ok &= preferences_.putBool("cmp_en", settings_.radio.compressorEnabled) > 0;
  ok &= preferences_.putBool("split_en", settings_.radio.splitEnabled) > 0;
  ok &= preferences_.putBool("lock_en", settings_.radio.panelLocked) > 0;
  ok &= preferences_.putBool("vfo_b", settings_.radio.activeVfoB) > 0;
  ok &= preferences_.putString("ap_pass", settings_.apPassword) > 0;
  ok &= preferences_.putBool("sta_en", settings_.staEnabled) > 0;
  preferences_.putString("sta_ssid", settings_.staSsid);
  preferences_.putString("sta_pass", settings_.staPassword);
  ok &= preferences_.putString("ota_pass", settings_.otaPassword) > 0;
  ok &= preferences_.putUChar("uart_rx", settings_.uartRxPin) > 0;
  ok &= preferences_.putUChar("uart_tx", settings_.uartTxPin) > 0;
  ok &= preferences_.putUChar("tft_policy", settings_.tftPolicy) > 0;
  ok &= preferences_.putUChar("brightness", settings_.brightness) > 0;
  ok &= preferences_.putUChar("ui_theme", settings_.colorTheme) > 0;
  ok &= preferences_.putUChar("wf_low", settings_.waterfallLowDb) > 0;
  ok &= preferences_.putUChar("wf_high", settings_.waterfallHighDb) > 0;
  ok &= preferences_.putUInt("tune_step", settings_.tuneStepHz) > 0;
  if (settings_.touchCalValid) {
    ok &= preferences_.putBytes("touch_cal", settings_.touchCal,
                                sizeof(settings_.touchCal)) == sizeof(settings_.touchCal);
  }
  radioDirty_ = false;
  displayDirty_ = false;
  return ok;
}

}  // namespace g90app
