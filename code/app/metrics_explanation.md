# How IceSense measures skating

One IMU on the **left** skate, sampled at 500 Hz ($\Delta t = 2$ ms). From it the board computes every metric live, with no video and no second sensor. Everything rests on three physical facts:

| Fact | Signal | Tells |
| --- | --- | --- |
| A blade sliding on ice rattles; a blade in the air is silent | vibration of $\lvert a\rvert$ above 50 Hz | on the ice or in the air |
| At rest the accelerometer measures only gravity | $\vec a$ low-passed at 1 Hz | how the skate is tilted |
| The gyroscope measures rotation | $\lvert\omega\rvert$ and its integral | spins, jumps, still or moving |

All figures come from the real logs (`tools/readme_figures.py`, same filters as the engine). Every threshold sits in the middle of the range where all 17 annotated logs stay right.

## Contents

1. [The signals](#1-the-signals)
2. [Activity and pauses](#2-activity-and-pauses)
3. [Strides](#3-strides)
4. [Spins](#4-spins)
5. [Jumps](#5-jumps)
6. [Falls](#6-falls)
7. [Toe taps](#7-toe-taps)
8. [Accuracy](#8-accuracy)

## 1. The signals

| Symbol | What | Formula |
| --- | --- | --- |
| $\lvert a\rvert$ | acceleration magnitude, g | $\sqrt{a_x^2+a_y^2+a_z^2}$ |
| $\lvert\omega\rvert$ | rotation rate, °/s | $\lVert\vec\omega-\vec b\rVert$, with the gyro bias $\vec b$ relearnt whenever the skate stands still |
| $e$ | blade vibration envelope, g | $e[n] = e[n-1] + 0.05\ \big(\lvert \mathrm{HP}_{50\ \mathrm{Hz}}(\lvert a\rvert)[n]\rvert - e[n-1]\big)$ |
| $\cos\theta$ | tilt of the skate | $\hat g\cdot\hat u$: gravity now against the skate's usual "up" |
| $\theta$ | angle turned | $\lVert\sum\vec\omega\ \Delta t\rVert$, turns $N = \theta/360^\circ$ |

Using magnitudes and angles between vectors makes every rule independent of how the box sits on the skate.

**Example: one loop jump.** The three signals tell the whole story:

![Jump anatomy](figures/jump-anatomy.png)

- **Top:** $e$ drops to 0 for 0.22 s, so the skate is in the air.
- **Middle:** the body turns 413° in the 0.8 s before the landing.
- **Bottom:** the landing is a 23 g impact.

## 2. Activity and pauses

**Idea:** standing still means no impacts and no rotation. Gliding is smooth too, but the skate still turns.

$$
\text{2 s window is still} \iff \sigma\big(\lvert a\rvert\big) < 0.05\ \mathrm g \ \land\ \overline{\lvert\omega\rvert} < 11\ ^\circ/\mathrm s \qquad \text{pause} = 5\ \text{still windows in a row (10 s)}
$$

![Activity](figures/activity.png)

**Example:** standing reads 3–8 °/s, gliding 14–50 °/s, so 11 °/s separates them. In this log the still step of the checklist (38–54 s) is the grey run.

## 3. Strides

**Idea:** a stride is one cycle of the left skate: on the ice, push, lifted, set down. The blade envelope shows each phase.

```mermaid
stateDiagram-v2
  direction LR
  [*] --> OnIce: e ≥ 0.35 g
  OnIce --> InAir: e < 0.11 g for 0.2 s
  InAir --> OnIce: set-down
  note right of InAir
    stride if contact ≥ 0.5 s,
    air ≤ 2.5 s, leg swinging
  end note
```

![Strides](figures/strides.png)

$$
\text{cadence} = \frac{60\cdot\text{strides}}{T_{\text{active}}}\ \ [\text{strides/min}]
$$

**Example:** 5 strides in 14 s here, 28 strides in the whole 116 s log. Shorter contacts are steps or toe stops; longer airs are a spin on the other foot. The right skate leaves no trace, so these are the strides of one foot.

## 4. Spins

**Idea:** a spin is a fast rotation held for more than a second.

| Phase | Rule ($\bar\omega$ = mean $\lvert\omega\rvert$ over 0.2 s) |
| --- | --- |
| start | $\bar\omega > 360$ °/s |
| confirmed | $\bar\omega > 415$ °/s for 1 s |
| end | $\bar\omega < 290$ °/s for 0.3 s |

$$
N = \frac{1}{360^\circ}\sum_{k}\Big\lVert\sum_{n\in B_k}\vec\omega[n]\ \Delta t\Big\rVert \quad (B_k\ \text{= 1 s blocks, they follow the drifting axis}) \qquad \text{rpm} = \frac{60\ N}{T}
$$

**Upright or sit:** the sensor skate is the free foot. In a sit spin it is held level, in an upright spin it hangs tilted.

$$
\overline{\cos\theta} \ge 0.69 \Rightarrow \text{sit} \qquad \overline{\cos\theta} < 0.69 \Rightarrow \text{upright}
$$

![Spins](figures/spins.png)

**Example:** the upright spin lasts 5.0 s, about 7.6 turns (≈ 90 rpm), with mean $\cos\theta = 0.54$. The sit spin lasts 7.0 s, about 8 turns, with mean $\cos\theta = 0.73$.

**Exception: a wide upright spin.** The free foot is held out level, and the centripetal acceleration leans the measured gravity: $a_c=\omega^2 r$, with 500 °/s and $r = 0.5$ m giving about 3.9 g. The rotation axis tells it apart: if the mean of $\hat\omega\cdot\hat u$ is above 0.78, the body turns around the skate's up direction, so the spin is upright.

## 5. Jumps

**Idea:** a jump is found at its **landing**, a sharp impact, and checked backwards: was the skate in the air, and did the body turn?

```mermaid
flowchart TD
  I["landing impact > 6 g"] --> A{"skate in the air ≥ 0.15 s<br/>and body turned enough?"}
  A -->|no| X["not a jump"]
  A -->|yes| C{"skate airtime"}
  C -->|"≤ 0.65 s<br/>case A"| CA{"> 0.31 s?"}
  CA -->|no| LO["loop"]
  CA -->|yes| TL["toe loop"]
  C -->|"0.8–1.4 s<br/>case B"| CB{"θ₀.₈ ≥ 326°?"}
  CB -->|no| WA["waltz"]
  CB -->|yes| SA["salchow"]
```

- **Case A**: the left skate leaves the ice last, so its airtime is the flight. On a toe loop the airtime is longer, because the left skate leaves first and the right toe pick leaves last.
- **Case B**: the left skate was already in the air before a takeoff from the right foot. A waltz turns half a turn, a salchow a full turn, measured as $\theta_{0.8}=\sum\lvert\omega\rvert\ \Delta t$ over the 0.8 s before the landing.

![Jump types](figures/jump-types.png)

**Example (figure above):**

| Jump | Skate airtime | $\theta_{0.8}$ | Result |
| --- | --- | --- | --- |
| loop | 0.22 s | 399° | case A, ≤ 0.31 s → loop |
| toe loop | 0.49 s | 370° | case A, > 0.31 s → toe loop |
| waltz | 0.82 s | 275° | case B, < 326° → waltz |
| salchow | 1.40 s | 351° | case B, ≥ 326° → salchow |

**Height (case A).** The flight is ballistic: the skater rises for $t/2$ and falls for $t/2$.

$$
h = \frac{g\ t^2}{8}
$$

**Example:** a 0.30 s loop gives $h = 9.81 \cdot 0.30^2 / 8 \approx 11$ cm. A 2 ms timing error changes it by only about 0.15 cm. In case B the takeoff is on the other foot, so there is no height.

## 6. Falls

**Idea:** after a fall the skate lies on its side instead of standing on the blade.

$$
\text{impact} \ge 10\ \mathrm g \ \land\ \cos\theta < \cos 55^\circ\ \text{for} \ge 60\ \text{percent of the 0.5–2.0 s after it}
$$

![Fall](figures/fall.png)

**Example:** after this fall the skate stays tilted more than 55° for the whole window, so the fall counts.

## 7. Toe taps

**Idea:** three regular taps of the toe pick while standing start and end a training. Nothing else in skating looks like that.

![Toe taps](figures/taps.png)

| Check | Rule |
| --- | --- |
| tap | $\lvert a\rvert \ge 12$ g, then 60 ms dead time |
| rhythm | gaps of 0.3–0.9 s, longest at most 1.4 × the shortest |
| standing | 0.5 s calm before and after ($\lvert a\rvert < 6$ g) |

**Example:** gaps of 0.53 s and 0.49 s, so the training starts 0.56 s after the third tap.

## 8. Accuracy

Each threshold sits in the gap between the classes it separates:

![Thresholds](figures/thresholds.png)

| Check (annotated logs, checked against video) | Result |
| --- | --- |
| Loop vs. toe loop | 13 of 13 |
| Waltz vs. salchow | 25 of 25 |
| Upright vs. sit | 20 of 21 |
| Spin duration | 0.45 s mean error over 21 spins |
| Spin turns | 0.55 turns mean error |
| Falls | 3 of 4, no false falls |
| Start taps | all 3 found, no false trigger |

Known limits: only the left skate is seen; walking on the toe picks counts as strides; a fall where the skater is up within a second is missed. Every constant, with the measurement behind it, is in [`config.h`](lib/icesense_metrics/include/icesense/config.h).
