#include "G90Controller.h"

#include <AppConfig.h>
#include <ArduinoJson.h>

namespace g90app {

G90Controller::G90Controller(G90State& state, Settings& settings,
                             Diagnostics& diagnostics, G90Transport& transport)
    : state_(state), settings_(settings), diagnostics_(diagnostics),
      transport_(transport) {}

bool G90Controller::error(String& response, const char* message) const {
  JsonDocument doc;
  doc["ok"] = false;
  doc["error"] = message;
  serializeJson(doc, response);
  return false;
}

bool G90Controller::ok(String& response, const char* message) const {
  JsonDocument doc;
  doc["ok"] = true;
  doc["message"] = message;
  serializeJson(doc, response);
  return true;
}

bool G90Controller::requestPtt(uint32_t sourceId, bool enabled,
                               uint32_t nowMs) {
  if (sourceId == 0) return false;
  bool accepted = false;
  portENTER_CRITICAL(&ownerMux_);
  if (enabled) {
    if (pttOwner_ == 0 || pttOwner_ == sourceId) {
      accepted = state_.setPtt(true, nowMs);
      if (accepted) pttOwner_ = sourceId;
    }
  } else if (pttOwner_ == 0 || pttOwner_ == sourceId) {
    accepted = state_.setPtt(false, nowMs);
    pttOwner_ = 0;
  }
  portEXIT_CRITICAL(&ownerMux_);
  return accepted;
}

bool G90Controller::requestTune(uint32_t sourceId, bool enabled,
                                uint32_t nowMs) {
  if (sourceId == 0) return false;
  bool accepted = false;
  portENTER_CRITICAL(&ownerMux_);
  if (enabled) {
    if (pttOwner_ == 0 || pttOwner_ == sourceId) {
      accepted = state_.setTune(true, nowMs);
      if (accepted) {
        pttOwner_ = sourceId;
        tuneStartedMs_ = nowMs;
      }
    }
  } else if (pttOwner_ == 0 || pttOwner_ == sourceId) {
    accepted = state_.setTune(false, nowMs);
    pttOwner_ = 0;
    tuneStartedMs_ = 0;
  }
  portEXIT_CRITICAL(&ownerMux_);
  return accepted;
}

bool G90Controller::keepTxAlive(uint32_t sourceId, uint32_t nowMs) {
  bool accepted = false;
  portENTER_CRITICAL(&ownerMux_);
  if (sourceId != 0 && pttOwner_ == sourceId) {
    const RuntimeSnapshot snapshot = state_.snapshot(nowMs);
    if (snapshot.ptt || snapshot.tune) {
      state_.pttKeepAlive(nowMs);
      accepted = true;
    }
  }
  portEXIT_CRITICAL(&ownerMux_);
  return accepted;
}

void G90Controller::loop(uint32_t nowMs) {
  const RuntimeSnapshot snapshot = state_.snapshot(nowMs);
  if (snapshot.tune && tuneStartedMs_ != 0 &&
      static_cast<uint32_t>(nowMs - tuneStartedMs_) >= appcfg::kAtuKeyHoldMs) {
    portENTER_CRITICAL(&ownerMux_);
    state_.setTune(false, nowMs);
    pttOwner_ = 0;
    tuneStartedMs_ = 0;
    portEXIT_CRITICAL(&ownerMux_);
    diagnostics_.note("INFO", "ATU TUNE key auto-released after 1.15 s");
    return;
  }
  if (snapshot.ptt || snapshot.tune) return;
  portENTER_CRITICAL(&ownerMux_);
  pttOwner_ = 0;
  tuneStartedMs_ = 0;
  portEXIT_CRITICAL(&ownerMux_);
}

bool G90Controller::handleCommand(const char* json, size_t length,
                                  uint32_t clientId, String& response) {
  if (!json || length == 0 || length > 1024) return error(response, "Nieprawidlowa wiadomosc");
  JsonDocument doc;
  const DeserializationError parseError = deserializeJson(doc, json, length);
  if (parseError) return error(response, "Blad JSON");
  const char* command = doc["cmd"] | "";
  const uint32_t now = millis();
  bool persistRadio = true;

  if (!strcmp(command, "frequency")) {
    const uint32_t hz = doc["hz"] | 0U;
    if (hz < 100000 || hz > 60000000) return error(response, "Czestotliwosc poza zakresem 0.1-60 MHz");
    state_.setFrequency(hz);
  } else if (!strcmp(command, "frequency_a")) {
    const uint32_t hz = doc["hz"] | 0U;
    if (hz < 100000 || hz > 60000000) return error(response, "Czestotliwosc VFO A poza zakresem");
    state_.setFrequencyA(hz);
  } else if (!strcmp(command, "frequency_b")) {
    const uint32_t hz = doc["hz"] | 0U;
    if (hz < 100000 || hz > 60000000) return error(response, "Czestotliwosc VFO B poza zakresem");
    state_.setFrequencyB(hz);
  } else if (!strcmp(command, "tune")) {
    const int32_t delta = doc["delta"] | 0;
    const RuntimeSnapshot snapshot = state_.snapshot(now);
    const uint32_t activeHz = snapshot.head.activeVfoB
        ? snapshot.head.freqBHz : snapshot.head.freqAHz;
    const int64_t next = static_cast<int64_t>(activeHz) + delta;
    if (next < 100000 || next > 60000000) return error(response, "Granica strojenia");
    state_.setFrequency(static_cast<uint32_t>(next));
  } else if (!strcmp(command, "mode")) {
    g90::RadioMode mode;
    if (!g90::parseMode(doc["value"] | "", mode) || !state_.setMode(mode)) {
      return error(response, "Emisja niedostepna w wybranym profilu");
    }
  } else if (!strcmp(command, "mode_a")) {
    g90::RadioMode mode;
    if (!g90::parseMode(doc["value"] | "", mode) || !state_.setModeA(mode)) {
      return error(response, "Emisja VFO A niedostepna w wybranym profilu");
    }
  } else if (!strcmp(command, "mode_b")) {
    g90::RadioMode mode;
    if (!g90::parseMode(doc["value"] | "", mode) || !state_.setModeB(mode)) {
      return error(response, "Emisja VFO B niedostepna w wybranym profilu");
    }
  } else if (!strcmp(command, "fft_scale")) {
    if (!state_.setFftScale(doc["value"] | 1)) {
      return error(response, "Skala FFT 1-10 jest dostepna tylko dla profilu 1.78");
    }
  } else if (!strcmp(command, "filter")) {
    const uint16_t low = doc["low"] | 0;
    const uint16_t high = doc["high"] | 0;
    if (low > high || high > 12750) return error(response, "Nieprawidlowy filtr");
    state_.setFilter(low, high);
  } else if (!strcmp(command, "volume")) {
    state_.setVolume(doc["value"] | 0);
  } else if (!strcmp(command, "rf_power")) {
    state_.setRfPower(doc["value"] | 1);
  } else if (!strcmp(command, "mic_gain")) {
    state_.setMicGain(doc["value"] | 0);
  } else if (!strcmp(command, "rf_gain")) {
    state_.setRfGain(doc["value"] | 0);
  } else if (!strcmp(command, "att")) {
    state_.setAttMode(doc["value"] | 0);
  } else if (!strcmp(command, "agc")) {
    state_.setAgc(doc["value"] | 0);
  } else if (!strcmp(command, "sql")) {
    state_.setSql(doc["value"] | 0);
  } else if (!strcmp(command, "tuner")) {
    state_.setTunerEnabled(doc["enabled"] | false);
  } else if (!strcmp(command, "noise_blanker")) {
    state_.setNoiseBlankerEnabled(doc["enabled"] | false);
  } else if (!strcmp(command, "nb_level")) {
    state_.setNoiseBlankerLevel(doc["value"] | 0);
  } else if (!strcmp(command, "nb_width")) {
    state_.setNoiseBlankerWidth(doc["value"] | 0);
  } else if (!strcmp(command, "rit")) {
    const int value = doc["value"] | 0;
    if (value < -500 || value > 500) {
      return error(response, "RIT musi byc w zakresie -500..500 Hz");
    }
    state_.setRitHz(static_cast<int16_t>(value));
  } else if (!strcmp(command, "swr_threshold")) {
    const uint8_t raw = doc["value"] | 1;
    if (raw > 9) return error(response, "Prog SWR musi miec wartosc 0-9");
    state_.setSwrThreshold(raw);
  } else if (!strcmp(command, "cw_speed")) {
    state_.setCwWpm(doc["value"] | 10);
  } else if (!strcmp(command, "cw_qsk")) {
    state_.setCwQskEnabled(doc["enabled"] | false);
  } else if (!strcmp(command, "cw_qsk_time")) {
    state_.setCwQskTimeRaw(doc["value"] | 0);
  } else if (!strcmp(command, "cw_ratio")) {
    state_.setCwRatioRaw(doc["value"] | 0);
  } else if (!strcmp(command, "cw_keyer_mode")) {
    const uint8_t value = doc["value"] | 1;
    if (value > 2) return error(response, "Tryb klucza CW: MAN, AUTO-L albo AUTO-R");
    state_.setCwKeyerMode(value);
  } else if (!strcmp(command, "cw_mode_b")) {
    state_.setCwModeB(doc["enabled"] | false);
  } else if (!strcmp(command, "cw_display")) {
    state_.setCwDisplayEnabled(doc["enabled"] | false);
  } else if (!strcmp(command, "beep")) {
    state_.setBeepEnabled(doc["enabled"] | false);
  } else if (!strcmp(command, "aux_in")) {
    state_.setAuxInVolume(doc["value"] | 0);
  } else if (!strcmp(command, "aux_out")) {
    state_.setAuxOutVolume(doc["value"] | 0);
  } else if (!strcmp(command, "compressor")) {
    state_.setCompressorEnabled(doc["enabled"] | false);
  } else if (!strcmp(command, "split")) {
    state_.setSplitEnabled(doc["enabled"] | false);
  } else if (!strcmp(command, "panel_lock")) {
    state_.setPanelLocked(doc["enabled"] | false);
  } else if (!strcmp(command, "active_vfo")) {
    const char* value = doc["value"] | "A";
    if (strcmp(value, "A") && strcmp(value, "B")) {
      return error(response, "VFO musi byc A albo B");
    }
    state_.setActiveVfoB(!strcmp(value, "B"));
  } else if (!strcmp(command, "profile")) {
    g90::FirmwareProfile profile;
    if (!g90::parseProfile(doc["value"] | "", profile)) return error(response, "Nieznany profil");
    state_.forceRx("Zmiana profilu - RX");
    state_.setProfile(profile);
    settings_.setProfile(profile);
  } else if (!strcmp(command, "demo")) {
    const bool enabled = doc["enabled"] | true;
    state_.setDemoMode(enabled);
    settings_.setDemoMode(enabled);
  } else if (!strcmp(command, "ptt")) {
    persistRadio = false;
    const bool enabled = doc["enabled"] | false;
    if (!requestPtt(clientId, enabled, now)) return error(response,
        enabled ? "PTT zajete lub brak polaczenia LIVE z BASE"
                : "PTT nalezy do innego sterowania");
    if (enabled) {
      diagnostics_.note("WARN", "PTT ON");
    } else {
      diagnostics_.note("INFO", "PTT OFF");
    }
  } else if (!strcmp(command, "atu")) {
    persistRadio = false;
    const bool enabled = doc["enabled"] | false;
    if (!requestTune(clientId, enabled, now)) return error(response,
        enabled ? "TUNE/PTT zajete lub brak polaczenia LIVE z BASE"
                : "TUNE nalezy do innego sterowania");
    if (enabled) {
      diagnostics_.note("WARN", "ATU TUNE ON");
    } else {
      diagnostics_.note("INFO", "ATU TUNE OFF");
    }
  } else if (!strcmp(command, "ptt_keepalive")) {
    persistRadio = false;
    if (!keepTxAlive(clientId, now)) return error(response, "Brak prawa PTT");
  } else if (!strcmp(command, "uart_pins")) {
    const uint8_t rx = doc["rx"] | 255;
    const uint8_t tx = doc["tx"] | 255;
    if (!settings_.setUartPins(rx, tx)) {
      return error(response, "Niedozwolone lub jednakowe piny UART");
    }
    state_.forceRx("Zmiana pinow UART - RX");
    if (!transport_.requestPins(rx, tx)) return error(response, "Nie udalo sie przelaczyc UART");
    diagnostics_.note("INFO", "UART pin change requested");
    return ok(response, "Piny RX/TX zapisane i przelaczone");
  } else if (!strcmp(command, "tft_settings")) {
    const uint8_t policy = doc["policy"] | settings_.get().tftPolicy;
    const uint8_t brightness = doc["brightness"] | settings_.get().brightness;
    if (policy > 2) return error(response, "Nieznany tryb TFT");
    settings_.setTftPolicy(policy);
    settings_.setBrightness(brightness);
    return ok(response, "Ustawienia TFT zapisane");
  } else if (!strcmp(command, "tft_theme")) {
    const uint8_t theme = doc["value"] | 0;
    if (theme > 2) return error(response, "Motyw TFT musi miec wartosc 0-2");
    settings_.setColorTheme(theme);
    return ok(response, "Motyw TFT zapisany");
  } else if (!strcmp(command, "waterfall_levels")) {
    const uint8_t lowDb = doc["low"] | settings_.get().waterfallLowDb;
    const uint8_t highDb = doc["high"] | settings_.get().waterfallHighDb;
    if (!settings_.setWaterfallLevels(lowDb, highDb)) {
      return error(response, "Wodospad: dol 8-66 dB, gora 14-72 dB, odstep min. 6 dB");
    }
    return ok(response, "Poziomy wodospadu ustawione");
  } else if (!strcmp(command, "tune_step")) {
    const uint32_t step = doc["value"] | 0U;
    if (step != 10 && step != 100 && step != 500 && step != 1000 &&
        step != 5000 && step != 10000) {
      return error(response, "Niedozwolony krok strojenia");
    }
    settings_.setTuneStep(step);
  } else if (!strcmp(command, "network")) {
    const char* staPassword = doc["staPassword"] | "";
    const char* otaPassword = doc["otaPassword"] | "";
    const bool saved = settings_.setNetwork(
        appcfg::kDefaultApPassword, true,
        doc["staSsid"] | "",
        staPassword[0] ? staPassword : settings_.get().staPassword,
        otaPassword[0] ? otaPassword : settings_.get().otaPassword);
    if (!saved) return error(response, "Hasla musza miec min. 8 znakow; sprawdz SSID");
    diagnostics_.note("INFO", "Network settings saved; reboot required");
    return ok(response, "Ustawienia zapisane - uruchom ESP32 ponownie");
  } else {
    return error(response, "Nieznane polecenie");
  }
  if (persistRadio) settings_.setRadio(state_.headSnapshot());
  return ok(response);
}

String G90Controller::statusJson(uint32_t nowMs) const {
  const RuntimeSnapshot s = state_.snapshot(nowMs);
  JsonDocument doc;
  doc["type"] = "status";
  doc["version"] = appcfg::kVersion;
  doc["profile"] = g90::profileName(s.profile);
  doc["demo"] = s.demoMode;
  doc["base"] = s.baseConnected;
  doc["freq"] = s.head.activeVfoB ? s.head.freqBHz : s.head.freqAHz;
  doc["freqA"] = s.head.freqAHz;
  doc["freqB"] = s.head.freqBHz;
  doc["mode"] = g90::modeName(s.head.activeVfoB ? s.head.modeB : s.head.modeA);
  doc["modeA"] = g90::modeName(s.head.modeA);
  doc["modeB"] = g90::modeName(s.head.modeB);
  doc["fftScale"] = s.head.fftScale;
  doc["filterLow"] = s.head.filterLowHz;
  doc["filterHigh"] = s.head.filterHighHz;
  doc["volume"] = s.head.volume;
  doc["rfPower"] = s.head.rfPower;
  doc["micGain"] = s.head.micGain;
  doc["rfGain"] = s.head.rfGain;
  doc["att"] = s.head.attMode;
  doc["agc"] = s.head.agc;
  doc["tunerEnabled"] = s.head.tunerEnabled;
  doc["noiseBlankerEnabled"] = s.head.noiseBlankerEnabled;
  doc["nbLevel"] = s.head.nbLevel;
  doc["nbWidth"] = s.head.nbWidth;
  doc["ritHz"] = s.head.ritHz;
  doc["swrThresholdRaw"] = s.head.swrThresholdRaw;
  doc["swrThreshold"] = 1.8f + s.head.swrThresholdRaw * 0.2f;
  doc["cwWpm"] = s.head.cwWpm;
  doc["cwQskEnabled"] = s.head.cwQskEnabled;
  doc["cwQskTimeRaw"] = s.head.cwQskTimeRaw;
  doc["cwRatioRaw"] = s.head.cwRatioRaw;
  doc["cwKeyerMode"] = s.head.cwKeyerMode;
  doc["cwModeB"] = s.head.cwModeB;
  doc["cwDisplayEnabled"] = s.head.cwDisplayEnabled;
  doc["cwText"] = s.body.cwText;
  doc["beepEnabled"] = s.head.beepEnabled;
  doc["auxInVolume"] = s.head.auxInVolume;
  doc["auxOutVolume"] = s.head.auxOutVolume;
  doc["compressorEnabled"] = s.head.compressorEnabled;
  doc["splitEnabled"] = s.head.splitEnabled;
  doc["panelLocked"] = s.head.panelLocked;
  doc["activeVfo"] = s.head.activeVfoB ? "B" : "A";
  doc["sMeter"] = s.body.sMeter;
  doc["sRaw"] = static_cast<uint8_t>(s.body.sMeter);
  doc["po"] = s.body.powerRaw;
  doc["powerW"] = s.body.powerW();
  doc["swr"] = s.body.swrRaw;
  doc["alc"] = s.body.alcRaw;
  doc["voltage"] = s.body.voltageV();
  doc["fwMajor"] = s.body.fwMajor;
  doc["fwMinor"] = s.body.fwMinor;
  doc["ptt"] = s.ptt;
  doc["tune"] = s.tune;
  doc["sql"] = s.head.sqlLevel;
  doc["uartRx"] = settings_.get().uartRxPin;
  doc["uartTx"] = settings_.get().uartTxPin;
  doc["tftPolicy"] = settings_.get().tftPolicy;
  doc["brightness"] = settings_.get().brightness;
  doc["colorTheme"] = settings_.get().colorTheme;
  doc["waterfallLow"] = settings_.get().waterfallLowDb;
  doc["waterfallHigh"] = settings_.get().waterfallHighDb;
  doc["tuneStep"] = settings_.get().tuneStepHz;
  doc["staSsid"] = settings_.get().staSsid;
  doc["headFrames"] = s.headFrames;
  doc["bodyOk"] = s.bodyFramesOk;
  doc["bodyBad"] = s.bodyFramesBad;
  doc["resyncDrops"] = s.resyncDrops;
  doc["warning"] = s.warning;
  String json;
  json.reserve(800);
  serializeJson(doc, json);
  return json;
}

void G90Controller::clientDisconnected(uint32_t clientId) {
  bool owned = false;
  portENTER_CRITICAL(&ownerMux_);
  if (clientId == pttOwner_) {
    pttOwner_ = 0;
    owned = true;
  }
  portEXIT_CRITICAL(&ownerMux_);
  if (owned) {
    state_.forceRx("Klient PTT odlaczony - RX");
    diagnostics_.note("WARN", "PTT owner disconnected; returned to RX");
  }
}

}  // namespace g90app
