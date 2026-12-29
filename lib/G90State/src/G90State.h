#pragma once

#include <Arduino.h>
#include <G90Protocol.h>

namespace g90app {

struct RuntimeSnapshot {
  g90::HeadState head{};
  g90::BodyStatus body{};
  uint16_t fft[g90::kFftBins]{};
  g90::FirmwareProfile profile = g90::FirmwareProfile::V181;
  bool demoMode = true;
  bool baseConnected = false;
  bool ptt = false;
  bool tune = false;
  uint32_t lastBodyMs = 0;
  uint32_t fftSequence = 0;
  uint32_t headFrames = 0;
  uint32_t bodyFramesOk = 0;
  uint32_t bodyFramesBad = 0;
  uint32_t resyncDrops = 0;
  char warning[128]{};
};

class G90State {
 public:
  G90State();

  RuntimeSnapshot snapshot(uint32_t nowMs) const;
  g90::HeadState headSnapshot() const;
  void restoreHeadState(const g90::HeadState& head);

  void setProfile(g90::FirmwareProfile profile);
  void setDemoMode(bool enabled);
  void setFrequency(uint32_t hz);
  void setFrequencyA(uint32_t hz);
  void setFrequencyB(uint32_t hz);
  bool setMode(g90::RadioMode mode);
  bool setModeA(g90::RadioMode mode);
  bool setModeB(g90::RadioMode mode);
  bool setFftScale(uint8_t value);
  void setFilter(uint16_t lowHz, uint16_t highHz);
  void setVolume(uint8_t value);
  void setRfPower(uint8_t value);
  void setSwrThresholdRaw(uint8_t value);
  void setMicGain(uint8_t value);
  void setRfGain(uint8_t value);
  void setAttMode(uint8_t value);
  void setAgc(uint8_t value);
  void setSql(uint8_t value);
  void setNoiseBlankerLevel(uint8_t value);
  void setNoiseBlankerWidth(uint8_t value);
  void setRitHz(int16_t value);
  void setSwrThreshold(uint8_t value);
  void setCwWpm(uint8_t value);
  void setCwQskEnabled(bool enabled);
  void setCwQskTimeRaw(uint8_t value);
  void setCwRatioRaw(uint8_t value);
  void setCwKeyerMode(uint8_t value);
  void setCwModeB(bool enabled);
  void setCwDisplayEnabled(bool enabled);
  void setBeepEnabled(bool enabled);
  void setAuxInVolume(uint8_t value);
  void setAuxOutVolume(uint8_t value);
  void setTunerEnabled(bool enabled);
  void setNoiseBlankerEnabled(bool enabled);
  void setCompressorEnabled(bool enabled);
  void setSplitEnabled(bool enabled);
  void setPanelLocked(bool enabled);
  void setActiveVfoB(bool enabled);

  void updateBody(const g90::DecodedBodyFrame& body, uint32_t nowMs);
  void countHeadFrame();
  void countBadBody();
  void countResyncDrop(uint32_t droppedBytes = 1);

  bool setPtt(bool enabled, uint32_t nowMs);
  bool setTune(bool enabled, uint32_t nowMs);
  void forceRx(const char* reason);
  void pttKeepAlive(uint32_t nowMs);
  void enforceSafety(uint32_t nowMs, uint32_t pttDeadmanMs,
                     uint32_t linkTimeoutMs);
  void setWarning(const char* warning);

 private:
  mutable portMUX_TYPE mux_ = portMUX_INITIALIZER_UNLOCKED;
  RuntimeSnapshot state_{};
  uint32_t lastPttKeepAliveMs_ = 0;
};

}  // namespace g90app
