#pragma once

#include <stddef.h>
#include <stdint.h>

namespace g90 {

constexpr size_t kHeadFrameSize = 96;
constexpr size_t kBodyFrameSize = 372;
constexpr size_t kFftBins = 160;
constexpr size_t kFftOffset = 48;
constexpr size_t kHeadCrcOffset = 92;
constexpr size_t kBodyCrcOffset = 368;
constexpr uint8_t kHeadSync0 = 0x55;
constexpr uint8_t kHeadSync1 = 0xAA;
constexpr uint8_t kPttByte = 36;
constexpr uint8_t kPttMask = 0x80;
constexpr uint8_t kTunerEnableByte = 36;
constexpr uint8_t kTunerEnableMask = 0x20;
constexpr uint8_t kNoiseBlankerByte = 36;
constexpr uint8_t kNoiseBlankerMask = 0x10;
constexpr uint8_t kCompressorByte = 36;
constexpr uint8_t kCompressorMask = 0x08;
constexpr uint8_t kSplitByte = 36;
constexpr uint8_t kSplitMask = 0x02;
constexpr uint8_t kPanelLockByte = 36;
constexpr uint8_t kPanelLockMask = 0x01;
constexpr uint8_t kTuneByte = 37;
constexpr uint8_t kTuneMask = 0x20;
constexpr uint8_t kOperateByte = 38;
constexpr uint8_t kOperateMask = 0x02;
constexpr uint8_t kVoxMask = 0x08;
constexpr uint8_t kCwDisplayMask = 0x10;
constexpr uint8_t kActiveVfoByte = 54;
constexpr uint8_t kActiveVfoBMask = 0x01;

enum class FirmwareProfile : uint8_t { V178 = 0, V179 = 1, V181 = 2 };

enum class RadioMode : uint8_t {
  LSB = 0,
  LD,
  USB,
  UD,
  CW,
  CWR,
  AM,
  NFM,
};

enum class TxRequest : uint8_t { Receive = 0, Ptt = 1, Tune = 2 };

struct HeadState {
  uint32_t freqAHz = 14225000;
  uint32_t freqBHz = 7175000;
  RadioMode modeA = RadioMode::USB;
  RadioMode modeB = RadioMode::LSB;
  uint16_t filterHighHz = 2700;
  uint16_t filterLowHz = 200;
  uint8_t fftScale = 1;
  uint8_t attMode = 0;
  uint8_t agc = 0;
  uint8_t volume = 8;
  uint8_t micGain = 10;
  uint8_t rfPower = 1;
  uint8_t sqlLevel = 0;
  // Stock-head control fields carried in bytes 42-46 and 82-85.
  // RF gain is exposed by the original panel as 0-100%, although the wire
  // field itself has seven bits. NB parameters use one nibble each.
  uint8_t rfGain = 15;
  uint8_t nbLevel = 3;
  uint8_t nbWidth = 3;
  int16_t ritHz = 0;
  uint8_t cwWpm = 10;
  uint8_t cwQskTimeRaw = 2;
  uint8_t cwRatioRaw = 0;
  uint8_t cwKeyerMode = 1;
  uint8_t auxOutVolume = 9;
  uint8_t auxInVolume = 8;
  // Low nibble of head-frame byte 82. Stock mapping is
  // threshold = 1.8 + raw * 0.2. The stock head temporarily uses raw=0
  // while its SWR sweep is active.
  uint8_t swrThresholdRaw = 1;
  bool beepEnabled = true;
  bool cwQskEnabled = true;
  bool cwModeB = false;
  bool cwDisplayEnabled = false;
  bool tunerEnabled = false;
  bool noiseBlankerEnabled = false;
  bool compressorEnabled = false;
  bool splitEnabled = false;
  bool panelLocked = false;
  bool activeVfoB = false;
};

struct BodyStatus {
  // Body byte 0 is an offset level: dBm = raw - 256. int8_t is not enough
  // for the quiet-floor values seen on-air (for example 121 -> -135 dBm).
  int16_t sMeter = -256;
  // Community stock-head decoder: forward power is byte 1 in 0.1 W units.
  uint8_t powerRaw = 0;
  uint8_t swrRaw = 0;
  uint8_t voltageRaw = 0;
  uint8_t alcRaw = 0;
  uint8_t atu = 0;
  bool versionReady = false;
  bool statusIcon = false;
  bool bandBypass = false;
  bool cwFlag = false;
  uint8_t fwMinor = 0;
  uint8_t fwMajor = 0;
  bool linkFlag = false;
  bool rxHandshake = false;
  uint8_t version = 0;
  // BASE's built-in CW decoder returns a rolling, NUL-terminated ASCII
  // window in body bytes 20..47. The head only requests and displays it.
  char cwText[29]{};

  float voltageV() const { return static_cast<float>(voltageRaw) / 10.0f; }
  float powerW() const { return static_cast<float>(powerRaw) / 10.0f; }
};

struct DecodedBodyFrame {
  bool crcOk = false;
  uint32_t crc = 0;
  BodyStatus status{};
  uint16_t fft[kFftBins]{};
};

struct SyncResult {
  bool frameReady = false;
  bool badFrame = false;
  uint32_t droppedBytes = 0;
};

class BodyFrameSynchronizer {
 public:
  SyncResult push(uint8_t byte, DecodedBodyFrame& out);
  void reset();
  const uint8_t* lastFrame() const { return lastFrame_; }
  uint32_t badFrames() const { return badFrames_; }
  uint32_t droppedBytes() const { return droppedBytes_; }

 private:
  uint8_t buffer_[kBodyFrameSize]{};
  uint8_t lastFrame_[kBodyFrameSize]{};
  size_t used_ = 0;
  bool resyncing_ = false;
  uint32_t badFrames_ = 0;
  uint32_t droppedBytes_ = 0;
};

uint32_t crc32Stm32(const uint8_t* data, size_t length);
uint32_t readLe32(const uint8_t* data);
void writeLe32(uint8_t* data, uint32_t value);

const char* profileName(FirmwareProfile profile);
bool parseProfile(const char* text, FirmwareProfile& profile);
const char* modeName(RadioMode mode);
bool parseMode(const char* text, RadioMode& mode);
bool modeWireValue(FirmwareProfile profile, RadioMode mode, uint8_t& value);
bool encodeFilter(FirmwareProfile profile, uint16_t highHz, uint16_t lowHz,
                  uint8_t& highRaw, uint8_t& lowRaw);

bool buildHeadFrame(FirmwareProfile profile, const HeadState& state,
                    TxRequest txRequest, uint8_t out[kHeadFrameSize]);
bool validateHeadFrame(const uint8_t* frame, size_t length);
bool frameRequestsTx(const uint8_t* frame, size_t length);
bool buildBodyFrame(const uint8_t header[kFftOffset],
                    const uint16_t fft[kFftBins],
                    uint8_t out[kBodyFrameSize]);
bool decodeBodyFrame(const uint8_t* frame, size_t length, DecodedBodyFrame& out);

}  // namespace g90
