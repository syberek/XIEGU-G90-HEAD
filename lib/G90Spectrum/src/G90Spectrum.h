#pragma once

#include <Arduino.h>
#include <G90Protocol.h>
#include <G90State.h>

namespace g90app {

class G90Spectrum {
 public:
  static constexpr size_t kPacketSize = 20 + g90::kFftBins * 2;

  void makeDemoFrame(uint32_t phase, uint8_t raw[g90::kBodyFrameSize],
                     g90::DecodedBodyFrame& decoded) const;
  size_t makeWebSocketPacket(const RuntimeSnapshot& snapshot, uint32_t nowMs,
                             uint8_t out[kPacketSize]) const;
};

}  // namespace g90app

