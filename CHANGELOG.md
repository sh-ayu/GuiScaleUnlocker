# Changelog

All notable changes to **GuiScaleUnlocker for LeviLamina** are documented in this file.

## [1.0.2] - 2026-12-14

### Fixed

- Fix `lip install`: depend on `github.com/LiteLDev/LeviLamina` with a version range instead of the removed `#client` variant / an exact version. No code changes; the DLL is the same as in v1.0.1.

## [1.0.1] - 2026-11-29

### Fixed
- **No hitch when changing settings by command**: `.guiscale` / `.gs` commands no longer write `config.json` on the game's packet thread. The save runs on the background worker, and a pending save is still written when the mod is disabled.
- **Command changes are not undone by hot-reload**: The ~500 ms config watcher no longer reloads the old file over a setting you just changed by command before it is saved.
- **Long chat lines are skipped early**: Chat lines starting with `.` or `/` that are longer than 128 characters are ignored right away instead of being parsed as a command.

## [1.0.0] - 2026-11-27

Initial public release for **Minecraft: Bedrock Edition 1.26.60.5 / LeviLamina Client 26.60.x**.

### Added
- **GUI Scale Override (`src/core/Config.hpp`, `src/mod/ModMain.cpp`)**:
  - Hooks `GuiData::calculateGuiScale` to scale the entire Bedrock UI relative to the vanilla 100% (`offset = 0`) baseline, unlocking sizes below the vanilla minimum (default `40%`, configurable from `10%` to `100%`).
  - Optional integer scale snapping (`snapToInteger`) to keep UI pixels crisp on non-integer percentages.
  - Immediate live refresh via `ClientInstance::refreshScreenSizeData()` whenever settings change (no restart required).
- **Configuration & ModMenuBE Integration**:
  - Auto-generated JSON config at `mods/GuiScaleUnlocker/config/config.json` with validation, clamping, and ~500 ms live hot-reload.
  - Bundled `modmenu.json` with English and Japanese labels (20%–100% slider in 5% steps).
- **Client-Side Commands (`src/core/Commands.cpp`)**:
  - Local-only chat command interception (`.guiscale`, `.gs`, `/guiscale`, `/gs`) supporting `<10-100>[%]`, `set`, `status`, `on`, `off`, `toggle`, `snap [on|off]`, `reset`, `reload`, and `help` without transmitting to remote servers.
- **Testing & Packaging**:
  - Standalone `guiscale_tests` core unit test suite (scale estimation, integer snap, clamping, config sanitization, command parsing).
  - Bilingual documentation (`README.md`, `README.ja.md`, `CHANGELOG.md`), MIT `LICENSE`, `lip.toml` / `tooth.json`, and `scripts/package.ps1`.
