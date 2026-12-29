#include "G90Transport.h"

#include <AppConfig.h>
#include <string.h>

namespace g90app {

G90Transport::G90Transport(G90State& state, Diagnostics& diagnostics,
                           G90Spectrum& spectrum)
    : state_(state), diagnostics_(diagnostics), spectrum_(spectrum) {}

bool G90Transport::begin(int rxPin, int txPin, uint32_t baud) {
  rxPin_ = rxPin;
  txPin_ = txPin;
  baud_ = baud;
  serial_.setRxBufferSize(2048);
  serial_.begin(baud, SERIAL_8N1, rxPin, txPin);
  const BaseType_t result = xTaskCreatePinnedToCore(
      taskEntry, "g90-uart", 6144, this, 4, &task_, 0);
  if (result != pdPASS) {
    diagnostics_.note("ERROR", "Cannot create UART task");
    return false;
  }
  diagnostics_.note("INFO", "UART task started on core 0");
  return true;
}

bool G90Transport::requestPins(int rxPin, int txPin) {
  if (rxPin < 0 || txPin < 0 || rxPin == txPin) return false;
  portENTER_CRITICAL(&pinMux_);
  pendingRxPin_ = rxPin;
  pendingTxPin_ = txPin;
  pinsPending_ = true;
  portEXIT_CRITICAL(&pinMux_);
  return true;
}

void G90Transport::taskEntry(void* context) {
  static_cast<G90Transport*>(context)->taskLoop();
}

void G90Transport::taskLoop() {
  for (;;) {
    applyPendingPins();
    const uint32_t now = millis();
    state_.enforceSafety(now, appcfg::kPttDeadmanMs, appcfg::kBodyLinkTimeoutMs);
    const RuntimeSnapshot snapshot = state_.snapshot(now);
    if (snapshot.demoMode) {
      while (serial_.available()) serial_.read();
      synchronizer_.reset();
      if (static_cast<uint32_t>(now - lastDemoMs_) >= 80) {
        produceDemoFrame(now);
        lastDemoMs_ = now;
      }
    } else {
      if (static_cast<uint32_t>(now - lastHeadMs_) >= appcfg::kHeadPeriodMs) {
        sendHeadFrame(snapshot);
        lastHeadMs_ = now;
      }
      processLiveRx();
    }
    vTaskDelay(pdMS_TO_TICKS(2));
  }
}

void G90Transport::applyPendingPins() {
  int newRx = -1;
  int newTx = -1;
  portENTER_CRITICAL(&pinMux_);
  if (pinsPending_) {
    newRx = pendingRxPin_;
    newTx = pendingTxPin_;
    pinsPending_ = false;
  }
  portEXIT_CRITICAL(&pinMux_);
  if (newRx < 0 || newTx < 0) return;

  state_.forceRx("Zmiana pinow UART - RX");
  serial_.flush();
  serial_.end();
  delay(10);
  synchronizer_.reset();
  serial_.begin(baud_, SERIAL_8N1, newRx, newTx);
  rxPin_ = newRx;
  txPin_ = newTx;
  diagnostics_.note("INFO", "UART pins changed without reboot");
}

void G90Transport::sendHeadFrame(const RuntimeSnapshot& snapshot) {
  uint8_t frame[g90::kHeadFrameSize];
  const g90::TxRequest request = snapshot.tune ? g90::TxRequest::Tune
      : (snapshot.ptt ? g90::TxRequest::Ptt : g90::TxRequest::Receive);
  if (!g90::buildHeadFrame(snapshot.profile, snapshot.head, request, frame) ||
      !g90::validateHeadFrame(frame, sizeof(frame))) {
    state_.forceRx("Blad budowania ramki - powrot do RX");
    diagnostics_.note("ERROR", "Outgoing head frame validation failed");
    return;
  }
  // PTT and TUNE are mutually exclusive; VOX is never generated.
  const bool requestsTx = g90::frameRequestsTx(frame, sizeof(frame));
  const bool pttBit = frame[g90::kPttByte] & g90::kPttMask;
  const bool tuneBit = frame[g90::kTuneByte] & g90::kTuneMask;
  if (requestsTx != (request != g90::TxRequest::Receive) ||
      pttBit != (request == g90::TxRequest::Ptt) ||
      tuneBit != (request == g90::TxRequest::Tune) ||
      (frame[g90::kOperateByte] & g90::kVoxMask)) {
    state_.forceRx("Niedozwolony bit TX - powrot do RX");
    diagnostics_.note("ERROR", "TX firewall rejected outgoing frame");
    return;
  }
  if (serial_.write(frame, sizeof(frame)) == sizeof(frame)) {
    state_.countHeadFrame();
    diagnostics_.recordHead(frame);
  }
}

void G90Transport::processLiveRx() {
  while (serial_.available()) {
    const int value = serial_.read();
    if (value < 0) continue;
    g90::DecodedBodyFrame body;
    const g90::SyncResult result = synchronizer_.push(static_cast<uint8_t>(value), body);
    if (result.badFrame) {
      state_.countBadBody();
      diagnostics_.note("WARN", "CRC mismatch; byte-wise body resync started");
    }
    if (result.droppedBytes) state_.countResyncDrop(result.droppedBytes);
    if (result.frameReady) {
      diagnostics_.recordBody(synchronizer_.lastFrame(), true);
      state_.updateBody(body, millis());
    }
  }
}

void G90Transport::produceDemoFrame(uint32_t nowMs) {
  uint8_t raw[g90::kBodyFrameSize];
  g90::DecodedBodyFrame body;
  spectrum_.makeDemoFrame(demoPhase_++, raw, body);
  diagnostics_.recordBody(raw, true);
  state_.updateBody(body, nowMs);
}

}  // namespace g90app
