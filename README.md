# GuiScaleUnlocker for LeviLamina

[日本語版 README はこちら (README.ja.md)](README.ja.md)

A lightweight native C++20 client mod for **Minecraft: Bedrock Edition** (**LeviLamina Client 26.60.x**) that unlocks UI scaling below the vanilla minimum (such as `60%` on 1440p / high-DPI displays) and applies changes live without restarting the game.

![GuiScaleUnlocker in-game preview](assets/screenshot.png)

---

## Compatibility

- **Minecraft: Bedrock Edition**: `1.26.60.5` (Windows x64)
- **LeviLamina Client**: `26.60.x` (built against LeviLamina `26.60.8` client SDK)
- **ModMenuBE**: Supported via bundled `modmenu.json` (English & Japanese UI labels, 20%–100% slider in 5% steps, live apply without restart)
- **Multiplayer**: Fully client-side. Commands (`.guiscale`, `.gs`, `/guiscale`, `/gs`) are intercepted locally and never sent to remote servers.

---

## Features

- **Scale Below Vanilla Minimum**: Reconstructs the vanilla 100% (`offset = 0`) baseline scale from your current display resolution and applies your chosen percentage (`10%`–`100%`, default `40%`).
  - Example on a `2560x1369` window (vanilla 100% = scale `5.0`, vanilla minimum `-2` = scale `3.0` / `60%`):
    - `40%` → exact integer scale `2.0`
    - `20%` → exact integer scale `1.0`
- **Optional Integer Snap (`snapToInteger`)**: Rounds the calculated scale to the nearest integer (`>= 1.0`) so pixel art, borders, and text stay razor-sharp with no fractional scaling blur.
- **Instant Live Apply**: Editing `config.json`, adjusting the slider in ModMenuBE, or running a chat command triggers `ClientInstance::refreshScreenSizeData()` immediately—no restart needed.
- **Clean Restore on Disable**: Turning the mod off restores the vanilla UI scale right away.

---

## Installation

### Via Lip (LeviMC)
```bash
lip install github.com/sh-ayu/GuiScaleUnlocker
```

### Manual Installation
1. Install **LeviLamina Client** (`26.60.x`) for Minecraft Bedrock `1.26.60.5` (e.g., via LeviLauncher).
2. Download `GuiScaleUnlocker-client-windows-x64.zip` from the GitHub Releases page.
3. Extract the `GuiScaleUnlocker` folder into your instance's `mods/` directory:
   ```text
   <Instance>/mods/GuiScaleUnlocker/
     ├── GuiScaleUnlocker.dll
     ├── manifest.json
     ├── modmenu.json
     └── LICENSE
   ```
4. Launch Minecraft. On first startup, `mods/GuiScaleUnlocker/config/config.json` is generated automatically with `scalePercent: 40`.

---

## Usage

### ModMenuBE
Open **ModMenuBE → GuiScaleUnlocker → UI Scale**:
- **Enabled**: Toggle the custom UI scale on/off
- **UI scale**: Slider from `20%` to `100%` in `5%` steps
- **Snap to integer scale**: Round the resulting scale to an integer for crisp pixels
- **Show chat messages**: Toggle local confirmation messages for chat commands

Saving applies automatically within ~500 ms.

### Client Commands
Both `.` and `/` prefixes are supported (`.guiscale`, `.gs`, `/guiscale`, `/gs`). All commands are handled locally on the client and saved to `config.json`.

| Command | Action |
| --- | --- |
| `.guiscale` or `.guiscale status` | Show current status, percentage, applied scale, and baseline scale |
| `.guiscale 40` or `.guiscale 35%` | Set UI scale percentage (`10`–`100`), save, and apply immediately |
| `.guiscale set 25%` | Same as `.guiscale 25%` |
| `.guiscale on` / `.guiscale off` | Enable or disable the custom UI scale |
| `.guiscale toggle` | Toggle custom UI scale on/off |
| `.guiscale snap` / `.guiscale snap on\|off` | Toggle or set integer scale snapping |
| `.guiscale reset` | Reset to defaults (`40%`, enabled, `snapToInteger: false`) |
| `.guiscale reload` | Reload `config/config.json` from disk immediately |
| `.guiscale help` | Show command summary in local chat |

### Configuration (`mods/GuiScaleUnlocker/config/config.json`)
```json
{
    "version": 1,
    "enabled": true,
    "scalePercent": 40,
    "snapToInteger": false,
    "showMessages": true
}
```

- `enabled`: Enable/disable custom UI scaling (`true` / `false`).
- `scalePercent`: Percentage of vanilla 100% scale (`10`–`100`, default `40`). Final internal GUI scale is clamped to `[0.5, 8.0]` for safety.
- `snapToInteger`: When `true`, rounds the final scale to the nearest integer (`std::max(1.0f, std::round(target))`) to prevent sub-pixel UI blur.
- `showMessages`: Print local feedback lines in chat when running commands.

---

## Building from Source

Requirements: Windows x64, [xmake](https://xmake.io/) 3.0+, LLVM `clang-cl`, Visual Studio Build Tools.

```powershell
# Run standalone core unit tests
xmake f -m release --with_mod=n -y
xmake build guiscale_tests
xmake run guiscale_tests

# Build LeviLamina client mod DLL
xmake f -m release --with_mod=y -y
xmake build GuiScaleUnlocker

# Package release ZIP into release/GuiScaleUnlocker-client-windows-x64.zip
powershell -ExecutionPolicy Bypass -File scripts/package.ps1
```

---

## License

MIT License — see [LICENSE](LICENSE).
