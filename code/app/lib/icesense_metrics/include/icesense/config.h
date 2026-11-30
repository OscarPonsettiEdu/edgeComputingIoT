#pragma once

namespace icesense {

constexpr int kFs = 500;
constexpr float kFsF = 500.f;

// Measured on the still stretch of session 1-2. Replaced once a still window is seen.
constexpr float kBiasX = -13.2f;
constexpr float kBiasY = -12.2f;
constexpr float kBiasZ = -15.0f;

constexpr float kActiveStdA = 0.05f;
// Mean |w| under which a 2 s window may update the gyro bias. Kept wide on
// purpose: a wrong starting bias must not stop the board from learning it.
constexpr float kBiasMeanW = 50.f;
// Mean |w| under which a quiet window counts as still. Standing on the ice
// stays at 3-8 dps; the slow glide between pushes and toe stops in session
// 3-4-5 turns at 14-50 dps and was counted as a pause. On the 11 logs the
// pauses do not change from 8 to 15 dps: below 8 a still stretch loses its
// first window, above 15 slow glides in session 7 and session 2 come back.
// 11 is the middle. A window that just updated the bias counts as still
// whatever its |w|.
constexpr float kStillMeanW = 11.f;
constexpr int kWindowN = 2 * kFs;
constexpr int kStillWindows = 5;  // 10 s
// A still window moves the gyro bias only if no axis moves more than this.
// Standing on the ice stays at 2-6 dps. Slow glides and turns that pass the
// |a| and |w| test reach 10-50 dps and dragged the bias by up to 24 dps.
constexpr float kBiasStdDps = 6.f;

// Strides from the blade contact. A stride is one cycle of the instrumented
// skate: on the ice, push, lifted, set down again. The other skate is not
// seen. |a| above 50 Hz rattles while the blade slides on the ice and stays
// near 0 with the skate in the air or standing.
constexpr float kContactAlpha = 0.05f;  // one-pole on |hp|, about 4 Hz
constexpr float kContactOnG = 0.35f;
constexpr float kContactOffG = 0.11f;
constexpr int kContactLiftN = kFs / 5;  // 200 ms under kContactOffG: lifted
// Shorter contacts are steps, toe stops and taps.
constexpr int kStrokeMinContact = kFs / 2;  // 500 ms
// Longer airs are a spin on the other foot, or standing still.
constexpr int kStrokeMaxAir = 5 * kFs / 2;  // 2.5 s
// The skate swings in the air between two strides: peak |w| 141-785 dps in log
// 3-4-5. Standing still after a glide also silences the blade, at 93 dps.
constexpr float kStrokeAirW = 120.f;
// The set-down waits this long for a jump landing before the stride counts.
constexpr int kStrokeConfirm = kFs / 4;  // 250 ms
constexpr int kStrideDistance = kFs / 4;  // 250 ms
// Strides per bucket over the training, for the cadence chart. 180 buckets of
// 10 s hold 30 min; then pairs merge and the bucket doubles, so a longer
// training still fits at a coarser step.
constexpr int kCadenceN = 10 * kFs;
constexpr int kMaxCadence = 180;

constexpr float kSpinOffDps = 360.f;
// A run that already qualified as a spin ends below this lower rate. Sit spins
// slow down to 280-350 dps before the exit. On 21 spins from the recaps the
// duration error drops from 0.72 to 0.45 s; the spin count stays right from
// 240 to 360 and 290 is the middle of the 280-300 optimum.
constexpr float kSpinStayDps = 290.f;
// Sit spins and slow, travelling upright spins turn at 400-500 dps: the failed
// sit spin of session 3 log 6, the 3-turn spin at 0:39 of session 1 (about
// 430 dps). Sessions 1 and 3 stay right from 390 to 445; 415 is the middle.
constexpr float kSpinOnDps = 415.f;
constexpr int kSpinOnN = kFs;          // 1.0 s
constexpr int kSpinOffN = 3 * kFs / 10;  // 0.3 s
constexpr int kSpinSmoothN = kFs / 5;  // 0.2 s
// Spin turns add up in 1 s blocks, about one turn each. On ten spins with
// counted turns (sessions 1, 2, 3) the mean error drops from 1.2 to 0.55 turns
// against one rotation vector over the whole spin.
constexpr int kSpinBlockN = kFs;
// Spin type. The sensor skate is the free foot in a spin. Mean cos of the
// skate tilt (gravity against the learnt up) during the spin: 0.71-0.88 on 7
// sit spins, 0.30-0.67 on 13 of 14 upright spins (the 14th, a 2 s travelling
// spin of session 1, reads 0.81). 0.69 is the middle.
constexpr float kSitUpCos = 0.69f;
// A wide upright spin, free foot held out level, also reads as sit by that
// tilt, because the centripetal |a| of the free foot leans the measured
// gravity. The rotation is not fooled: the cos between |w| and the skate up
// (mean of the calm samples before the spin), sample by sample where |w| is
// above kWideMinW, averaged over the core of the spin (20-80 %), reads
// 0.86 on the two wide spins of TestSession2 session 6 and at most 0.69 on
// every sit spin of the 17 logs. A spin read as sit turns upright above
// kWideCos; the result is the same anywhere from 0.72 to 0.84. The wide spin of
// session 1 at 0:39 reads 0.71 and stays sit.
constexpr float kWideCos = 0.78f;
constexpr float kWideMinW = 300.f;
constexpr int kMaxSpinBlocks = 32;

constexpr float kJumpG = 6.f;
// A landing is an impact: the 50 Hz high-pass of |a| jumps by several g.
// Real landings reach 2.4-18 g. The centripetal |a| of a spin also crosses
// 6 g, but smoothly, at 0.01-0.03 g of high-pass.
constexpr float kImpactSharpG = 1.f;
constexpr int kImpactSharpN = 10;  // 20 ms before the peak
constexpr int kJumpDistance = kFs / 20;  // 50 ms
// Rotation in the 0.8 s before the landing. A single (loop, toe loop) turns
// at least 370 deg there; a waltz is half a turn and a bad takeoff loses more
// (229 deg, session 1 at 0:18). Strokes, where the free foot is lifted and set
// down, reach 248 deg with a short airtime but stay under 175 deg when the
// foot is up as long as in a case B jump. So case B landings get a lower floor.
// Both floors sit in the middle of the range where sessions 1, 2 and 3 stay
// right: 280-365 deg for A, 185-225 deg for B.
constexpr float kJumpAngleMin = 320.f;
constexpr float kJumpAngleMinB = 200.f;
constexpr float kJumpAngleMax = 500.f;
constexpr int kJumpAngleN = 4 * kFs / 5;  // 0.8 s
// Impacts closer than this are one jump. The strongest one is the landing:
// takeoff hits and the run-out stay below it.
constexpr int kJumpCluster = 3 * kFs / 2;  // 1.5 s
// Except a combination: a landing whose own flight started after the previous
// landing, with the blade back on the ice in between. In session 2 the second
// and third jumps take off 0.77-0.81 s after the previous landing.
constexpr int kComboIceN = 3 * kFs / 10;  // 0.3 s
constexpr int kJumpDelay = 5 * kFs / 2;    // 2.5 s, landing window
constexpr float kSpinExcludePre = 0.5f;
// After a spin the skater needs strokes before a jump. Putting the free foot
// down while leaving a spin is not a jump; seen up to 3.1 s after the spin end.
constexpr float kSpinExcludePost = 4.f;
// Except a case A landing (loop, toe loop) once its 0.8 s of rotation lie after
// the spin: the toe loop right out of a spin of TestSession2 session 6 landed
// 1.2 s after the spin end; the hop out of a spin of session 2, 0.25 s after.
constexpr int kSpinPostGap = kJumpAngleN;

constexpr float kLandPeakG = 3.f;
constexpr float kTakeContactG = 0.5f;
constexpr int kTakeLook = kFs;  // 1.0 s before landing
constexpr int kTakeGap = 3 * kFs / 25;  // 120 ms, a blade hit must reach the rotation
constexpr int kTakeSmooth = kFs / 20;   // 50 ms, a short gyro spike is not the jump peak
constexpr int kAirLook = 7 * kFs / 5;   // 1.4 s, longest skate airtime searched
// Case A: the instrumented skate left the ice last, so its airtime is the
// flight. Single jumps fly under 0.6 s. Longer airtime means the skate was
// already in the air before the takeoff (waltz, salchow): case B, 0.8-1.4 s.
constexpr int kAirMaxA = 13 * kFs / 20;  // 0.65 s
// Toe loop: the instrumented skate leaves the ice first and the toe pick of the
// other skate leaves last, so the skate airtime is longer than the flight:
// 0.37-0.49 s against 0.18-0.26 s on a loop. 0.31 s is the middle.
constexpr int kToeAirN = 31 * kFs / 100;
// |w| peaks as the skate leaves and dips when the pick lets go. The peak is
// searched up to kToePeakN after the blade's last contact, the dip up to
// kToeValleyN after the peak.
constexpr int kToePeakN = 3 * kFs / 20;  // 0.15 s
// Case B type. A waltz is half a turn in the air, a salchow a full one. The
// rotation in the 0.8 s before the landing reads 227-305 deg on 18 waltzes
// and 348-370 deg on 7 salchows (sessions 1, 2, 3). 326 is the middle.
constexpr float kSalchowDeg = 326.f;
constexpr int kToeValleyN = kFs / 5;     // 0.2 s
// A step onto the sensor skate is not a waltz. In a jump the whole body flies,
// so the free skate feels its own swing and rotation only: the 50 ms mean of
// |a| drops to 0.34-1.27 g in the 0.6 s before every real waltz of the 17
// logs. A step leaves the body on the other foot: 1.38-2.05 g on the ten
// foot changes of TestSession2 session 5, which also turn slowly, under
// 345 dps against 373-454 dps on most waltzes. The rule asks for both; the
// result does not change for an |a| floor anywhere from 1.29 to 1.37 g.
constexpr float kStepMinA = 1.33f;
constexpr float kStepMaxW = 360.f;
constexpr int kStepLook = 3 * kFs / 5;  // 0.6 s before the landing
constexpr int kStepMeanN = kFs / 20;    // 50 ms
// No airtime, no jump: the skate must leave the ice before it lands. The
// shortest real jump of session 3 has 0.22 s; putting a foot down after a
// spin or a turn has 0.03 s.
constexpr float kAirMinS = 0.15f;
constexpr float kFlightMinS = 0.1f;
constexpr float kFlightMaxS = 0.65f;
constexpr int kHist = 6 * kFs;  // 6 s, covers takeoff lookback plus the landing window

// Falls: after the impact the skate lies on its side. The tilt is the angle
// between gravity now (1 Hz low-pass) and the skate up direction, learnt on
// calm samples. A landing keeps the skate on the blade.
constexpr float kLpAlpha = 0.0125f;        // about 1 Hz at 500 Hz
constexpr float kUpCalmLo = 0.8f;
constexpr float kUpCalmHi = 1.2f;
constexpr float kUpCalmW = 100.f;
constexpr int kUpWarmN = 2 * kFs;          // 2 s of calm samples before the tilt counts
constexpr float kUpBeta = 1.f / (15.f * kFsF);  // 15 s time constant
constexpr float kFallTiltCos = 0.574f;     // 55 degrees
constexpr int kFallFrom = kFs / 2;         // 0.5 s after the impact
constexpr int kFallTo = 2 * kFs;           // 2.0 s after the impact
constexpr float kFallFraction = 0.6f;
// Any sharp impact this strong goes to the fall check, also next to a spin and
// without the rotation of a jump: falls out of a spin, or out of a jump that
// went wrong, do not pass the jump filters. One fall per kFallGap.
constexpr float kFallImpactG = 10.f;
constexpr int kFallGap = 3 * kFs;

constexpr float kGravity = 9.81f;

// Events wait here until the firmware takes them, after every sample. The
// totals never stop: the list of events lives in flash, not in the report.
constexpr int kOutbox = 16;
// Spins a pending jump can still fall next to: a jump waits at most a few
// seconds, so only the last spins matter.
constexpr int kRecentSpins = 4;
// Impacts waiting for their landing window (2.5 s), longer while a rotation
// that may become a spin covers them. A few at a time on the logs; 32 leaves
// room for many separate jumps inside one long rotation.
constexpr int kMaxPending = 32;

}  // namespace icesense
