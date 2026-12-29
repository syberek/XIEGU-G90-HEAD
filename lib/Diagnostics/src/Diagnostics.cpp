#include "Diagnostics.h"

#include <string.h>

namespace g90app {

Diagnostics::Diagnostics() = default;
Diagnostics::~Diagnostics() {
  if (mutex_) vSemaphoreDelete(mutex_);
}

void Diagnostics::begin() {
  if (!mutex_) mutex_ = xSemaphoreCreateMutex();
  note("INFO", "Diagnostics started");
}

void Diagnostics::note(const char* level, const char* message) {
  if (!mutex_) return;
  if (xSemaphoreTake(mutex_, pdMS_TO_TICKS(20)) != pdTRUE) return;
  Event& event = events_[eventWrite_];
  event.ms = millis();
  strncpy(event.level, level ? level : "INFO", sizeof(event.level) - 1);
  event.level[sizeof(event.level) - 1] = '\0';
  strncpy(event.text, message ? message : "", sizeof(event.text) - 1);
  event.text[sizeof(event.text) - 1] = '\0';
  eventWrite_ = (eventWrite_ + 1) % kEventCount;
  if (eventUsed_ < kEventCount) ++eventUsed_;
  xSemaphoreGive(mutex_);
}

void Diagnostics::recordHead(const uint8_t frame[g90::kHeadFrameSize]) {
  if (!mutex_ || !frame) return;
  if (xSemaphoreTake(mutex_, pdMS_TO_TICKS(5)) != pdTRUE) return;
  memcpy(lastHead_, frame, sizeof(lastHead_));
  haveHead_ = true;
  xSemaphoreGive(mutex_);
}

void Diagnostics::recordBody(const uint8_t frame[g90::kBodyFrameSize], bool crcOk) {
  if (!mutex_ || !frame) return;
  if (xSemaphoreTake(mutex_, pdMS_TO_TICKS(5)) != pdTRUE) return;
  memcpy(lastBody_, frame, sizeof(lastBody_));
  haveBody_ = true;
  xSemaphoreGive(mutex_);
  if (!crcOk) note("WARN", "Body frame CRC error");
}

String Diagnostics::toHex(const uint8_t* data, size_t length) {
  static const char digits[] = "0123456789ABCDEF";
  String result;
  result.reserve(length * 2);
  for (size_t i = 0; i < length; ++i) {
    result += digits[data[i] >> 4];
    result += digits[data[i] & 0x0F];
  }
  return result;
}

String Diagnostics::latestHeadHex() const {
  if (!mutex_ || xSemaphoreTake(mutex_, pdMS_TO_TICKS(50)) != pdTRUE) return {};
  String result = haveHead_ ? toHex(lastHead_, sizeof(lastHead_)) : String();
  xSemaphoreGive(mutex_);
  return result;
}

String Diagnostics::latestBodyHex() const {
  if (!mutex_ || xSemaphoreTake(mutex_, pdMS_TO_TICKS(50)) != pdTRUE) return {};
  String result = haveBody_ ? toHex(lastBody_, sizeof(lastBody_)) : String();
  xSemaphoreGive(mutex_);
  return result;
}

String Diagnostics::exportText() const {
  String result;
  result.reserve(7000);
  result += "G90 WEB HEAD SP7THC diagnostics\n";
  if (!mutex_ || xSemaphoreTake(mutex_, pdMS_TO_TICKS(100)) != pdTRUE) {
    result += "diagnostics mutex unavailable\n";
    return result;
  }
  const size_t first = (eventWrite_ + kEventCount - eventUsed_) % kEventCount;
  for (size_t i = 0; i < eventUsed_; ++i) {
    const Event& event = events_[(first + i) % kEventCount];
    result += '[';
    result += event.ms;
    result += "] ";
    result += event.level;
    result += ' ';
    result += event.text;
    result += '\n';
  }
  if (haveHead_) {
    result += "HEAD_TX=";
    result += toHex(lastHead_, sizeof(lastHead_));
    result += '\n';
  }
  if (haveBody_) {
    result += "BODY_RX=";
    result += toHex(lastBody_, sizeof(lastBody_));
    result += '\n';
  }
  xSemaphoreGive(mutex_);
  return result;
}

}  // namespace g90app

