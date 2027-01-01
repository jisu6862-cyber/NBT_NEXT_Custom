# Licenses

This repository consists of parts under different licenses. As a whole, and for every build of it, **noncommercial use only**. [NOTICE.md](NOTICE.md) has the required notices.

| Part | License |
|---|---|
| `installer/`, `src/toolchain/`, `src/apps/nbt-next/`, `src/apps/build-env/`, `docs/`, READMEs | [GPL-3.0-only](LICENSE-GPL-3.0.txt), with the additional permission in NOTICE.md |
| `src/hud-menu/` | GPL-3.0-only, with the additional permission in NOTICE.md; the built `nbt_hudmenu` also contains code of `src/hud264/` |
| `src/hud264/` (based on NBT-AAD) | [PolyForm Noncommercial 1.0.0](LICENSE-PolyForm-Noncommercial-1.0.0.md) |
| `src/carplay-aa/`, `src/carplay-aa-build/` | PolyForm Noncommercial 1.0.0, except the GPL-3.0-only parts listed in [src/carplay-aa/NOTICE.md](src/carplay-aa/NOTICE.md) |
| `src/apps/myNBT-iD4-Apps/` | GPL-3.0-only with an attribution term; `platform/most-dsi/` PolyForm Noncommercial 1.0.0; see [its NOTICE.md](src/apps/myNBT-iD4-Apps/NOTICE.md) |

Programs built from these sources keep the licenses of their parts: `nbt_carplay`, `nbt_decoder` and `nbt_reset` are GPL-3.0-only;
the apps' readers `nbt_*` also contain the PolyForm client.
