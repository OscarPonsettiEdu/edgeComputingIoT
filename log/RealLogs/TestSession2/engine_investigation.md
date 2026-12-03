# Engine errors in TestSession2

Video → log: `session1_3` log = video + 77.4 s · `session2_2` log = video + 142.8 s · `session3` log = video − 13.5 s · `session6_full` log = video − 1.0 s.

| Video | Log | What happens | Before | Now | Why |
| --- | --- | --- | --- | --- | --- |
| S6 12:46.8 | 765.8 | toe loop right after the spin | missed | ✓ toe loop | the 4 s window after a spin dropped everything; now a loop/toe loop that lands ≥ 0.8 s after the spin end gets in |
| S6 13:26.3 | 805.5 | toe loop on the wrong foot and fall | missed | ✓ fall (at 807.3) | bug: the impacts next to a spin did not reach the fall check |
| S3 1:27.8 | ~74 | waltz ending in a fall | missed | ✓ fall (at 75.5) | the impacts without the rotation of a jump did not reach the fall check |
| S1 1:37.5 | ~175 | fall, she gets up at once | missed | missed | the skate stays tilted too briefly (19% of the time, 60% is needed) |
| S6 9:44, 10:26 | 583.2, 625.5 | wide spins | sit | ✓ upright | the tilt measured from gravity is skewed during rotation; now the rotation axis counts too |
| S5 (whole video) | 10.6–32.4 | 10 foot changes | 10 waltzes | ✓ no jump | in a jump the body flies and the free skate drops below 1.3 g; in a step it does not |
| S6 4:37.9 | 276.9 | first loop, low and under-rotated | missed | missed | 294° of rotation (320 needed) and ~0.15 s in the air |
| S6 7:08.0, 7:37.3 | 427.0, 456.3 | flip | waltz + loop, waltz | same | the engine has no flip type |

All tried on the 17 real logs: only what is in the table changes, plus the entry step of the bad flip of the old session 2 (274.4 s), which no longer counts. `check_taps.py` passes, the firmware builds.

Heights: unchanged. On 19 loops from 4 days, the engine flight is always 0.10 s (±0.018) longer than the blade airtime: the measure is consistent. On the two loops measured frame by frame (old session 3; S6 4:47.30–4:47.64) the engine gives +0.02 s, about +1.5 cm. Toe loops of the old session 3: no error.

Strides: unchanged. Every engine stride visible on the video matches a real lift of the sensor skate (S6 2:16–2:35, 13:59–14:11). Slow pushes: 8 instead of 10, because after 1:41 the left skate does not touch the ice for 11 s (blade vibration at zero). Fast pushes: 7 instead of 10; at the start there are 4 contacts of 0.1–0.4 s that the engine treats as steps (under 0.5 s). Final pushes: 10 of 10.

Pauses: unchanged and right (0–22 s and 10:07–10:17 of the video). "6 s standing still" and "3 s standing still" are not pauses: a pause lasts at least 10 s.
