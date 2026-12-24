<!-- SPDX-License-Identifier: GPL-3.0-only -->
<!-- G-Force controls, CDS assumptions and how to verify the scale -->

# G-Force for NBT Classic

Open **Vehicle information → G-Force**. The flag asks for fresh readings. Back returns to Vehicle information.

![G-Force in QEMU with simulated CDS readings](../../docs/images/g-force.png)

The cross shows lateral motion on the horizontal axis and braking above acceleration on the vertical axis.
Each arm has 20 segments up to 1.20 g. The last four are red. The rings mark 0.5 and 1.0 g.
The digits show magnitude in g, with a direction label outside a ±0.02 g neutral band.
**Peak this drive** keeps the highest accepted magnitude in each direction while the plugin stays loaded.
Peaks at or above 1 g appear in red. Leaving the page stops sampling and preserves the peaks.
Reopening clears live readings. Each direction shows a dash until it has a peak.
With iDrive's split screen on, the cross, both readings and the peaks stay. Throttle, steering and brake are hidden.

The [Sport page](../../platform/sport-page/README.md) subscribes on a focused tick after its three-second
startup delay. G-Force requests 100 ms changes and polls after 500 ms of silence on the shared 150 ms tick.
Live readings show a dash when missing, invalid or more than 1.5 s old. Their bars clear too.

## Checking the CDS signals

All four properties are unverified on hardware. These are the working assumptions.

| Property | Interpretation |
|---|---|
| `driving.acceleration` | Positive right and forward, in m/s². Reject each axis beyond ±2 g. |
| `driving.acceleratorPedal` | Whole `position` from 0 to 100 percent. Ignore `ecoPosition`. |
| `driving.steeringWheel` | Degrees, positive left. Require zero `error`. Accept ±999°, round to whole degrees. |
| `driving.brakeContact` | Signed integer, zero released and any other value pressed. |

The steering bar reaches its end at 180° in either direction. The three-digit reading can continue beyond that.
The angle limit is the display capacity. The app does not use steering speed.

Use Apps Manager to save **g-force-page.log** before power-off. The shared page logs the first complete
text per feed and reports silent feeds when leaving after at least ten seconds. G-Force adds the raw text,
with monotonic milliseconds, of each new extreme: a g reading 0.05 g above the last one logged in that
direction, the pedal 10 percent higher, the steering angle 45° further, and the first released and first
pressed brake value. It also logs the first ten texts it rejected per property.

Compare the timestamps against a synchronized reference recording of forward acceleration, braking and
known left and right turns. A change of 3.6 km/h per second corresponds to about 1 m/s² or 0.102 g.
Compare a sustained interval to that scale and check the signs against the turn and brake records.
The conversion uses `gravity_mm_s2` in [force.hpp](page/force.hpp). The three sign constants there set
the positive directions. Check pedal endpoints, centered and quarter-turn angles, steering errors and
brake transitions against the same recording.

## Installation and checks

The Etch 224 plugin lives in `/var/opt/hmi/data/rw/Plugins/GForce` with its own startup and display guards.
The shared installer includes a copy of `nbt_sport`. The screen requests no built-in readings and never
starts that reader. It needs no diagnostic identifiers or engine selection.

From the repository root with QNX SDP 6.5, the Classic libraries in `local/hmi-libs`, Pillow and Node, run

```sh
python -B apps/g-force/build.py
python -B apps/g-force/panel/test_panel.py
node apps/g-force/installer/stage.js
node tools/test/sport_package.js g-force
npm test
```

The host suite in `tools/test/run_host_tests.sh` checks parsing, ranges, expiry, peaks, image selection and
reader isolation. The panel test inspects every bar level and the installed description.
Use [Apps Manager](../../manager/README.md) with `build/payload/g-force`.
See [LICENSE.md](LICENSE.md) for the font license and the noncommercial restriction on the packaged reader.
