#include "G90Protocol.h"

#include <ctype.h>
#include <string.h>

namespace g90 {
namespace {

constexpr uint32_t kCrcPolynomial = 0x04C11DB7UL;

bool equalsIgnoreCase(const char* a, const char* b) {
  if (!a || !b) return false;
  while (*a && *b) {
    if (toupper(static_cast<unsigned char>(*a)) !=
        toupper(static_cast<unsigned char>(*b))) {
      return false;
    }
    ++a;
    ++b;
  }
  return *a == '\0' && *b == '\0';
}

void packVfo(uint8_t* frame, size_t base, uint32_t frequency, uint8_t mode,
             uint8_t att, uint8_t agc, uint8_t filterHigh,
             uint8_t filterLow, uint8_t fftScale, uint8_t pad) {
  writeLe32(frame + base, frequency);
  frame[base + 4] = att;
  frame[base + 5] = mode;
  frame[base + 6] = agc;
  frame[base + 7] = pad;
  frame[base + 8] = filterHigh;
  frame[base + 9] = filterLow;
  frame[base + 15] = fftScale & 0x0F;
}

}  // namespace

uint32_t readLe32(const uint8_t* data) {
  return static_cast<uint32_t>(data[0]) |
         (static_cast<uint32_t>(data[1]) << 8U) |
         (static_cast<uint32_t>(data[2]) << 16U) |
         (static_cast<uint32_t>(data[3]) << 24U);
}

void writeLe32(uint8_t* data, uint32_t value) {
  data[0] = static_cast<uint8_t>(value);
  data[1] = static_cast<uint8_t>(value >> 8U);
  data[2] = static_cast<uint8_t>(value >> 16U);
  data[3] = static_cast<uint8_t>(value >> 24U);
}

uint32_t crc32Stm32(const uint8_t* data, size_t length) {
  if (!data || (length & 3U) != 0U) return 0;
  uint32_t crc = 0xFFFFFFFFUL;
  for (size_t i = 0; i < length; i += 4) {
    // STM32 feeds little-endian uint32 words MSB-first into the CRC engine.
    crc ^= readLe32(data + i);
    for (uint8_t bit = 0; bit < 32; ++bit) {
      crc = (crc & 0x80000000UL) ? (crc << 1U) ^ kCrcPolynomial
                                 : (crc << 1U);
    }
  }
  return crc;
}

const char* profileName(FirmwareProfile profile) {
  switch (profile) {
    case FirmwareProfile::V178: return "1.78";
    case FirmwareProfile::V179: return "1.79";
    case FirmwareProfile::V181: return "1.81";
  }
  return "1.81";
}

bool parseProfile(const char* text, FirmwareProfile& profile) {
  if (equalsIgnoreCase(text, "1.78") || equalsIgnoreCase(text, "178") ||
      equalsIgnoreCase(text, "GSOC")) {
    profile = FirmwareProfile::V178;
    return true;
  }
  if (equalsIgnoreCase(text, "1.79") || equalsIgnoreCase(text, "179") ||
      equalsIgnoreCase(text, "1.79+")) {
    profile = FirmwareProfile::V179;
    return true;
  }
  if (equalsIgnoreCase(text, "1.81") || equalsIgnoreCase(text, "181")) {
    profile = FirmwareProfile::V181;
    return true;
  }
  return false;
}

const char* modeName(RadioMode mode) {
  switch (mode) {
    case RadioMode::LSB: return "LSB";
    case RadioMode::LD: return "L-D";
    case RadioMode::USB: return "USB";
    case RadioMode::UD: return "U-D";
    case RadioMode::CW: return "CW";
    case RadioMode::CWR: return "CWR";
    case RadioMode::AM: return "AM";
    case RadioMode::NFM: return "NFM";
  }
  return "USB";
}

bool parseMode(const char* text, RadioMode& mode) {
  if (equalsIgnoreCase(text, "LSB")) mode = RadioMode::LSB;
  else if (equalsIgnoreCase(text, "L-D") || equalsIgnoreCase(text, "LD")) mode = RadioMode::LD;
  else if (equalsIgnoreCase(text, "USB")) mode = RadioMode::USB;
  else if (equalsIgnoreCase(text, "U-D") || equalsIgnoreCase(text, "UD")) mode = RadioMode::UD;
  else if (equalsIgnoreCase(text, "CW")) mode = RadioMode::CW;
  else if (equalsIgnoreCase(text, "CWR") || equalsIgnoreCase(text, "CW-R")) mode = RadioMode::CWR;
  else if (equalsIgnoreCase(text, "AM")) mode = RadioMode::AM;
  else if (equalsIgnoreCase(text, "NFM") || equalsIgnoreCase(text, "FM")) mode = RadioMode::NFM;
  else return false;
  return true;
}

bool modeWireValue(FirmwareProfile profile, RadioMode mode, uint8_t& value) {
  if (profile == FirmwareProfile::V178) {
    switch (mode) {
      case RadioMode::LSB: value = 0; return true;
      case RadioMode::USB: value = 1; return true;
      case RadioMode::CW: value = 2; return true;
      case RadioMode::CWR: value = 3; return true;
      case RadioMode::AM: value = 4; return true;
      case RadioMode::NFM: value = 5; return true;
      default: return false;
    }
  }
  switch (mode) {
    case RadioMode::LSB: value = 0; return true;
    case RadioMode::LD: value = 1; return true;
    case RadioMode::USB: value = 2; return true;
    case RadioMode::UD: value = 3; return true;
    case RadioMode::CW: value = 4; return true;
    case RadioMode::CWR: value = 5; return true;
    case RadioMode::AM: value = 6; return true;
    case RadioMode::NFM: value = 7; return true;
  }
  return false;
}

bool encodeFilter(FirmwareProfile profile, uint16_t highHz, uint16_t lowHz,
                  uint8_t& highRaw, uint8_t& lowRaw) {
  int high = 0;
  int low = 0;
  if (profile == FirmwareProfile::V178) {
    high = (static_cast<int>(highHz) - 125) / 25;
    low = (static_cast<int>(lowHz) - 100) / 25;
  } else {
    high = highHz < 50 ? 0 : (static_cast<int>(highHz) - 50) / 50;
    low = lowHz < 50 ? 0 : (static_cast<int>(lowHz) - 50) / 50;
  }
  if (high < 0) high = 0;
  if (low < 0) low = 0;
  if (high > 255) high = 255;
  if (low > 255) low = 255;
  highRaw = static_cast<uint8_t>(high);
  lowRaw = static_cast<uint8_t>(low);
  return true;
}

bool buildHeadFrame(FirmwareProfile profile, const HeadState& state,
                    TxRequest txRequest, uint8_t out[kHeadFrameSize]) {
  if (!out) return false;
  uint8_t modeA = 0;
  uint8_t modeB = 0;
  uint8_t filterHigh = 0;
  uint8_t filterLow = 0;
  if (!modeWireValue(profile, state.modeA, modeA) ||
      !modeWireValue(profile, state.modeB, modeB) ||
      !encodeFilter(profile, state.filterHighHz, state.filterLowHz,
                    filterHigh, filterLow)) {
    return false;
  }
  if (state.fftScale < 1 || state.fftScale > 10) return false;
  if (profile != FirmwareProfile::V178 && state.fftScale != 1) return false;

  memset(out, 0, kHeadFrameSize);
  out[0] = kHeadSync0;
  out[1] = kHeadSync1;
  packVfo(out, 4, state.freqAHz, modeA, state.attMode, state.agc,
          filterHigh, filterLow, state.fftScale, 0);
  packVfo(out, 20, state.freqBHz, modeB, state.attMode, state.agc,
          filterHigh, filterLow, state.fftScale, 0x55);

  // Community/stock-like nonsemantic defaults used by the Python reference.
  out[38] = kOperateMask;
  if (state.cwQskEnabled) out[38] |= 0x01;
  if (state.cwDisplayEnabled) out[38] |= kCwDisplayMask;
  out[39] = 125;
  const uint8_t rfGain = state.rfGain > 100 ? 100 : state.rfGain;
  out[42] = static_cast<uint8_t>((rfGain & 0x1F) << 3);
  out[43] = static_cast<uint8_t>((state.beepEnabled ? 0x08 : 0x00) |
                                 ((rfGain >> 5) & 0x03));
  out[44] = state.rfPower;
  out[45] = state.sqlLevel;
  out[46] = static_cast<uint8_t>(((state.nbLevel > 10 ? 10 : state.nbLevel) << 4) |
                                 (state.nbWidth > 10 ? 10 : state.nbWidth));
  out[48] = state.volume;
  out[49] = state.micGain;
  out[50] = 0x50;
  out[51] = state.cwQskTimeRaw > 20 ? 20 : state.cwQskTimeRaw;
  out[52] = 2;
  out[53] = 6;
  memset(out + 56, 0xFF, 4);
  out[60] = state.cwWpm < 5 ? 5 : (state.cwWpm > 50 ? 50 : state.cwWpm);
  out[61] = static_cast<uint8_t>(((state.cwRatioRaw > 15 ? 15 : state.cwRatioRaw) << 4) |
                                 (state.cwModeB ? 0x04 : 0x00) |
                                 (state.cwKeyerMode > 2 ? 1 : state.cwKeyerMode));
  const uint8_t unknown4[20] = {
      0xFF, 0x0F, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
      0x1F, 0x00, 0x00, 0x30, 0x00, 0x00, 0x00, 0x00, 0x00, 0x32};
  memcpy(out + 62, unknown4, sizeof(unknown4));
  out[82] = state.swrThresholdRaw > 9 ? 9 : state.swrThresholdRaw;
  out[83] = static_cast<uint8_t>(((state.auxOutVolume > 15 ? 15 : state.auxOutVolume) << 4) |
                                 (state.auxInVolume > 15 ? 15 : state.auxInVolume));
  const int16_t ritHz = state.ritHz < -500 ? -500 :
      (state.ritHz > 500 ? 500 : state.ritHz);
  const uint16_t ritWire = static_cast<uint16_t>(ritHz) & 0x03FF;
  out[84] = static_cast<uint8_t>(ritWire & 0xFF);
  out[85] = static_cast<uint8_t>(ritWire >> 8);
  out[86] = 0xFF;
  out[87] = 0xFF;

  // Stock-head controls are independent: tuner in/out is persistent state,
  // while PTT and the momentary ATU tuning request are TX actions.
  out[kTunerEnableByte] &= static_cast<uint8_t>(~kTunerEnableMask);
  if (state.tunerEnabled) out[kTunerEnableByte] |= kTunerEnableMask;
  out[kNoiseBlankerByte] &= static_cast<uint8_t>(~kNoiseBlankerMask);
  if (state.noiseBlankerEnabled) {
    out[kNoiseBlankerByte] |= kNoiseBlankerMask;
  }
  out[kCompressorByte] &= static_cast<uint8_t>(~kCompressorMask);
  if (state.compressorEnabled) out[kCompressorByte] |= kCompressorMask;
  out[kSplitByte] &= static_cast<uint8_t>(~kSplitMask);
  if (state.splitEnabled) out[kSplitByte] |= kSplitMask;
  out[kPanelLockByte] &= static_cast<uint8_t>(~kPanelLockMask);
  if (state.panelLocked) out[kPanelLockByte] |= kPanelLockMask;
  out[kActiveVfoByte] &= static_cast<uint8_t>(~kActiveVfoBMask);
  if (state.activeVfoB) out[kActiveVfoByte] |= kActiveVfoBMask;

  // Mutually exclusive manual PTT / ATU tune request. VOX is never emitted.
  out[kPttByte] &= static_cast<uint8_t>(~kPttMask);
  out[kTuneByte] &= static_cast<uint8_t>(~kTuneMask);
  out[kOperateByte] = static_cast<uint8_t>((out[kOperateByte] | kOperateMask) & ~kVoxMask);
  if (txRequest == TxRequest::Ptt) out[kPttByte] |= kPttMask;
  if (txRequest == TxRequest::Tune) out[kTuneByte] |= kTuneMask;

  writeLe32(out + kHeadCrcOffset, crc32Stm32(out, kHeadCrcOffset));
  return validateHeadFrame(out, kHeadFrameSize);
}

bool validateHeadFrame(const uint8_t* frame, size_t length) {
  if (!frame || length != kHeadFrameSize || frame[0] != kHeadSync0 ||
      frame[1] != kHeadSync1) {
    return false;
  }
  return readLe32(frame + kHeadCrcOffset) == crc32Stm32(frame, kHeadCrcOffset);
}

bool frameRequestsTx(const uint8_t* frame, size_t length) {
  if (!frame || length < 39) return false;
  return (frame[kPttByte] & kPttMask) || (frame[kTuneByte] & kTuneMask) ||
         (frame[kOperateByte] & kVoxMask);
}

bool buildBodyFrame(const uint8_t header[kFftOffset],
                    const uint16_t fft[kFftBins],
                    uint8_t out[kBodyFrameSize]) {
  if (!header || !fft || !out) return false;
  memset(out, 0, kBodyFrameSize);
  memcpy(out, header, kFftOffset);
  for (size_t i = 0; i < kFftBins; ++i) {
    out[kFftOffset + i * 2] = static_cast<uint8_t>(fft[i]);
    out[kFftOffset + i * 2 + 1] = static_cast<uint8_t>(fft[i] >> 8U);
  }
  writeLe32(out + kBodyCrcOffset, crc32Stm32(out, kBodyCrcOffset));
  return true;
}

bool decodeBodyFrame(const uint8_t* frame, size_t length, DecodedBodyFrame& out) {
  if (!frame || length != kBodyFrameSize) return false;
  out.crc = readLe32(frame + kBodyCrcOffset);
  out.crcOk = out.crc == crc32Stm32(frame, kBodyCrcOffset);
  if (!out.crcOk) return false;

  out.status.sMeter = static_cast<int16_t>(frame[0]) - 256;
  out.status.powerRaw = frame[1];
  out.status.swrRaw = frame[2];
  out.status.voltageRaw = frame[3];
  out.status.alcRaw = frame[5];
  out.status.atu = frame[4] & 0x03;
  out.status.versionReady = frame[4] & 0x04;
  out.status.statusIcon = frame[4] & 0x08;
  out.status.bandBypass = frame[4] & 0x10;
  out.status.cwFlag = frame[4] & 0x20;
  out.status.fwMinor = frame[6];
  out.status.fwMajor = frame[7];
  const uint32_t flags = readLe32(frame + 8);
  out.status.linkFlag = flags & 0x40000000UL;
  out.status.rxHandshake = flags & 0x80000000UL;
  out.status.version = frame[12];
  memcpy(out.status.cwText, frame + 20, 28);
  out.status.cwText[28] = '\0';
  for (size_t i = 0; i < 28; ++i) {
    const uint8_t c = static_cast<uint8_t>(out.status.cwText[i]);
    if (c == '\0') break;
    if (c < 0x20 || c > 0x7E) out.status.cwText[i] = ' ';
  }
  for (size_t i = 0; i < kFftBins; ++i) {
    out.fft[i] = static_cast<uint16_t>(frame[kFftOffset + i * 2]) |
                 (static_cast<uint16_t>(frame[kFftOffset + i * 2 + 1]) << 8U);
  }
  return true;
}

SyncResult BodyFrameSynchronizer::push(uint8_t byte, DecodedBodyFrame& out) {
  SyncResult result;
  if (used_ < kBodyFrameSize) buffer_[used_++] = byte;
  if (used_ < kBodyFrameSize) return result;

  if (decodeBodyFrame(buffer_, kBodyFrameSize, out)) {
    memcpy(lastFrame_, buffer_, kBodyFrameSize);
    used_ = 0;
    resyncing_ = false;
    result.frameReady = true;
    return result;
  }

  if (!resyncing_) {
    resyncing_ = true;
    ++badFrames_;
    result.badFrame = true;
  }
  memmove(buffer_, buffer_ + 1, kBodyFrameSize - 1);
  used_ = kBodyFrameSize - 1;
  ++droppedBytes_;
  result.droppedBytes = 1;
  return result;
}

void BodyFrameSynchronizer::reset() {
  used_ = 0;
  resyncing_ = false;
  memset(buffer_, 0, sizeof(buffer_));
}

}  // namespace g90
