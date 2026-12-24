<!-- SPDX-License-Identifier: GPL-3.0-only -->
<!-- describe the N55 tuning-health screen and its integration contract -->

# Tuning health

The upper tiles show gauge boost and high-pressure fuel rail pressure. The lower tiles show lambda, charge air,
oil and coolant. Each comparison gives the latest actual, target and actual minus target. A slanted white marker
shows the target on the same scale as the segmented actual bar. Each bar keeps its own accent color at every value.
The scale clips the bar and marker at its ends while the digits retain the decoded range.

Open the health screen once the page and reader are wired into the app. Give the channels a few seconds to fill in.
Read the display at a glance and use steady operating conditions to compare the values.

## Signals and precision

| Reading | Source | Decoding and display |
|---|---|---|
| Boost actual | DME `4205` | U16 × 0.078125 hPa absolute, measured before the throttle |
| Boost target | DME `4AB0` | U16 × 0.0390625 hPa absolute |
| Ambient | DME `4201` | U16 × 0.0390625 hPa absolute, polled every 10 s at nominal cadence |
| Rail actual and target | DME `58EF` and `4AC4` | U16 × 0.005 bar, filtered actual, rounded to whole bar |
| Lambda actual and target | DME `582C` and `5816` | U16 ÷ 4096, rounded to 0.01 |
| Charge air | DME `580F` | U8 × 0.75 − 48 °C, rounded to 1 °C |
| Oil and coolant | Page `SportData` | Independent CDS validity bits and whole °C, accepted from −40 to 200 °C |

Boost subtracts cached ambient pressure and displays gauge pressure to 0.01 bar. Boost difference subtracts
the two absolute pressures directly. For example, 1000 hPa ambient, 2200 hPa actual and 2250 hPa target display
as 1.20 bar, 1.25 bar and −0.05 bar. All differences are calculated before rounding, so they can differ from
subtraction of the display digits. At `4AB0` raw 65535, **max** marks the 2559.96 hPa absolute encoding ceiling.
The difference then compares actual with that ceiling. The true request may be higher.

The displayed precision describes rounding. Signal accuracy depends on the DME, sensors, calibration and filtering.
The slow diagnostic link gives a sustained-load and thermal view. A drive with a passenger observing and a faster
independent log can check firmware support, the boost ceiling, agreement under load, the effective sample cadence
and readability. Short pressure or mixture excursions can fall between polls. These readings cannot certify a tune.

## Reader and painter contract

Zero-initialize one `HealthState` per visit. Pass `health_sample` each page sample and monotonic `Request.stamp`.
A null sample advances the display clock without replacing the CDS values. `HealthState` contains only data and
can be copied as bytes within the same build and clock lifetime.

Call `health_next` with that same clock when the reader can accept one request. A nonzero result asks for that
DID via UDS service `0x22`. Zero means no request is due or a refused DID left the slot empty. Slots are at least
250 ms apart. A delayed call processes one slot and shifts the rest of the cycle to preserve pair order and avoid
bursts. At the nominal cadence, a 40-slot cycle asks for rail actual/target 8/6 times, lambda 8/4, boost 6/4,
charge air 3 and ambient once. Each target slot follows its actual slot. If either is refused the other stays
on its schedule.

Pass the payload after `0x62` and the DID to `health_reply`. The two-byte values are big-endian.
`health_missing` handles negative replies and timeouts. The caller can also treat a rejected payload for its
outstanding DID as missing. Three consecutive misses disable that DID for this visit and display **n/a**.
One or two misses leave the last accepted value intact until it ages out. A valid reply resets that streak.

An unreceived value or one older than three nominal periods displays **--**. CDS temperatures expire after 3 s
without an update and lose validity immediately when their page flags clear. Each comparison uses its latest
actual and target. A difference requires two fresh replies separated by at most 600 ms. Both gauge boost digits
also require fresh ambient pressure. The DME state stores boost and ambient in units of 5/128 hPa, fuel pressure
in 0.005 bar, lambda in 1/4096 and charge air in quarter degrees Celsius.

`health_png` encodes one 1024 × 374 RGBA image into the caller's buffer and returns its byte count, or zero on
failure. Render on the painter thread, which owns the shared drawing scratch buffers. The caller should allow
clock changes to refresh the display even when the last numerical readings repeat. The encoder is shared with the other standalone screens.

## Build and verification

Run these commands from the worktree root in PowerShell with QNX SDP installed and the bundled Pillow available.

```powershell
$env:PYTHONPATH = (Resolve-Path build/deps).Path
$env:NBT_QNX650 = 'C:/QNX650'
python -B apps/boost-sport/screens/health/build.py
python -B apps/boost-sport/screens/health/test.py
python -B tools/check/check_rules.py
```

The relocatable QNX object, bare preview panels and stress frame go to `build/boost-sport/health/`.
The host script runs C logic and rendering tests under `qnx-open-host` and decodes the rendered PNGs using
Python's standard library. The image provides the zlib runtime and the runner stages two SDK zlib headers under
`build/`. Host Pillow composites the preview frames over `build/backdrop.png` for `docs/images/`.
