#include "G90WebSocket.h"

#include <AppConfig.h>

namespace g90app {

G90WebSocket* G90WebSocket::instance_ = nullptr;

G90WebSocket::G90WebSocket(G90State& state, G90Controller& controller,
                           G90Spectrum& spectrum)
    : state_(state), controller_(controller), spectrum_(spectrum) {}

void G90WebSocket::attach(AsyncWebServer& server) {
  instance_ = this;
  socket_.onEvent(eventThunk);
  server.addHandler(&socket_);
}

void G90WebSocket::eventThunk(AsyncWebSocket*, AsyncWebSocketClient* client,
                              AwsEventType type, void* arg, uint8_t* data,
                              size_t len) {
  if (instance_) instance_->onEvent(client, type, arg, data, len);
}

void G90WebSocket::onEvent(AsyncWebSocketClient* client, AwsEventType type,
                           void* arg, uint8_t* data, size_t len) {
  if (!client) return;
  if (type == WS_EVT_CONNECT) {
    client->text(controller_.statusJson(millis()));
    return;
  }
  if (type == WS_EVT_DISCONNECT) {
    controller_.clientDisconnected(client->id());
    return;
  }
  if (type != WS_EVT_DATA || !arg) return;
  AwsFrameInfo* info = static_cast<AwsFrameInfo*>(arg);
  if (!info->final || info->index != 0 || info->len != len ||
      info->opcode != WS_TEXT || len == 0 || len > 1024) {
    client->text("{\"ok\":false,\"error\":\"Nieobslugiwana ramka WebSocket\"}");
    return;
  }
  char text[1025];
  memcpy(text, data, len);
  text[len] = '\0';
  String response;
  controller_.handleCommand(text, len, client->id(), response);
  client->text(response);
}

void G90WebSocket::loop(uint32_t nowMs) {
  if (socket_.count() == 0) {
    socket_.cleanupClients();
    return;
  }
  if (static_cast<uint32_t>(nowMs - lastStatusMs_) >= appcfg::kStatusPeriodMs) {
    socket_.textAll(controller_.statusJson(nowMs));
    lastStatusMs_ = nowMs;
  }
  const RuntimeSnapshot snapshot = state_.snapshot(nowMs);
  if (snapshot.fftSequence != lastFftSequence_) {
    uint8_t packet[G90Spectrum::kPacketSize];
    const size_t size = spectrum_.makeWebSocketPacket(snapshot, nowMs, packet);
    if (size) socket_.binaryAll(packet, size);
    lastFftSequence_ = snapshot.fftSequence;
  }
  socket_.cleanupClients();
}

}  // namespace g90app

