#pragma once

namespace icesense {

constexpr int kFs = 500;
constexpr float kFsF = 500.f;

// Measured on the still stretch of session 1-2. Replaced once a still window is seen.
constexpr float kBiasX = -13.2f;
constexpr float kBiasY = -12.2f;
constexpr float kBiasZ = -15.0f;

constexpr float kActiveStdA = 0.05f;
constexpr float kActiveMeanW = 50.f;
constexpr int kWindowN = 2 * kFs;
constexpr int kStillWindows = 5;  // 10 s

constexpr float kPushProminence = 2.5f;
constexpr int kPushDistance = kFs / 4;  // 250 ms

constexpr float kSpinOffDps = 360.f;
constexpr float kSpinOnDps = 500.f;
constexpr int kSpinOnN = kFs;          // 1.0 s
constexpr int kSpinOffN = 3 * kFs / 10;  // 0.3 s
constexpr int kSpinSmoothN = kFs / 5;  // 0.2 s

constexpr float kJumpG = 6.f;
constexpr int kJumpDistance = kFs / 20;  // 50 ms
constexpr float kJumpAngleMin = 250.f;
constexpr float kJumpAngleMax = 500.f;
constexpr int kJumpAngleN = 4 * kFs / 5;  // 0.8 s
constexpr int kJumpCluster = 3 * kFs / 2;  // 1.5 s
constexpr int kJumpReplace = kFs / 2;      // 0.5 s
constexpr int kJumpDelay = 5 * kFs / 2;    // 2.5 s, landing window
constexpr float kSpinExcludePre = 0.5f;
constexpr float kSpinExcludePost = 1.5f;

constexpr int kLandStart = 2 * kFs / 5;  // 0.4 s, the landing shock is over
constexpr int kLandEnd = kFs;            // 1.0 s, before the exit strokes
constexpr int kLandPeakDistance = kFs / 10;
constexpr float kLandPeakG = 3.f;
constexpr float kTakeContactG = 0.5f;
constexpr int kTakeLook = kFs;  // 1.0 s before landing
constexpr int kTakeGap = 3 * kFs / 25;  // 120 ms, a blade hit must reach the rotation
constexpr int kTakeSmooth = kFs / 20;   // 50 ms, a short gyro spike is not the jump peak
constexpr int kHist = 6 * kFs;  // 6 s, covers takeoff lookback plus the landing window

constexpr float kChatterMaxW = 100.f;
constexpr int kChatterN = kFs / 2;
constexpr int kChatterGap = kFs;  // no push in the previous 1 s
constexpr int kChatterBins = 32;
constexpr float kChatterBinWidth = 0.05f;  // 0 to 1.6 g

constexpr float kGravity = 9.81f;

constexpr int kMaxPauses = 16;
constexpr int kMaxSpins = 16;
constexpr int kMaxJumps = 32;
constexpr int kMaxPending = 8;

}  // namespace icesense
