# Contributing

Thanks for wanting to help! This project started as one person's experiment on one car. It gets better with every
car, phone and pair of hands. Discussions and pull requests are welcome in **English only**.

Testers, questions or suggestions that do not fit a discussion: **kamilbugla22@icloud.com**.

## Where to report what

Only maintainers open issues: each issue is a confirmed bug or an agreed change, ready to work on. Everything else
starts in [Discussions](../../discussions):

- **A bug**: [Bug Reports](../../discussions/new?category=bug-reports), with the steps to reproduce it. A maintainer
  turns it into an issue once it is confirmed. Many problems turn out to be the car's coding or setup; those get an
  answer in the discussion.
- **How a release works on your car**: [Compatibility Reports](../../discussions/new?category=compatibility-reports).
- **A feature idea**: [Ideas](../../discussions/new?category=ideas).
- **A question**: [Q&A](../../discussions/new?category=q-a).

## Ways to help

- **Test on your car** and report the result, good or bad, in
  [Compatibility Reports](../../discussions/new?category=compatibility-reports). "Works on my F30 from 2015" is
  valuable information too.
- **Fix bugs or add features** (see below).
- **Improve the documentation**: setup steps that were unclear to you are worth a pull request.

## Where help is needed

1. **Other cars, engines and NBT software levels.** Every report helps, also "works".
2. **Values from more engine control units**: Boost and torque knows the DIDs of one.
3. **NBT Evo** is not supported; someone with such a car would have to start that.
4. **Signed release builds** (Windows code signing).

Android Auto and CarPlay are developed in [valinet/nbt-aacp](https://github.com/valinet/nbt-aacp). Changes to them belong
there; the Apps Manager installs that project's releases.

## Before you start

- To build an app's page you need the **QNX SDP 6.5.0** toolchain for Windows and two libraries from your own head unit;
  the setup is in the [Manager's guide](manager/README.md#building).
- Read the safety rule in [AGENTS.md](AGENTS.md) and the [code rules](docs/CODE-RULES.md).
- For larger changes, start a discussion in [Ideas](../../discussions/new?category=ideas) first so we can agree on
  the approach.

## Pull requests

- Keep each pull request focused on one change and describe **how you tested it** (PC, car model, phone).
- Say clearly what was verified on a real car and what was not. "Builds, not tested on a car" is fine.
- Code style: follow the surrounding code. C/C++ for QNX 6.5 (gcc 4.4, `-std=gnu++0x`, no exceptions/RTTI in the
  plugin), Python 3 for tools, PowerShell 5.1 compatible scripts. Shell scripts for the car use plain `sh` with LF line
  endings.
- By contributing you agree that your contribution is licensed like the file it changes ([NOTICE.md](NOTICE.md) lists
  which is which): GPL-3.0-only, except `platform/most-dsi/` (PolyForm Noncommercial License 1.0.0). You also agree that
  the project may include your contribution in its noncommercial binary releases.

## Never commit

- Passwords, private SSH keys, `known_hosts` files of your car.
- Libraries, binaries or firmware dumps from the head unit (BMW, Harman, NVIDIA, Cinemo) or the QNX SDP.
- Logs or screenshots that show your VIN, phone numbers, contacts or locations. Check diagnostic ZIPs before you attach
  them publicly.

`local/` and `build/` are ignored by git for exactly these files.
