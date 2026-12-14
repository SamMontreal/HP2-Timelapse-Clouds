# HP2 Mod Updater

The public Windows launcher 1.0.1 updates HP2 ShiftLight only. It includes a verified HUD package for offline installation and leaves existing cloud installations alone. It requires a separately installed game. [Download the Windows bundle](https://github.com/SamMontreal/HP2-Timelapse-Clouds/archive/refs/heads/auto-update.zip)

Extract the whole bundle, run its new `HP2-UpdateAndPlay.exe` and select the game directory if prompted. This first step also applies to upgrades from 1.0.0. The old updater can replace a 0.17 cloud build with an older one before it updates itself. On subsequent launches use the copy in the game directory.

The default entry point remains `Play-HP2-ShiftLight.cmd`, which runs `Play-Volumetric-Clouds.cmd` when present and otherwise uses the base game. Use `--update-only` to install without starting the game, `--offline` for verified local packages and `--game-dir` to select an installation. An unattended check can use `--quiet --update-only --game-dir "C:\Games\HP2"`. Exit codes are 0 for success, 1 for a failure, 2 for an active game or updater, and 3 for cancellation. The last completed check is logged under `HP2-ModUpdates` in the game directory.

## Publishing

Run `updater\build.cmd` on x64 Windows with .NET Framework 4.8. Run `python updater/package.py` with Python 3.11 or later to build the distribution under `dist/updater`. The packager can read existing Windows archives or fetch the pinned copies in `bundled.json`.

Publish a stable `windows-vMAJOR.MINOR.PATCH` branch in HP2-ShiftLight containing the Windows ZIP and its `SHA256SUMS.txt`. The launcher selects the highest numeric stable version for the HUD. Metadata and package downloads use the same immutable commit.

Publish the five files generated in a clean `dist/updater/bundle` to this repository's `auto-update` branch. The public package directory contains only the pinned HUD ZIP. For a launcher code change, raise its assembly and file version before building. The launcher verifies newer workers using `launcher.json`, stores them side by side and selects the verified worker on the following launch. Update the pinned version, commit and digest in `bundled.json` when refreshing the offline HUD package.

The updater installs only the named mod payloads. It verifies candidate packages and engine metadata before committing a batch, backs up changed files, and recovers an interrupted commit on the next launch. A running game or HUD defers installation.
