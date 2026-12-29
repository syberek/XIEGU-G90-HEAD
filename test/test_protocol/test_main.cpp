#include <G90Protocol.h>
#include <unity.h>

#include <string.h>

using namespace g90;

void setUp() {}
void tearDown() {}

namespace {

constexpr char kHead178Rx[] =
    "55aa0000680ed900000100006804000000000001587b6d00000000556804000000"
    "0000010000037d0000780801003300020a500202060000ffffffff0a01ff0fffff"
    "ffffffffffff1f00003000000000003201980000ffff0000000084deb06f";
constexpr char kHead179Rx[] =
    "55aa0000680ed900000200003503000000000001587b6d00000000553503000000"
    "0000010000037d0000780801003300020a500202060000ffffffff0a01ff0fffff"
    "ffffffffffff1f00003000000000003201980000ffff000000006f19d39c";
constexpr char kHead179Ptt[] =
    "55aa0000680ed900000200003503000000000001587b6d00000000553503000000"
    "0000018000037d0000780801003300020a500202060000ffffffff0a01ff0fffff"
    "ffffffffffff1f00003000000000003201980000ffff000000001102de1e";
constexpr char kBody181[] =
    "7600008700008101000000000000000000000000452045204520452000000000"
    "0000000000000000000000000000000003000700050003000300040003000300"
    "0300030003000200040004000400030004000400030003000300040003000300"
    "0300030003000400050003000400030005000600050002000300050004000700"
    "0400070006000500060005000500040005000300030005000500030006000500"
    "0200050004000300030006000500060007000400050004000700060007000500"
    "0500060005000500060006000400050006000500080005000500050004000600"
    "0600050008000500030007000700060006000500050007000400060007000500"
    "0500070004000700030004000400040003000500070005000200040005000600"
    "0500070003000700060005000500050004000200030005000500030005000500"
    "0300040004000400060003000300050003000600050003000700070005000600"
    "0700040004000300060008000b000800b9c27ff1";

size_t fromHex(const char* hex, uint8_t* out, size_t capacity) {
  size_t used = 0;
  while (hex[0] && hex[1] && used < capacity) {
    auto nibble = [](char c) -> uint8_t {
      if (c >= '0' && c <= '9') return static_cast<uint8_t>(c - '0');
      if (c >= 'a' && c <= 'f') return static_cast<uint8_t>(c - 'a' + 10);
      return static_cast<uint8_t>(c - 'A' + 10);
    };
    out[used++] = static_cast<uint8_t>((nibble(hex[0]) << 4) | nibble(hex[1]));
    hex += 2;
  }
  return used;
}

HeadState referenceState(FirmwareProfile profile) {
  HeadState state;
  state.volume = 2;
  state.filterHighHz = profile == FirmwareProfile::V178 ? 2725 : 2700;
  state.filterLowHz = 200;
  return state;
}

void test_crc_and_golden_178() {
  uint8_t expected[kHeadFrameSize];
  TEST_ASSERT_EQUAL_UINT(kHeadFrameSize, fromHex(kHead178Rx, expected, sizeof(expected)));
  TEST_ASSERT_EQUAL_HEX32(readLe32(expected + kHeadCrcOffset), crc32Stm32(expected, kHeadCrcOffset));
  uint8_t actual[kHeadFrameSize];
  const HeadState state = referenceState(FirmwareProfile::V178);
  TEST_ASSERT_TRUE(buildHeadFrame(FirmwareProfile::V178, state, TxRequest::Receive, actual));
  TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, actual, sizeof(actual));
}

void test_golden_179_and_181_alias() {
  uint8_t expected[kHeadFrameSize], actual[kHeadFrameSize], alias[kHeadFrameSize];
  fromHex(kHead179Rx, expected, sizeof(expected));
  const HeadState state = referenceState(FirmwareProfile::V179);
  TEST_ASSERT_TRUE(buildHeadFrame(FirmwareProfile::V179, state, TxRequest::Receive, actual));
  TEST_ASSERT_TRUE(buildHeadFrame(FirmwareProfile::V181, state, TxRequest::Receive, alias));
  TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, actual, sizeof(actual));
  TEST_ASSERT_EQUAL_UINT8_ARRAY(actual, alias, sizeof(actual));
}

void test_ptt_vector_and_firewall_bits() {
  uint8_t expected[kHeadFrameSize], actual[kHeadFrameSize];
  fromHex(kHead179Ptt, expected, sizeof(expected));
  const HeadState state = referenceState(FirmwareProfile::V179);
  TEST_ASSERT_TRUE(buildHeadFrame(FirmwareProfile::V179, state, TxRequest::Ptt, actual));
  TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, actual, sizeof(actual));
  TEST_ASSERT_TRUE(frameRequestsTx(actual, sizeof(actual)));
  TEST_ASSERT_BITS_HIGH(kPttMask, actual[kPttByte]);
  TEST_ASSERT_BITS_HIGH(kOperateMask, actual[kOperateByte]);
  TEST_ASSERT_BITS_LOW(kTuneMask, actual[kTuneByte]);
  TEST_ASSERT_BITS_LOW(kVoxMask, actual[kOperateByte]);
  actual[10] ^= 0x01;
  TEST_ASSERT_FALSE(validateHeadFrame(actual, sizeof(actual)));
}

void test_tune_request_bits() {
  uint8_t actual[kHeadFrameSize];
  const HeadState state = referenceState(FirmwareProfile::V181);
  TEST_ASSERT_TRUE(buildHeadFrame(FirmwareProfile::V181, state,
                                  TxRequest::Tune, actual));
  TEST_ASSERT_TRUE(frameRequestsTx(actual, sizeof(actual)));
  TEST_ASSERT_BITS_HIGH(kTuneMask, actual[kTuneByte]);
  TEST_ASSERT_BITS_LOW(kPttMask, actual[kPttByte]);
  TEST_ASSERT_BITS_LOW(kVoxMask, actual[kOperateByte]);
}

void test_tuner_path_is_independent_from_tx_and_tuning() {
  uint8_t actual[kHeadFrameSize];
  HeadState state = referenceState(FirmwareProfile::V181);
  state.tunerEnabled = true;
  TEST_ASSERT_TRUE(buildHeadFrame(FirmwareProfile::V181, state,
                                  TxRequest::Receive, actual));
  TEST_ASSERT_BITS_HIGH(kTunerEnableMask, actual[kTunerEnableByte]);
  TEST_ASSERT_BITS_LOW(kPttMask, actual[kPttByte]);
  TEST_ASSERT_BITS_LOW(kTuneMask, actual[kTuneByte]);
  TEST_ASSERT_FALSE(frameRequestsTx(actual, sizeof(actual)));

  TEST_ASSERT_TRUE(buildHeadFrame(FirmwareProfile::V181, state,
                                  TxRequest::Ptt, actual));
  TEST_ASSERT_BITS_HIGH(kTunerEnableMask, actual[kTunerEnableByte]);
  TEST_ASSERT_BITS_HIGH(kPttMask, actual[kPttByte]);
  TEST_ASSERT_BITS_LOW(kTuneMask, actual[kTuneByte]);
}

void test_swr_sweep_head_frame() {
  uint8_t actual[kHeadFrameSize];
  HeadState state = referenceState(FirmwareProfile::V181);
  state.modeA = RadioMode::AM;
  state.filterLowHz = 650;
  state.filterHighHz = 4800;
  state.rfPower = 5;
  state.swrThresholdRaw = 0;
  state.tunerEnabled = true;
  TEST_ASSERT_TRUE(buildHeadFrame(FirmwareProfile::V181, state,
                                  TxRequest::Ptt, actual));
  TEST_ASSERT_EQUAL_UINT8(6, actual[9]);
  TEST_ASSERT_EQUAL_UINT8(95, actual[12]);
  TEST_ASSERT_EQUAL_UINT8(12, actual[13]);
  TEST_ASSERT_EQUAL_UINT8(5, actual[44]);
  TEST_ASSERT_EQUAL_UINT8(0, actual[82] & 0x0F);
  TEST_ASSERT_BITS_HIGH(kTunerEnableMask, actual[kTunerEnableByte]);
  TEST_ASSERT_BITS_HIGH(kPttMask, actual[kPttByte]);
  TEST_ASSERT_BITS_LOW(kTuneMask, actual[kTuneByte]);
  TEST_ASSERT_BITS_LOW(kVoxMask, actual[kOperateByte]);
  TEST_ASSERT_TRUE(validateHeadFrame(actual, sizeof(actual)));
}

void test_nb_and_compressor_bits_are_independent() {
  uint8_t actual[kHeadFrameSize];
  HeadState state = referenceState(FirmwareProfile::V181);

  state.noiseBlankerEnabled = true;
  TEST_ASSERT_TRUE(buildHeadFrame(FirmwareProfile::V181, state,
                                  TxRequest::Receive, actual));
  TEST_ASSERT_BITS_HIGH(kNoiseBlankerMask, actual[kNoiseBlankerByte]);
  TEST_ASSERT_BITS_LOW(kCompressorMask, actual[kCompressorByte]);
  TEST_ASSERT_BITS_LOW(kPttMask, actual[kPttByte]);
  TEST_ASSERT_FALSE(frameRequestsTx(actual, sizeof(actual)));

  state.noiseBlankerEnabled = false;
  state.compressorEnabled = true;
  TEST_ASSERT_TRUE(buildHeadFrame(FirmwareProfile::V181, state,
                                  TxRequest::Receive, actual));
  TEST_ASSERT_BITS_LOW(kNoiseBlankerMask, actual[kNoiseBlankerByte]);
  TEST_ASSERT_BITS_HIGH(kCompressorMask, actual[kCompressorByte]);
  TEST_ASSERT_BITS_LOW(kTunerEnableMask, actual[kTunerEnableByte]);

  state.noiseBlankerEnabled = true;
  state.tunerEnabled = true;
  TEST_ASSERT_TRUE(buildHeadFrame(FirmwareProfile::V181, state,
                                  TxRequest::Ptt, actual));
  TEST_ASSERT_BITS_HIGH(kNoiseBlankerMask, actual[kNoiseBlankerByte]);
  TEST_ASSERT_BITS_HIGH(kCompressorMask, actual[kCompressorByte]);
  TEST_ASSERT_BITS_HIGH(kTunerEnableMask, actual[kTunerEnableByte]);
  TEST_ASSERT_BITS_HIGH(kPttMask, actual[kPttByte]);
  TEST_ASSERT_BITS_LOW(kTuneMask, actual[kTuneByte]);
  TEST_ASSERT_TRUE(validateHeadFrame(actual, sizeof(actual)));
}

void test_main_screen_state_bits_are_independent() {
  uint8_t actual[kHeadFrameSize];
  HeadState state = referenceState(FirmwareProfile::V181);
  state.splitEnabled = true;
  state.panelLocked = true;
  state.activeVfoB = true;
  TEST_ASSERT_TRUE(buildHeadFrame(FirmwareProfile::V181, state,
                                  TxRequest::Receive, actual));
  TEST_ASSERT_BITS_HIGH(kSplitMask, actual[kSplitByte]);
  TEST_ASSERT_BITS_HIGH(kPanelLockMask, actual[kPanelLockByte]);
  TEST_ASSERT_BITS_HIGH(kActiveVfoBMask, actual[kActiveVfoByte]);
  TEST_ASSERT_BITS_LOW(kPttMask, actual[kPttByte]);
  TEST_ASSERT_BITS_LOW(kTuneMask, actual[kTuneByte]);
  TEST_ASSERT_FALSE(frameRequestsTx(actual, sizeof(actual)));
  TEST_ASSERT_TRUE(validateHeadFrame(actual, sizeof(actual)));
}

void test_extended_stock_controls_are_packed_without_tx() {
  uint8_t actual[kHeadFrameSize];
  HeadState state = referenceState(FirmwareProfile::V181);
  state.rfGain = 73;
  state.beepEnabled = false;
  state.nbLevel = 7;
  state.nbWidth = 9;
  state.ritHz = -50;
  state.swrThresholdRaw = 4;
  state.cwWpm = 25;
  state.cwQskEnabled = false;
  state.cwQskTimeRaw = 5;
  state.cwRatioRaw = 5;
  state.cwModeB = true;
  state.cwKeyerMode = 2;
  state.auxOutVolume = 12;
  state.auxInVolume = 3;
  state.cwDisplayEnabled = true;

  TEST_ASSERT_TRUE(buildHeadFrame(FirmwareProfile::V181, state,
                                  TxRequest::Receive, actual));
  TEST_ASSERT_EQUAL_HEX8(0x48, actual[42]);
  TEST_ASSERT_EQUAL_HEX8(0x02, actual[43]);
  TEST_ASSERT_BITS_HIGH(kCwDisplayMask, actual[kOperateByte]);
  TEST_ASSERT_EQUAL_HEX8(0x79, actual[46]);
  TEST_ASSERT_EQUAL_UINT8(25, actual[60]);
  TEST_ASSERT_EQUAL_HEX8(0x56, actual[61]);
  TEST_ASSERT_EQUAL_HEX8(0x04, actual[82]);
  TEST_ASSERT_EQUAL_HEX8(0xC3, actual[83]);
  TEST_ASSERT_EQUAL_HEX8(0xCE, actual[84]);
  TEST_ASSERT_EQUAL_HEX8(0x03, actual[85]);
  TEST_ASSERT_BITS_LOW(kPttMask, actual[kPttByte]);
  TEST_ASSERT_BITS_LOW(kTuneMask, actual[kTuneByte]);
  TEST_ASSERT_BITS_LOW(kVoxMask, actual[kOperateByte]);
  TEST_ASSERT_FALSE(frameRequestsTx(actual, sizeof(actual)));
  TEST_ASSERT_TRUE(validateHeadFrame(actual, sizeof(actual)));
}

void test_profiles_modes_and_filters() {
  uint8_t value = 0, high = 0, low = 0;
  TEST_ASSERT_TRUE(modeWireValue(FirmwareProfile::V178, RadioMode::USB, value));
  TEST_ASSERT_EQUAL_UINT8(1, value);
  TEST_ASSERT_TRUE(modeWireValue(FirmwareProfile::V181, RadioMode::USB, value));
  TEST_ASSERT_EQUAL_UINT8(2, value);
  TEST_ASSERT_FALSE(modeWireValue(FirmwareProfile::V178, RadioMode::UD, value));
  encodeFilter(FirmwareProfile::V178, 2725, 200, high, low);
  TEST_ASSERT_EQUAL_UINT8(104, high);
  TEST_ASSERT_EQUAL_UINT8(4, low);
  encodeFilter(FirmwareProfile::V179, 2700, 200, high, low);
  TEST_ASSERT_EQUAL_UINT8(53, high);
  TEST_ASSERT_EQUAL_UINT8(3, low);
}

void test_body_fixture_decode() {
  uint8_t frame[kBodyFrameSize];
  TEST_ASSERT_EQUAL_UINT(kBodyFrameSize, fromHex(kBody181, frame, sizeof(frame)));
  DecodedBodyFrame body;
  TEST_ASSERT_TRUE(decodeBodyFrame(frame, sizeof(frame), body));
  TEST_ASSERT_TRUE(body.crcOk);
  TEST_ASSERT_EQUAL_UINT8(0x87, body.status.voltageRaw);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 13.5f, body.status.voltageV());
  TEST_ASSERT_EQUAL_UINT8(0x81, body.status.fwMinor);
  TEST_ASSERT_EQUAL_UINT8(0x01, body.status.fwMajor);
  TEST_ASSERT_EQUAL_UINT16(3, body.fft[0]);
  frame[200] ^= 0x40;
  TEST_ASSERT_FALSE(decodeBodyFrame(frame, sizeof(frame), body));
}

void test_body_roundtrip() {
  uint8_t header[kFftOffset]{};
  uint16_t fft[kFftBins]{};
  header[0] = static_cast<uint8_t>(-71);
  header[1] = 123;
  header[3] = 132;
  header[6] = 0x81;
  header[7] = 1;
  memcpy(header + 20, "CQ SP7THC", 9);
  for (size_t i = 0; i < kFftBins; ++i) fft[i] = static_cast<uint16_t>(i * 3);
  uint8_t frame[kBodyFrameSize];
  TEST_ASSERT_TRUE(buildBodyFrame(header, fft, frame));
  DecodedBodyFrame decoded;
  TEST_ASSERT_TRUE(decodeBodyFrame(frame, sizeof(frame), decoded));
  TEST_ASSERT_EQUAL_INT16(-71, decoded.status.sMeter);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 12.3f, decoded.status.powerW());
  TEST_ASSERT_EQUAL_UINT16(477, decoded.fft[159]);
  TEST_ASSERT_EQUAL_STRING("CQ SP7THC", decoded.status.cwText);

  // Live G90 quiet-floor sample: the wire value is unsigned with a -256 dB
  // offset and must not wrap to a positive number.
  header[0] = 121;
  TEST_ASSERT_TRUE(buildBodyFrame(header, fft, frame));
  TEST_ASSERT_TRUE(decodeBodyFrame(frame, sizeof(frame), decoded));
  TEST_ASSERT_EQUAL_INT16(-135, decoded.status.sMeter);
}

void test_stream_resynchronization() {
  uint8_t frame[kBodyFrameSize];
  fromHex(kBody181, frame, sizeof(frame));
  const uint8_t noise[] = {0x55, 0xAA, 0x00, 0x13, 0x37, 0x99, 0x01};
  BodyFrameSynchronizer sync;
  DecodedBodyFrame body;
  bool gotFrame = false;
  for (uint8_t b : noise) sync.push(b, body);
  for (uint8_t b : frame) {
    const SyncResult result = sync.push(b, body);
    gotFrame |= result.frameReady;
  }
  TEST_ASSERT_TRUE(gotFrame);
  TEST_ASSERT_EQUAL_UINT32(1, sync.badFrames());
  TEST_ASSERT_EQUAL_UINT32(sizeof(noise), sync.droppedBytes());
  TEST_ASSERT_TRUE(body.crcOk);
}

}  // namespace

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_crc_and_golden_178);
  RUN_TEST(test_golden_179_and_181_alias);
  RUN_TEST(test_ptt_vector_and_firewall_bits);
  RUN_TEST(test_tune_request_bits);
  RUN_TEST(test_tuner_path_is_independent_from_tx_and_tuning);
  RUN_TEST(test_swr_sweep_head_frame);
  RUN_TEST(test_nb_and_compressor_bits_are_independent);
  RUN_TEST(test_main_screen_state_bits_are_independent);
  RUN_TEST(test_extended_stock_controls_are_packed_without_tx);
  RUN_TEST(test_profiles_modes_and_filters);
  RUN_TEST(test_body_fixture_decode);
  RUN_TEST(test_body_roundtrip);
  RUN_TEST(test_stream_resynchronization);
  return UNITY_END();
}
