# Notices

Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)

Required Notice: Copyright (c) 2026 the NBT Android Auto contributors

Required Notice: Copyright (c) 2026 Valentin Radu <valentin.radu@valinet.ro>

Required Notice: Copyright (c) 2026 JayJay3071 and the NBT Android Auto contributors

Based on myNBT-iD4-Apps by Kamil Bugla (Kammelleon), https://github.com/Kammelleon

## Where the parts come from

- **CarPlay / Android Auto** (`src/carplay-aa/`): valinet/nbt-aacp
  (<https://github.com/valinet/nbt-aacp>), a fork of JayJay3071/nbt-android-auto
  (<https://github.com/JayJay3071/nbt-android-auto>), with changes made here in December 2026: music level and separate
  volume during guidance, the car's position and wheel speed for the phone, HUD start, early slot proof. Third-party
  parts and their licenses (Mbed TLS, FFmpeg, lwIP, Monocypher, libopus, FAAD2, DejaVu fonts) are listed in
  [src/carplay-aa/NOTICE.md](src/carplay-aa/NOTICE.md); that file applies to the binaries too.
- **HUD** (`src/hud264/`): the 6WA head-up display code of NBT-AAD by nanaisu, rebuilt
  for the x86 NBT and extended here with speed cameras, sections and road limits. PolyForm Noncommercial 1.0.0.
  `main/sign_font.hpp` is made from Noto Sans KR, Copyright 2014-2021 Adobe, SIL Open Font License 1.1.
- **Apps**: Acceleration timer, Performance, G-Force, Trip and Fuel, Boost and torque are from myNBT-iD4-Apps, Copyright
  (C) 2026 Kamil Bugla (Kammelleon), GPL-3.0-only; Boost and torque and Trip and Fuel were changed here in December 2026
  for the N47 and iDrive's units (`src/apps/nbt-next/n47/`). DPF and Fault codes were written here on the same page code.
  The panels use Saira Condensed, SIL Open Font License 1.1.
- **Diesel values**: numbers and scales from FreZZZeR's nbtevo-diag (<https://github.com/FreZZZeR/nbtevo-diag>, Apache-2.0).
  **Regeneration request**: after `apps/hr_diesel/force.js` of Hubert-Rybak/bmw-apps
  (<https://github.com/Hubert-Rybak/bmw-apps>, MIT).
- **Installer** (`installer/Install info/nbt_next_installer.py`): its SSH part follows `nbt_aa_installer.py`, Copyright (C) 2026
  JayJay3071 and the NBT Android Auto contributors, GPL-3.0-only. It uses paramiko (LGPL-2.1).

## Additional permission for the GPL-3.0-only files written here

Additional permission under GNU GPL version 3 section 7: if you modify these programs, or any covered work, by linking or
combining them with the files of this repository under the PolyForm Noncommercial License 1.0.0 or with the libraries of
the BMW NBT head unit, the licensors of these programs grant you additional permission to convey the resulting work.
Corresponding Source for a non-source form of such a combination shall not include the source code for the parts of the
head unit's libraries.

## Not included

No BMW, Harman, NVIDIA, Cinemo or QNX software. The programs use the libraries already installed on
the head unit at run time.

BMW and iDrive are trademarks of BMW AG, CarPlay of Apple Inc., Android and Android Auto of Google LLC. This project is
not affiliated with or endorsed by them. No warranty of any kind.
