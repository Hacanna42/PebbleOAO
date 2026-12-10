# Marie firmware for Pebble Time 2

Based on stable PebbleOS **v4.37.0**. The Time 2 build includes Korean UI,
DungGeunMo Hangul, dark mode, an optional 80% charge limit, and six extra vibration
patterns. These ports retain the palm gesture described below.

## Korean and fonts

Select **Settings → Display → Language → 한국어** after installation. Korean is
built in for Time 2 (`obelix`) and its `qemu_emery` emulator; it is not forced as
the default language. If an older external Korean pack is installed, select the
built-in Korean entry to use the updated translations.

The translation adapts [pebble-korean-language-pack](https://github.com/devuterian/pebble-korean-language-pack)
to the current UI, including the new settings. Its CC0 notice is included with
the catalog. DungGeunMo provides all 11,172 modern Hangul syllables and 93
compatibility jamo, and the Hangul filler U+3164 is blank. Latin, digits,
punctuation and 558 symbols also use DungGeunMo. Kana and other symbols use
the existing TUMBLED bitmaps, and emoji use the original system fonts.
Notification text sizes Small, Default and Large show Hangul at 16, 24 and 32px. See the
[font notice](../../resources/normal/base/fonts/dunggeunmo/NOTICE.md) for
size mappings and generation instructions, and
[DungGeunMo stroke-preserving scaling](marie/dunggeunmo-scaling.md) for how
the 24px size keeps stroke widths even.

## Additional settings

- **Settings → Display → Dark Mode** (under Themes in builds with color theming):
  Off, On, Ambient, or Scheduled. This ports
  [PR #1119](https://github.com/coredevices/PebbleOS/pull/1119) to the current
  system UI. Third-party apps retain their own colors.
- **Settings → System → Charge Limit (80%)**: disabled by default. This adapts
  [PR #1156](https://github.com/coredevices/PebbleOS/pull/1156), pauses charging
  at 80%, and resumes at 77% or lower. Changing the setting queues an immediate
  check; periodic checks run every 60 seconds.
- **Settings → Vibrations**: six additional patterns from
  [PR #1982](https://github.com/coredevices/PebbleOS/pull/1982): Double Pulse
  Medium, Pebble Morse, Heartbeat, Double Tap, Wave, and Imperial.

These settings have Korean labels when Korean is selected. Build and automated
test results do not replace physical-watch validation of charging, palm sensing,
ambient light, and vibration timing.

## Palm gesture

This fork adapts [upstream PR #1979](https://github.com/coredevices/PebbleOS/pull/1979).
With **Settings → Display → Backlight → Palm to watchface** enabled (the default),
covering the touchscreen with a palm turns off the backlight, dismisses ordinary
popups, and returns to the selected watchface. An already running watchface is
not restarted. Critical dialogs and alarms remain visible. System apps, factory
reset, and low-power mode are not interrupted by the return action.

Touch must be enabled. Palm detection uses the CST816's undocumented `0xAA`
gesture, observed on Time 2 by the original author; physical-device validation
is still required for this fork.

## Install

Use the **merged normal obelix_pvt `.pbz`** from this repository's firmware build
or release. It contains both firmware slots. Do not use a recovery, DVT, or
individual slot bundle for this installation.

1. Download the `.pbz` to the phone paired with your Time 2.
2. In Pebble, enable **Settings → Show debug options**.
3. Open **Devices → your watch → Firmware Update Debug → Sideload FW**.
4. Select the `.pbz` and wait for the update and reconnect to finish.
5. Check the firmware version and the **Palm to watchface** setting.

Test from the launcher, an app, a notification, and the watchface itself.
Check that a normal tap/button can wake the backlight afterwards and that
disabling the option stops the action. Confirm alarms remain visible.

This installs a custom version; it does not redirect the official mobile app's
update checks to this GitHub repository. Future custom versions can be sideloaded
in the same way. See [Building firmware](building_fw.md) for official instructions.

## Build environment

On macOS, `source tools/marie_env.sh` before `pbl`, `cmake` or `ctest`. It puts
the repository's `.venv` first, so CMake does not pick a newer system Python
without the build's packages, and reports anything missing.
`tools/marie_env.sh --install` installs the SDK named in `SDK_VERSION`, `dtc` and
the Python requirements.

## Upstream syncs

`tools/marie_upstream_check.sh` test merges `upstream/main` into `origin/main` in
a separate worktree and reports the conflicting files, without touching any
checkout. Merge upstream weekly, while the conflicts stay few. `rerere` is
enabled in this clone, so a conflict resolved once is reused.

## Egg salad UI validation

The rectangular launcher and notification list follow the selected text size.
Settings and notification rows now use their font heights plus a small margin.
An Obelix emulator with Korean and Extra Large text showed five complete settings
categories and three notification rows below Clear All without overlapping text.
The launcher showed four entries, and notification detail text wrapped normally.

The focused `large_text_row_height` launcher test passed. The full launcher
image suite has ten missing Obelix golden-image failures, also reproduced before
these changes; it is not a passing visual regression suite. The preview used
forced language, text size and health fixtures only for inspection. Release builds
use the tagged production source and do not include those fixtures. Physical
watch validation of the new layout remains separate from emulator validation.

Marie release assets are limited to the merged normal Time 2 PBZ and Android APK.
