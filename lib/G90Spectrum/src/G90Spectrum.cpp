#include "G90Spectrum.h"

#include <math.h>
#include <string.h>

namespace g90app {

void G90Spectrum::makeDemoFrame(uint32_t phase, uint8_t raw[g90::kBodyFrameSize],
                                g90::DecodedBodyFrame& decoded) const {
  uint8_t header[g90::kFftOffset]{};
  header[0] = static_cast<uint8_t>(-73 + static_cast<int>(phase % 9));
  header[1] = 0;
  header[2] = 10;
  header[3] = 138;
  header[4] = 0x04;
  header[5] = 0;
  header[6] = 0x81;
  header[7] = 0x01;
  header[11] = 0xC0;
  header[12] = 0x81;
  memcpy(header + 20, "DEMO - NOT RF", 13);

  uint16_t bins[g90::kFftBins]{};
  for (size_t i = 0; i < g90::kFftBins; ++i) {
    const float noise = 5.0f + 2.0f * sinf(static_cast<float>(i * 17 + phase) * 0.19f);
    const float p1x = (static_cast<float>(i) - (48.0f + 9.0f * sinf(phase * 0.03f))) / 2.2f;
    const float p2x = (static_cast<float>(i) - 103.0f) / 4.2f;
    const float p3x = (static_cast<float>(i) - 78.0f) / 1.3f;
    float value = noise + 46.0f * expf(-0.5f * p1x * p1x) +
                  27.0f * expf(-0.5f * p2x * p2x) +
                  16.0f * expf(-0.5f * p3x * p3x);
    if (value < 0) value = 0;
    if (value > 65535) value = 65535;
    bins[i] = static_cast<uint16_t>(value);
  }
  g90::buildBodyFrame(header, bins, raw);
  g90::decodeBodyFrame(raw, g90::kBodyFrameSize, decoded);
}

size_t G90Spectrum::makeWebSocketPacket(const RuntimeSnapshot& snapshot,
                                        uint32_t nowMs,
                                        uint8_t out[kPacketSize]) const {
  if (!out) return 0;
  out[0] = 'G'; out[1] = '9'; out[2] = '0'; out[3] = 'F';
  out[4] = 1;
  out[5] = snapshot.demoMode ? 0x01 : 0x00;
  out[6] = static_cast<uint8_t>(g90::kFftBins);
  out[7] = static_cast<uint8_t>(g90::kFftBins >> 8U);
  g90::writeLe32(out + 8, snapshot.fftSequence);
  g90::writeLe32(out + 12, nowMs);
  g90::writeLe32(out + 16, snapshot.head.activeVfoB
      ? snapshot.head.freqBHz : snapshot.head.freqAHz);
  for (size_t i = 0; i < g90::kFftBins; ++i) {
    out[20 + i * 2] = static_cast<uint8_t>(snapshot.fft[i]);
    out[20 + i * 2 + 1] = static_cast<uint8_t>(snapshot.fft[i] >> 8U);
  }
  return kPacketSize;
}

}  // namespace g90app
