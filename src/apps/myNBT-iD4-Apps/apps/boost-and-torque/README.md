# Boost and torque

A page in **Vehicle information > Boost** with two dials: boost in bar and engine torque in Nm. It is a separate iDrive
app (`BoostAndTorque`) with its own installer. The main package does not contain it.

**N55B30 only (MEVD17.2).** Boost is not in iDrive's car data (CDS), so `nbt_boost` reads it from the engine control
unit by DID. The DIDs and their scaling are known for the N55's MEVD17.2 only; other control units need their own.

| Folder | What it is | Licence |
|---|---|---|
| `page/` | the iDrive library `libBoostAndTorque.so`, its layout, images and texts | GPL-3.0-only |
| `reader/` | `nbt_boost`, which reads boost from the engine over the MOST diagnostic tunnel | GPL-3.0-only |
| `installer/` | Boost and torque descriptor and SSH operations for myNBT Apps Manager | GPL-3.0-only |
| `simulate_records.py` | moving boost samples for a PC or QEMU run of the page | GPL-3.0-only |

The page's own iDrive library subscribes to CDS `engine.torque` three seconds after startup, with a 100 ms
interval. It keeps the latest valid torque sample in memory and unsubscribes on close. The RAM files the page
and the boost reader share are named in `apps/boost-and-torque/ram_files.h`.

## Page

The page reads the boost record and the latest CDS torque sample every tick while it has focus, every 150 ms. The page
still reads an optional `speed` file in the app folder (1 for 250 ms, 3 for 100 ms); the Apps Manager removes it on
every install, so the page runs at the normal rate. Each dial shows `--` and parks at zero when its sample is missing,
invalid or stale. Live boost and torque expire after two seconds, ambient pressure after 15 seconds. Both dials
share the 41 images 55000 to 55040. With iDrive's split screen on, both dials stay, with the smaller images 55100 to
55140. iDrive picks the layout by itself, so the page updates both sizes.

While it has focus the page writes `<ms> <period_ms>` to the want record and removes it on blur. On focus it
starts the reader from its app folder: a copy goes to RAM and runs with `--idle-exit 20`, its output appended
to `RAM3_BOOST_LOG`. While no boost value arrives the page starts it again after 5, 10, 20 and 40 seconds, then
every 80 seconds. A second reader ends at once on the reader's lock. The page's own log is `RAM3_BOOST_PAGE_LOG`,
one line per second with update counts, timing and the values shown.

Before disarming the page for replacement or removal, the installer creates the RAM directory
`RAM3_BOOST_STOP`. The page stops renewing demand and launching helpers, and the reader exits.
A successful page start clears the stop marker.

### Startup guard

On the first start after an install the page must stay loaded for two minutes. A boot that ends sooner leaves an
`attempt` marker, and the next start disables the page. After the two minutes the page writes `proven`, and later
starts can be as short as they like. An iDrive restart within the same head unit boot always disables the page.
`disable_aacp.txt` on either USB port vetoes the start. Reinstalling clears the markers.

The first display has a separate trial. Before updating either dial the page records `drawing`.
After all four models have been accepted and 20 seconds of focus have elapsed from that point,
the page renames it to `displayed`. Leaving early cancels the trial until the next visit.
An interrupted trial disables the next start. Reinstalling resets the trial.

## Reader

`nbt_boost` reads pre-throttle pressure (DID 4205) and ambient pressure (DID 4201) from DME 0x12. The only UDS
service it sends is ReadDataByIdentifier (0x22), one request at a time.

### Other control units

These are the N55's MEVD17.2 values. Another engine control unit needs its own, and the
[Apps Manager](../../manager/README.md) asks for them before an install or update. It writes them to
`/var/opt/hmi/data/rw/Plugins/BoostAndTorque/dids` as one line:

```text
12 4205 0.078125 4201 0.0390625
```

| Field | Meaning |
|---|---|
| `12` | diagnostic address of the engine control unit, hex |
| `4205` | DID with the absolute pressure before the throttle, hex |
| `0.078125` | hPa per raw unit of that DID, at most 7 decimals |
| `4201` | DID with the ambient pressure, hex |
| `0.0390625` | hPa per raw unit of that DID |

Both DIDs must answer with two bytes, unsigned. Without the file the reader uses the values above. A file that
does not parse stops the reader with exit code 2 rather than show wrong boost.

```sh
nbt_boost --once
nbt_boost --ecu 12 --once 4201 4205
nbt_boost --period 200 --seconds 30
nbt_boost --idle-exit 20
```

`--once` reads each DID once, at least 150 ms apart, and ignores the want record. It prints every frame on the
tunnel route while a read is outstanding (`frame op= src= dst= hdrTag= len= data=`), one result line per DID
and the boost in mbar.

Continuous mode reads only while the want record is fresh (0 to 1999 ms old, period 100 to 1000 ms) and
rechecks it before every send. It reads ambient first and then every 10 seconds, and waits at least the
period after each send returns. Expired slots are skipped. Every 10 seconds with requests it prints counts,
timing and `period=<ms>` to stderr. `--period` overrides the period but still needs a fresh want record.
`--seconds N` stops after N seconds, `--idle-exit N` after the want record has been absent for N seconds.

Both modes end on an unresolved reply, a refusal or a link loss: the tunnel carries no transaction ID, so a late
reply could not be told apart. An outer `7F 31 78` or inner `7F 22 78` extends the 2 second deadline to 5 seconds.
If a valid reply arrives but the send stays blocked past the deadline, the reader reports `reply received, but the
MOST send did not return` and exits with code 3. `--verbose` keeps the MOST client's output on stdout.

The boost record is `<seq> <live_ms> <live> <ambient_ms> <ambient>` with monotonic milliseconds. The reader
writes it to a `.new` file and renames it; continuous mode clears it at start and exit. The two pressures are in
the N55's units (hPa × 12.8 and hPa × 25.6), which are the raw DID values on an N55. Boost is
`((2 * live - ambient) * 10) / 256` in signed mbar.

| Exit | Meaning |
|---|---|
| 0 | completed, idle, SIGINT or SIGTERM |
| 2 | invalid arguments, or a `dids` file that does not parse |
| 3 | MOST startup, registration, link or send failure |
| 4 | tunnel key 06F0 absent from the MOST registry |
| 5 | timeout, refusal or implausible pressure |
| 6 | local error: another reader runs, or a RAM file failed |

## Build

The page needs Python with Pillow, the QNX SDP 6.5.0 and the head unit's `libAppFramework.A.so` and
`libCoreFramework.A.so`. Output goes under `build/`, which git ignores.

```powershell
$env:PYTHONPATH = (Resolve-Path ../../build/boost-and-torque/deps).Path
python page/build.py --fw ../../local/hmi-libs --out ../../build/boost-and-torque/page
python -B reader/build.py
```

The page build writes `payload/` with `symbols.txt`, which lists the framework library that provides each import.
The reader build writes `build/boost-and-torque/reader/nbt_boost` and `symbols.txt`. With `--cluster <nbt_cluster>
--car-libs <extracted firmware root>` it also checks every import against the car's libraries.

## Host tests

Run `tools/test/run_host_tests.sh` on Linux or in the `qnx-open-host` container with the repository mounted.

Run `npm test` from the repository root to test the installer against a fake head unit and compare SSH commands
and stdin hashes with the Python reference fixture.

## Install

1. Connect the Windows PC to the original NBT over ENET with the ignition on and SSH root access enabled.
2. Open the **myNBT Apps Manager** portable app. Enter the head unit address (normally `169.254.199.99`), SSH port
   (normally `22`), user (`root`) and password, then select **Connect**.
3. Select **Boost and torque** in the list. Read the note and tick both boxes to enable **Install**.
4. Select **Install** (**Update** when the app is already there). The app checks the framework, copies the app files to
   `/var/opt/hmi/data/rw/Plugins/BoostAndTorque/` and arms the startup guard. Every install sets the normal refresh rate.
5. When prompted, restart the head unit and open **Vehicle information > Boost**.

To run from source, stage the built page and reader from the repository root, then start Electron.

```powershell
node manager/tools/stage_payload.js build/boost-and-torque/page build/boost-and-torque/reader/nbt_boost
npm start
```

The staging tool accepts the page output directory or its `payload` subdirectory. It copies the validated files
to `build/payload/boost-and-torque/`. Run `npm run dist` after staging to package the payload with the portable app.

## Usage

| App control | What it does |
|---|---|
| **Refresh status** | Reads whether the app is installed or turned off, and writes the RAM records, guard markers, refresh setting and last 20 page log lines to **Log** |
| **Save logs…** | Copies the page log and any available reader log to a folder you choose |
| **Uninstall** | Removes the app folder and the reader's copy in RAM |

`simulate_records.py <ram-directory>` supplies moving boost samples using the PC's monotonic clock. For QEMU, point it at a
folder mapped to the guest's `/fs/ram3` and add `--follow-want`.
