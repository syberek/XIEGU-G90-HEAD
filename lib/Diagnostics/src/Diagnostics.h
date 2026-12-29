#pragma once

#include <Arduino.h>
#include <G90Protocol.h>

namespace g90app {

class Diagnostics {
 public:
  Diagnostics();
  ~Diagnostics();

  void begin();
  void note(const char* level, const char* message);
  void recordHead(const uint8_t frame[g90::kHeadFrameSize]);
  void recordBody(const uint8_t frame[g90::kBodyFrameSize], bool crcOk);
  String latestHeadHex() const;
  String latestBodyHex() const;
  String exportText() const;

 private:
  struct Event {
    uint32_t ms;
    char level[8];
    char text[112];
  };
  static constexpr size_t kEventCount = 48;
  mutable SemaphoreHandle_t mutex_ = nullptr;
  Event events_[kEventCount]{};
  size_t eventWrite_ = 0;
  size_t eventUsed_ = 0;
  uint8_t lastHead_[g90::kHeadFrameSize]{};
  uint8_t lastBody_[g90::kBodyFrameSize]{};
  bool haveHead_ = false;
  bool haveBody_ = false;

  static String toHex(const uint8_t* data, size_t length);
};

}  // namespace g90app

