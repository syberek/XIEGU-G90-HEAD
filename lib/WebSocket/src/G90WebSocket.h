#pragma once

#include <Arduino.h>
#include <ESPAsyncWebServer.h>
#include <G90Controller.h>
#include <G90Spectrum.h>
#include <G90State.h>

namespace g90app {

class G90WebSocket {
 public:
  G90WebSocket(G90State& state, G90Controller& controller, G90Spectrum& spectrum);
  void attach(AsyncWebServer& server);
  void loop(uint32_t nowMs);
  size_t clients() const { return socket_.count(); }

 private:
  static void eventThunk(AsyncWebSocket* server, AsyncWebSocketClient* client,
                         AwsEventType type, void* arg, uint8_t* data, size_t len);
  void onEvent(AsyncWebSocketClient* client, AwsEventType type, void* arg,
               uint8_t* data, size_t len);

  G90State& state_;
  G90Controller& controller_;
  G90Spectrum& spectrum_;
  AsyncWebSocket socket_{"/ws"};
  uint32_t lastStatusMs_ = 0;
  uint32_t lastFftSequence_ = 0;
  static G90WebSocket* instance_;
};

}  // namespace g90app

