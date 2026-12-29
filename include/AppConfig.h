#pragma once

#include <stdint.h>

namespace appcfg {

constexpr char kProductName[] = "G90 WEB HEAD";
constexpr char kCallsign[] = "SP7THC";
constexpr char kVersion[] = "0.4.19-CYD";

// UART2 on the former RGB LED pads (the LED was physically removed on this CYD).
// ESP32 receives BASE -> HEAD on GPIO4 and sends HEAD -> BASE on GPIO17.
constexpr int kUartRxPin = 4;
constexpr int kUartTxPin = 17;
constexpr uint32_t kUartBaud = 115200;

// Original Xiegu hand microphone PTT input. GPIO35 is available on the CYD P3
// connector and is input-only. It has no internal pull-up, so it must be fed
// through the 22 kOhm / 33 kOhm divider described in docs/MICROPHONE_PTT.md.
constexpr int kMicPttPin = 35;
constexpr bool kMicPttActiveLow = true;
constexpr uint32_t kMicPttDebounceMs = 20;
constexpr uint32_t kMicPttBootSettleMs = 500;
constexpr uint32_t kMicPttReleaseArmMs = 100;
constexpr uint32_t kMicPttRequestRetryMs = 100;
constexpr uint32_t kMicPttKeepAliveMs = 200;

// The stock TUNE key is held for about one second to start automatic tuning,
// then released. The BASE completes the cycle and returns to RX itself.
constexpr uint32_t kAtuKeyHoldMs = 1150;

// Alps Alpine EC11E15204A3, two-channel mechanical encoder without a switch:
// 30 detents and 15 electrical pulses per revolution. GPIO27/22/16 remain
// reserved for external I2S audio and the microSD bus remains untouched.
// GPIO0 on this board is stuck HIGH, so channel A uses the former XPT2046 IRQ
// GPIO36; touch remains polled over SPI. GPIO36 and GPIO34 are input-only and
// require external pulldowns. Common goes to 3.3 V, never to 5 V.
constexpr int kEncoderPinA = 36;
constexpr int kEncoderPinB = 34;
constexpr int8_t kEncoderDirection = 1;
constexpr int8_t kEncoderTransitionsPerDetent = 2;

constexpr uint32_t kHeadPeriodMs = 30;
constexpr uint32_t kBodyLinkTimeoutMs = 750;
constexpr uint32_t kPttDeadmanMs = 650;
constexpr uint32_t kStatusPeriodMs = 200;

constexpr char kDefaultApSsid[] = "G90-SP7THC";
constexpr char kDefaultApPassword[] = "SP7THC-G90";
constexpr bool kDefaultStaEnabled = true;
// Set these two values before the first flash on a board without existing NVS.
// Subsequent changes made from the web panel are stored in NVS.
constexpr char kDefaultStaSsid[] = "YOUR_WIFI_SSID";
constexpr char kDefaultStaPassword[] = "YOUR_WIFI_PASSWORD";
constexpr char kDefaultMdnsHost[] = "g90";
constexpr char kDefaultOtaPassword[] = "change-g90-ota";

// This build starts directly against a physically connected G90 body.
constexpr bool kDefaultDemoMode = false;

// TFT policy: 0=automatic, 1=always basic, 2=always full.
constexpr uint8_t kDefaultTftPolicy = 0;
constexpr uint8_t kDefaultBrightness = 210;
constexpr uint8_t kDefaultWaterfallLowDb = 16;
constexpr uint8_t kDefaultWaterfallHighDb = 40;

}  // namespace appcfg
