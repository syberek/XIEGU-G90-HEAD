#include "G90WebServer.h"

#include <ArduinoJson.h>
#include <EmbeddedWebAssets.h>

namespace g90app {

G90WebServer::G90WebServer(G90WebSocket& webSocket, Diagnostics& diagnostics,
                           WiFiManager& wifi, CydDisplay& display)
    : webSocket_(webSocket), diagnostics_(diagnostics), wifi_(wifi),
      display_(display) {}

bool G90WebServer::begin() {
  webSocket_.attach(server_);

  auto serveAsset = [](AsyncWebServerRequest* request, const uint8_t* data,
                       size_t size, const char* contentType) {
    AsyncWebServerResponse* response = request->beginResponse_P(
        200, contentType, data, size);
    response->addHeader("Content-Encoding", "gzip");
    response->addHeader("Cache-Control", "public, max-age=300");
    request->send(response);
  };
  server_.on("/", HTTP_GET, [serveAsset](AsyncWebServerRequest* request) {
    serveAsset(request, webassets::index_html, webassets::index_html_size,
               webassets::index_html_type);
  });
  server_.on("/index.html", HTTP_GET, [serveAsset](AsyncWebServerRequest* request) {
    serveAsset(request, webassets::index_html, webassets::index_html_size,
               webassets::index_html_type);
  });
  server_.on("/styles.css", HTTP_GET, [serveAsset](AsyncWebServerRequest* request) {
    serveAsset(request, webassets::styles_css, webassets::styles_css_size,
               webassets::styles_css_type);
  });
  server_.on("/app.js", HTTP_GET, [serveAsset](AsyncWebServerRequest* request) {
    serveAsset(request, webassets::app_js, webassets::app_js_size,
               webassets::app_js_type);
  });

  server_.on("/api/logs", HTTP_GET, [this](AsyncWebServerRequest* request) {
    AsyncWebServerResponse* response = request->beginResponse(
        200, "text/plain; charset=utf-8", diagnostics_.exportText());
    response->addHeader("Content-Disposition",
                        "attachment; filename=\"g90-diagnostics.txt\"");
    response->addHeader("Cache-Control", "no-store");
    request->send(response);
  });

  server_.on("/api/raw", HTTP_GET, [this](AsyncWebServerRequest* request) {
    JsonDocument doc;
    doc["head"] = diagnostics_.latestHeadHex();
    doc["body"] = diagnostics_.latestBodyHex();
    String body;
    body.reserve(1200);
    serializeJson(doc, body);
    AsyncWebServerResponse* response = request->beginResponse(200, "application/json", body);
    response->addHeader("Cache-Control", "no-store");
    request->send(response);
  });

  server_.on("/api/network", HTTP_GET, [this](AsyncWebServerRequest* request) {
    AsyncWebServerResponse* response = request->beginResponse(
        200, "application/json", wifi_.statusJson());
    response->addHeader("Cache-Control", "no-store");
    request->send(response);
  });

  server_.on("/api/encoder", HTTP_GET, [this](AsyncWebServerRequest* request) {
    AsyncWebServerResponse* response = request->beginResponse(
        200, "application/json", display_.encoderDiagnosticsJson());
    response->addHeader("Cache-Control", "no-store");
    request->send(response);
  });

  server_.onNotFound([](AsyncWebServerRequest* request) {
    request->send(404, "text/plain; charset=utf-8", "G90 WEB HEAD: 404");
  });
  server_.begin();
  diagnostics_.note("INFO", "HTTP/WebSocket server started from embedded assets");
  return true;
}

}  // namespace g90app
