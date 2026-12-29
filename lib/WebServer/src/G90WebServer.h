#pragma once

#include <Arduino.h>
#include <CydDisplay.h>
#include <Diagnostics.h>
#include <ESPAsyncWebServer.h>
#include <G90WebSocket.h>
#include <WiFiManager.h>

namespace g90app {

class G90WebServer {
 public:
  G90WebServer(G90WebSocket& webSocket, Diagnostics& diagnostics,
               WiFiManager& wifi, CydDisplay& display);
  bool begin();

 private:
  G90WebSocket& webSocket_;
  Diagnostics& diagnostics_;
  WiFiManager& wifi_;
  CydDisplay& display_;
  AsyncWebServer server_{80};
};

}  // namespace g90app
