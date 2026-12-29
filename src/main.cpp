#include <Arduino.h>
#include <AppConfig.h>
#include <CydDisplay.h>
#include <Diagnostics.h>
#include <G90Controller.h>
#include <G90Spectrum.h>
#include <G90State.h>
#include <G90Transport.h>
#include <G90WebServer.h>
#include <G90WebSocket.h>
#include <MicPtt.h>
#include <Settings.h>
#include <WiFiManager.h>
#include <esp_task_wdt.h>

using namespace g90app;

namespace {

Diagnostics diagnostics;
Settings settings;
G90State radioState;
G90Spectrum spectrum;
G90Transport transport(radioState, diagnostics, spectrum);
G90Controller controller(radioState, settings, diagnostics, transport);
WiFiManager wifi(settings, diagnostics);
G90WebSocket webSocket(radioState, controller, spectrum);
CydDisplay display(radioState, controller, settings);
G90WebServer webServer(webSocket, diagnostics, wifi, display);
MicPtt micPtt(controller, diagnostics);

}  // namespace

void setup() {
  Serial.begin(115200);
  delay(100);
  Serial.println();
  Serial.printf("%s %s v%s\n", appcfg::kProductName, appcfg::kCallsign,
                appcfg::kVersion);
  diagnostics.begin();
  if (!settings.begin()) diagnostics.note("ERROR", "NVS/Preferences startup failed");
  radioState.restoreHeadState(settings.get().radio);
  radioState.setProfile(settings.get().profile);
  radioState.setDemoMode(settings.get().demoMode);

  display.begin();
  micPtt.begin();
  transport.begin(settings.get().uartRxPin, settings.get().uartTxPin,
                  appcfg::kUartBaud);
  wifi.begin();
  webServer.begin();

  // Arduino core already manages the task watchdog. Register the main loop as well.
  esp_task_wdt_add(nullptr);
  diagnostics.note("INFO", "System ready");
}

void loop() {
  const uint32_t now = millis();
  static uint32_t lastLiveLogMs = 0;
  wifi.loop();
  settings.loop(now);
  controller.loop(now);
  micPtt.loop(now);
  webSocket.loop(now);
  display.loop(now, webSocket.clients());
  if (static_cast<uint32_t>(now - lastLiveLogMs) >= 1000) {
    lastLiveLogMs = now;
    const RuntimeSnapshot s = radioState.snapshot(now);
    Serial.printf(
        "LIVE demo=%u base=%u headTx=%lu bodyOk=%lu bodyBad=%lu drops=%lu "
        "Sraw=%u Po=%u SWR=%u U=%.1fV PTT=%u MIC=%u RAW=%u ARM=%u RX=%u TX=%u\n",
        s.demoMode ? 1U : 0U, s.baseConnected ? 1U : 0U,
        static_cast<unsigned long>(s.headFrames),
        static_cast<unsigned long>(s.bodyFramesOk),
        static_cast<unsigned long>(s.bodyFramesBad),
        static_cast<unsigned long>(s.resyncDrops),
        static_cast<unsigned>(static_cast<uint8_t>(s.body.sMeter)),
        s.body.powerRaw, s.body.swrRaw, s.body.voltageV(), s.ptt ? 1U : 0U,
        micPtt.pressed() ? 1U : 0U, micPtt.rawPressed() ? 1U : 0U,
        micPtt.armed() ? 1U : 0U,
        settings.get().uartRxPin, settings.get().uartTxPin);
  }
  esp_task_wdt_reset();
  delay(2);
}
