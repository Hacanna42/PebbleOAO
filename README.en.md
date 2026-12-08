<div align="center">
<img src="docs/_static/images/logo.svg" width="180" alt="Pebbleㅇㅅㅇ;; logo">

# Pebbleㅇㅅㅇ;;
<p>for Pebble Time 2</p>

[한국어](README.md) | **English** | [日本語](README.ja.md)
</div>

## What this is

**Pebbleㅇㅅㅇ;;** is a **Pebble Time 2-only** custom PebbleOS firmware I built for myself~
I went through PebbleOS pull requests and hand-picked features that looked useful and seemed like they'd actually work well.

## What's different

Below is **everything packed into the public firmware from A through Q**. The latest stable release is **[Q · Qpeed](https://github.com/devuterian/PebbleOAO/releases/tag/v4.48.1-ver018-qpeed)** (`v4.48.1-ver018-qpeed`).

Q rebases all of the features below onto **upstream PebbleOS v4.48.1** (Dec 7 `main`). That also brings in upstream additions like the redesigned Workout app, double-press button pause during workouts, large-screen notification banners, 5-slot Quiet Time scheduling, and day/night backlight colors.

**Korean & Fonts**

- **Built-in Korean translation.** No external Korean language pack needed. I also translated leftover strings in extra features, weather screens, theme settings, and 26 new sleep insight messages.
- **TUMBLED-based Korean fonts.** Includes 2,350 Hangul syllables and 94 compatibility jamo (`ㅋㅋ`, `ㅎㅎ`, `ㅠㅠ` work!). Even if an old language pack is installed, system Korean prioritizes the built-in font. (Not all 11,172 Hangul syllables are included, so rare characters might not render.)
- **Korean stays built in.** Upstream moved built-in foreign languages out into 3 selectable language packs, but Korean stays baked right into this firmware. Your Korean setting survives updates too.
- **Added common Windows symbols.** Fixed `○` and `◯` turning into boxes, and added 707 missing glyphs per font (arrows, math symbols, circled characters, units, etc.). Not every Unicode character in existence, obviously.
- **Matched large jamo and symbols to Source Han Sans.** Standalone `ㅋㅋ`, `ㅎㅎ`, `ㅠㅠ` or double consonants next to large Korean text no longer look wildly out of place. Smaller sizes keep their original look.
- **No giving up just because a glyph isn't in the emoji font.** If it exists in the regular font, it falls back there and renders it.
- **Color emoji are back.** In M I had to drop back to monochrome due to tight space, but since upstream moved foreign languages out, Q has room for color emoji again (since N).
- **Text progress bars render properly.** Block glyphs like `▓▓▓░░░` sent by Telegram bots are drawn straight into the font.

**Display & Menus**

- **Cover the screen with your palm to go back to the watchface.** Covering the display always turns off the backlight (upstream behavior), and with the setting enabled it also takes you back to your watchface. Critical alerts and alarms won't get dismissed by accident.
- **Quick Launch touch toggle.** Long-press a button to flip Time 2's touchscreen on and off on the fly.
- **Quick Launch music controls.** Bind play/pause, next track, previous track, and volume up/down to long button presses.
- **System Dark Mode.** Keep it Always On, or switch automatically by Ambient light, Schedule, or **Sunset to Sunrise** using sunrise/sunset times synced from your phone.
- **Bigger clock in notifications.** Grow the status bar clock inside notifications to **Bigger & Bolder** or **Huge**, alongside upstream's large-screen notification banner title layout and animation.
- **Larger text scales up the app launcher and notification list too.** App names, notification titles, and previews get much easier to read.
- **Tighter row padding with large text kept.** Settings and notification lists fit more items on a single screen without shrinking the font.
- **Instant dictation rendering.** Removed the character-by-character typing animation so text appears at once—fewer redraws, better battery life.
- **Fixed watchfaces crashing on selection.** That bug happened even with Dark Mode off. Also fixed menu highlights, music screen contrast, Health app heart-rate text readability in Dark Mode, companion backlight presets, and app status bar colors.

**Health & Timeline**

- **Double-press a button to pause workouts.** Also records heart rate zone durations and SpO2 during workouts, and SpO2 now waits until you're still before starting.
- **New GH3x2x PPG frontend.** Switched to upstream's PPG frontend with work queue yielding and fewer unnecessary sensor wakeups.
- **Added the `van Hees` sleep analysis option.**
- **Sleep durations now read `7시간 32분`.** Fixed Korean unit formatting breaking on longer sleep durations.
- **Fixed “평소 수” to “수요일 평균”.** I wondered what on earth that meant—turned out it was weekday averages. Fixed the rest of the weekdays too.
- **Fixed workout duration truncation.** Cleaned up Korean duration clipping and buffer edge cases.
- **Added the missing ‘일’ to timeline dates.** Shows `9월 9일` instead of `9월 9`, and the companion app sends sunrise/sunset pins in Korean too.

**Battery & Charging Screen**

- **Pick a charge limit: 80%, 90%, or 100%.** Pauses charging at your chosen limit and tops back up once it drops a bit. Save battery at 80% day-to-day, or bump to 90%/100% when you need it.
- **“100% Once” option.** Resets back to your regular limit automatically once you unplug.
- **Three charging screen modes.** All Details, Stock Screen, or Icon & Percent. The stock option uses the native charging screen as-is.
- **Decimal battery percentage.** Set 0–3 decimal places and your refresh interval, with smaller digits after the decimal point (100% just shows `100%`). More decimals doesn't magically make the fuel gauge that precise, though.
- **Battery wattage and time remaining on one line.** Measures battery-side power (not total wall charger draw) and estimates time until your selected charge limit. Shows `계산 중` until enough samples come in.
- **Status text on the charging screen.** Displays `충전 완료!` at the target, and `완충 후 항해 중` while holding below the recharge threshold.
- **Looping charging icon.** Pauses animation when the screen is covered or hidden. The clock in All Details mode respects your 12h/24h setting.
- **Power tweaks under the hood.** Stopped holding fast BLE connections for tiny AppMessages (500 bytes or less), and includes upstream's deep-sleep Up-button pin leak fix. Real-watch charging numbers can still differ from emulator previews, so let me know if anything looks weird.

**Sound & Vibration**

- **Optional menu key sounds.** Sound effects for opening the app launcher, scrolling, selecting, going back, and applying settings (off by default).
- **Separate volumes for key sounds and hourly chime.** Set each independently from 1 to 5. Low-battery and Quiet Time off cues can also be toggled under key sound status cues.
- **Cleaned up audio clicks and pops.** Fixed waveform jumps on rapid presses and adjusted speaker start/stop sequencing.
- **Hourly chime.** Set 1-hour or 30-minute intervals and an active time window. Stays quiet during Quiet Time, mute, low-power mode, firmware updates, or when other audio is playing.
- **Sleep-aware Quiet Time.** Turn on **Sleep Aware** to go quiet automatically when you fall asleep, or **Until Wake** to keep it quiet until you wake up (requires Health). Notifications arriving during Quiet Time also auto-dismiss by default if you haven't customized that setting.
- **Work Mode.** Limits incoming notifications and calls to silent, screen flash, or vibration only, and pauses hourly chimes while active.
- **More alarm options.** **Just once then delete** removes the alarm after you dismiss it (missed alarms stay in the list disabled), and **Skip next alarm** lets a recurring alarm skip just once without turning off the schedule.
- **6 extra vibration patterns.** Double Pulse Medium, Pebble Morse, Heartbeat, Double Tap, Wave, and (Star Wars) Imperial March.

**Notification Icons & Music**

- **14 Korean app notification icons.** ChatGPT, Naver, Naver Cafe, Karrot, Toss, Joonggonara, Naver Pay, Kakao Pay, Coupang Eats, DC Inside, Fallcent, Hana Pay, BankSalad, and Setlog.
- **App-matched background colors.** Also maps Nagram XF to Telegram and Aliucord to Discord.
- **New icons require the companion Android app.** Flashing the firmware alone won't light up the new icons.
- **Refreshes album art when music tracks change.**

**Themes & Health Cards**

- **Accent color themes.** Red, orange, yellow, green, cyan, blue tones, purple, magenta, pink, and inverted—applied across menus, the app launcher, notifications, and watchface lists.
- **Unified Dark Mode under Themes.** Choose Off, On, Ambient, Scheduled, or Sunset to Sunrise, and text, system icons, popups, and dialogs follow along.
- **Broader large-text support.** Covers selection menus, watchface lists, Bluetooth prompts, and scales the battery icon in the launcher to match.
- **Looping Health cards.** Wrap straight from the last card back to the first regardless of which button opened Health.

## Companion Pebble App

Firmware and app versions move separately. **Release Q includes `Pebble-2.0.0-marie-ver022.apk`**, built on Core Devices app `2.0.0` with all of the features below.

**What's in the public APK**

- **Korean support!!!!!!**
- **Switch between Pebbleㅇㅅㅇ;; releases and official firmware.**
- **Improved Korean voice input connection and result handling.**
- **Localized sunrise/sunset timeline pins.** Kept showing "Sunrise" and "Sunset" in English so I fixed that!
- **Built-in APK update checks.** Checks GitHub for new APK releases automatically.
- **Pre-install app confirmation screen.** Plus translated permission dialogs and plugin screens.
- **Fixed Health settings crash.** Waits safely when Health settings data isn't ready yet instead of crashing.

**Carried-over companion fixes**

- **Restored missing login and battery-stats configs.** Compared against upstream's public login, dashboard, push, and diagnostics settings, and added a build check so required configs can't go missing again (though not every account/backend path is verified).
- **HTML `<img>` rendering inside GitHub release tables.** Photos embedded with `<img>` in two-column tables render cleanly inside the app now—verified on my own phone.

## Changelog from A to Q

All builds target **Time 2**. A–K are based on PebbleOS v4.37.0, L on v4.38.2, M on v4.39.0, N on v4.44.0, O–P on v4.47.0, and Q on v4.48.1. Starting from O, releases use Korean snack and ice cream names. Listed in order of arrival:

**[Q · ver018 · Qpeed](https://github.com/devuterian/PebbleOAO/releases/tag/v4.48.1-ver018-qpeed) · Latest Stable**

- Merged upstream PebbleOS v4.48.1 and latest `main`.
- Added large-screen notification banner title layout/animation and double-press button pause during workouts.
- Switched GH3x2x HRM to the new PPG frontend with work queue yielding.
- SpO2 now starts only while stationary, and album art refreshes on track changes.
- Simplified charge-limit, key-sound, and hourly-chime internals. Paired with `Pebble-2.0.0-marie-ver022.apk`.

**[P · ver017 · Papico](https://github.com/devuterian/PebbleOAO/releases/tag/v4.47.0-ver017-papico) · Pre-release**

- Merged 680 upstream `main` commits (Nov 30) alongside smart alarm fixes (`#3112`), Quiet Time auto-dismiss (`#2989`), and instant dictation rendering (`#3132`).
- Brought in upstream's deep-sleep Up-button pin current leak fix. Merged/excluded PR notes live in the [development doc](docs/development/marie-upstream-sync-20261201.md).

**[O · ver016 · O-Gamza](https://github.com/devuterian/PebbleOAO/releases/tag/v4.47.0-ver016-o-gamza) · Stable**

- Fixed key sound, status cue, and hourly chime settings not saving in the previous release.

**[O · ver015 · O-Gamza](https://github.com/devuterian/PebbleOAO/releases/tag/v4.47.0-ver015-o-gamza) · Pre-release**

- Merged 900+ upstream `main` commits (Nov 23).
- Added Sunset-to-Sunrise dark mode, skip next alarm, notification status bar clock size (`Bigger & Bolder`, `Huge`), `van Hees` sleep analysis, and 26 translated sleep insights.
- Fixed Health heart-rate readability in dark mode, companion backlight preset sync, tighter root settings spacing, and BLE/HRM power savings.
- Updated Bluetooth pairing storage format and bumped the companion app to Core 2.0.0-based `Pebble-2.0.0-marie-ver022.apk`.

**[N · ver014 · Ncho](https://github.com/devuterian/PebbleOAO/releases/tag/v4.44.0-ver014-ncho) · Stable**

- Merged upstream v4.44.0 (Oct 30 `main`), bringing in 1,000+ commits.
- Added upstream's redesigned Workout app, 5-slot Quiet Time, day/night backlight colors, marquee launcher names, and m/s & knot wind units.
- Kept Korean built-in even though upstream moved foreign languages into packs; ported Dark Mode, Work Mode, charging screens, hourly chime, key sounds, and palm gesture onto the new base.
- Added sleep-aware Quiet Time, delete-after-ring alarms, Quick Launch music controls, restored color emoji, `▓░` progress bars, dark-mode icon/popup fixes, and AM/PM picker fixes.
- Companion app updated to `ver021` (Core 1.16.0.4).

**[M · ver013 · Macaron](https://github.com/devuterian/PebbleOAO/releases/tag/v4.39.0-ver013-macaron) · Pre-release**

- Merged upstream v4.39.0 (including upstream's fix for BLE disconnects freezing watchface installs).
- Added Work Mode and Quick Launch touch toggle; temporarily switched emoji to monochrome for space.
- Companion app updated to `ver020` (Core 1.14.0.1).

**[L · ver012 · Lemonaid](https://github.com/devuterian/PebbleOAO/releases/tag/v4.38.2-ver012-lemonaid) · Pre-release**

- Merged upstream v4.38.2 (notification history, grouping, NimBLE switch).
- Reworked the audio path to prevent memory corruption reboots with chimes/key sounds. Bundled APK `ver018`.

**[K · ver011 · Kkwabaegi](https://github.com/devuterian/PebbleOAO/releases/tag/v4.37.0-ver011-kkwabaegi) · Stable**

- Added selectable 80%, 90%, and 100% charge limits plus 100% Once.
- Fixed remaining time and wattage disappearing; bundled APK `ver018` fixing the Health settings crash.

**[J · ver010 · Jelly](https://github.com/devuterian/PebbleOAO/releases/tag/v4.37.0-ver010-jelly) · Pre-release**

- Fixed Health heart animation rebooting in Dark Mode and stopped 1-minute charge-limit polling when disabled or unplugged.
- Verified boot, Korean UI, BLE reconnect, and app sync on physical Time 2 hardware. Bundled APK `ver017`.

**[I · ver009 · Ice Cream](https://github.com/devuterian/PebbleOAO/releases/tag/v4.37.0-ver009-ice-cream) · Pre-release**

- Added key sounds, status cues, independent 1–5 volume levels for key sounds and hourly chime, and audio click/pop fixes. Bundled APK `ver017`.

**[H · ver008 · Honey Toast](https://github.com/devuterian/PebbleOAO/releases/tag/v4.37.0-ver008-honey-toast) · Pre-release**

- Ported uaparit's themes (accent, light, dark, inverted), expanded large text & battery icon scaling, and looping Health cards.
- Bundled APK `ver017` (Korean UI, self-updates, login/battery config fixes, table image rendering).

**[G · ver007 · Gelato](https://github.com/devuterian/PebbleOAO/releases/tag/v4.37.0-ver007-gelato) · Pre-release**

- Added 707 Windows symbols, matched large jamo/symbols to Source Han Sans, and added emoji-to-regular font fallback.
- Attached 33 emulator verification sheets; bundled APK `ver011`.

**[F · ver006 · Flan](https://github.com/devuterian/PebbleOAO/releases/tag/v4.37.0-ver006-flan) · Pre-release**

- Added 3 charging screen modes, fractional SOC, wattage, time remaining, clock, looping charging icon, and status text.
- Companion app gained pre-release opt-in and official return path (`ver011`).

**[E · ver005 · Egg Salad](https://github.com/devuterian/PebbleOAO/releases/tag/v4.37.0-ver005-egg-salad) · Stable**

- Scaled app launcher & notification list with tighter spacing, added timeline ‘일’ suffix, fixed app status bar colors, and improved voice input in the companion app.

**[D · ver004 · Donut](https://github.com/devuterian/PebbleOAO/releases/tag/v4.37.0-ver004-donut) · Stable**

- Fixed Korean sleep duration, weekday averages, and workout duration clipping in Health.

**[C · ver003 · Cheesecake](https://github.com/devuterian/PebbleOAO/releases/tag/v4.37.0-ver003-cheesecake) · Stable**

- Added 14 Korean app notification icons, brand colors, and Nagram XF / Aliucord mappings (requires companion APK).

**[B · ver002 · Brownie](https://github.com/devuterian/PebbleOAO/releases/tag/v4.37.0-ver002-brownie) · Pre-release**

- Fixed watchfaces crashing on selection (happened even with Dark Mode disabled).

**[A · ver001 · Ang Butter Bread](https://github.com/devuterian/PebbleOAO/releases/tag/v4.37.0-ver001-ang-butter-bread) · Pre-release**

- Initial build combining palm-to-watchface with Korean translation, TUMBLED + jamo fonts, Dark Mode, 80% charge limit, 6 vibrations, and hourly chime. This is where it all started!

## Screenshots

Left is **stock PebbleOS v4.37.0**, right is **Pebbleㅇㅅㅇ;; Flan**, both with text size set to **Large**.

These were captured around F, so some menus look slightly different in Q after upstream UI updates since N.

**App Launcher**

| Stock | Pebbleㅇㅅㅇ;; |
| :---: | :---: |
| <img src="docs/_static/images/comparison/flan/stock-launcher.png" width="300" alt="Stock app launcher"> | <img src="docs/_static/images/comparison/flan/custom-launcher.png" width="300" alt="Pebbleㅇㅅㅇ;; app launcher"> |
| App names stay pretty small even on Large text. | App names scale up too, and menus are in Korean. |

**Settings Menu**

| Stock | Pebbleㅇㅅㅇ;; |
| :---: | :---: |
| <img src="docs/_static/images/comparison/flan/stock-settings.png" width="300" alt="Stock settings menu"> | <img src="docs/_static/images/comparison/flan/custom-settings.png" width="300" alt="Pebbleㅇㅅㅇ;; settings menu"> |
| Wide spacing shows fewer items per screen. | Keeps text large while tightening spacing to fit more rows. |

**Korean Notifications & App Icons**

| Stock | Pebbleㅇㅅㅇ;; |
| :---: | :---: |
| <img src="docs/_static/images/comparison/flan/stock-notification-detail.png" width="300" alt="Stock Korean notification"> | <img src="docs/_static/images/comparison/flan/custom-notification-detail.png" width="300" alt="Pebbleㅇㅅㅇ;; Korean notification"> |
| Hangul turns into boxes without a language pack, and ChatGPT gets a generic icon. | Hangul and standalone jamo render properly, with a ChatGPT icon via the companion app. |

**Notification List**

| Stock | Pebbleㅇㅅㅇ;; |
| :---: | :---: |
| <img src="docs/_static/images/comparison/flan/stock-notifications.png" width="300" alt="Stock notification list"> | <img src="docs/_static/images/comparison/flan/custom-notifications.png" width="300" alt="Pebbleㅇㅅㅇ;; notification list"> |
| Titles and previews stay small. | Applies Large text to the list with tighter spacing. |

**Health App**

| Stock | Pebbleㅇㅅㅇ;; |
| :---: | :---: |
| <img src="docs/_static/images/comparison/flan/stock-health.png" width="300" alt="Stock Health app"> | <img src="docs/_static/images/comparison/flan/custom-health.png" width="300" alt="Pebbleㅇㅅㅇ;; Health app"> |
| Weekday comparisons say things like “TYPICAL WED”. | Localized into Korean like “수요일 평균”. |

**Charging Screen**

| Stock | Pebbleㅇㅅㅇ;; |
| :---: | :---: |
| <img src="docs/_static/images/comparison/flan/stock-charging.png" width="300" alt="Stock charging screen"> | <img src="docs/_static/images/comparison/flan/custom-charging.png" width="300" alt="Pebbleㅇㅅㅇ;; charging screen"> |
| Shows the charging icon and “Charging”. | Displays percentage, wattage, time remaining, and clock with smaller decimals. |

**Charging Settings**

| Stock | Pebbleㅇㅅㅇ;; |
| :---: | :---: |
| <img src="docs/_static/images/comparison/flan/stock-charging.png" width="300" alt="Stock charging settings"> | <img src="docs/_static/images/comparison/flan/custom-charging-settings.png" width="300" alt="Pebbleㅇㅅㅇ;; charging settings"> |
| No options to customize what appears on the charging screen. | Configure display mode, decimal digits, refresh interval, and charge limit. |

**Dark Mode**

| Stock | Pebbleㅇㅅㅇ;; |
| :---: | :---: |
| <img src="docs/_static/images/comparison/flan/stock-launcher.png" width="300" alt="Stock dark mode"> | <img src="docs/_static/images/comparison/flan/custom-dark-launcher.png" width="300" alt="Pebbleㅇㅅㅇ;; dark mode"> |
| The app launcher uses a bright background. | Switch to dark mode manually, or by schedule, ambient light, or sunset to sunrise. |

**Hourly Chime**

| Stock | Pebbleㅇㅅㅇ;; |
| :---: | :---: |
| <img src="docs/_static/images/comparison/flan/stock-date-time.png" width="300" alt="Stock hourly chime"> | <img src="docs/_static/images/comparison/flan/custom-chime.png" width="300" alt="Pebbleㅇㅅㅇ;; hourly chime"> |
| Date & Time only has clock format and timezone options. | Enable speaker hourly chimes and set the interval and active hours. |

**Vibration Patterns**

| Stock | Pebbleㅇㅅㅇ;; |
| :---: | :---: |
| <img src="docs/_static/images/comparison/flan/stock-vibrations.png" width="300" alt="Stock vibrations"> | <img src="docs/_static/images/comparison/flan/custom-vibrations.png" width="300" alt="Pebbleㅇㅅㅇ;; vibrations"> |
| Pick from the stock vibration patterns. | Adds 6 extra vibration patterns including Double Pulse Medium. |

**Palm to Watchface**

| Stock | Pebbleㅇㅅㅇ;; |
| :---: | :---: |
| <img src="docs/_static/images/comparison/flan/stock-backlight.png" width="300" alt="Stock palm gesture"> | <img src="docs/_static/images/comparison/flan/custom-palm.png" width="300" alt="Pebbleㅇㅅㅇ;; palm gesture"> |
| Motion and tap-to-wake backlight settings only. | Cover the screen to turn off the backlight and return to your watchface. |

**Symbols Added in G**

The comparisons above are from F; below are verification captures from G. See [all 33 sheets in the G release](https://github.com/devuterian/PebbleOAO/releases/tag/v4.37.0-ver007-gelato).

| Gelato Symbol Check 1 | Gelato Symbol Check 2 |
| :---: | :---: |
| <img src="docs/_static/images/symbols/gelato/page-01.png" width="300" alt="Gelato symbol check 1"> | <img src="docs/_static/images/symbols/gelato/page-02.png" width="300" alt="Gelato symbol check 2"> |
| Checked that added symbols actually render in system fonts. | Verified the remaining glyphs across paged sheets. |

**Themes Added in H**

| Red Accent · Light Background | Red Accent · Dark Background |
| --- | --- |
| <img src="docs/_static/images/themes/honey-toast/red-light-launcher.png" width="300" alt="Light theme app launcher"> | <img src="docs/_static/images/themes/honey-toast/red-dark-launcher.png" width="300" alt="Dark theme app launcher"> |
| Pair a red accent with a light background. | Switching to a dark background updates text and system icons too. |

[Inverted themes and more screenshots are in the H release.](https://github.com/devuterian/PebbleOAO/releases/tag/v4.37.0-ver008-honey-toast)

## Looks kinda janky?

Yeah, it's a bit janky because I built it for myself. So if a bug sneaks in, an alarm might not ring or something weird could happen. By installing any file from this repository on your Pebble or Android phone, you agree that all physical or emotional damages are entirely on you.

Still, since I daily-drive this myself, I can't stand things breaking either. Open an [Issue](https://github.com/devuterian/PebbleOAO/issues) if something goes wrong and I'll do my best to fix it.

## How to install

Come on, if you're using a Pebble you probably know how to sideload a `.pbz` already, right? (If not, sorry—ask Gemini.)

Grab the files from the [Releases page](https://github.com/devuterian/PebbleOAO/releases). Every release comes with just one Time 2 `.pbz` and one companion `.apk`.

Korean translations and fonts are baked right into the firmware, so you don't need any external language pack. Just pick **한국어** in your watch's language settings (if you were already on Korean, it'll stay on Korean after updating). *(Note: starting from O, Bluetooth pairing storage changed, so you may need to re-pair once when upgrading from an older build.)*

If you want to build it yourself, check out [the firmware dev guide](docs/development/marie-firmware.md).

## Credits

I pulled in code and resources from lots of awesome folks and tweaked them to my taste. Huge thanks to everyone who made them:

- **[PebbleOS](https://github.com/coredevices/PebbleOS)** The upstream foundation for this firmware.
- **[uaparit/PebbleOS](https://github.com/uaparit/PebbleOS/tree/v4.36.2-ua1.4)** Themes, broader large-text scaling, battery icon scaling, and looping Health cards—merged with my auto dark mode and Korean menus.
- **[josiahcbloomer · #1979](https://github.com/coredevices/PebbleOS/pull/1979)** Palm-to-backlight-off, extended to also return to the watchface.
- **[spr4bhu · #1156](https://github.com/coredevices/PebbleOS/pull/1156)** 80% battery charge limit.
- **[amcolash · #1119](https://github.com/coredevices/PebbleOS/pull/1119)** System Dark Mode, with fixes for issues I ran into while using it.
- **[Joshsg3 · #1982](https://github.com/coredevices/PebbleOS/pull/1982)** Extra vibration patterns with Korean labels.
- **[Switch-modder · #2263](https://github.com/coredevices/PebbleOS/pull/2263)** Icon, popup, and auto-switch Dark Mode fixes cherry-picked from the updated #1119 port.
- **[ironwillg-create · #2923](https://github.com/coredevices/PebbleOS/pull/2923)** Referenced for sunset-to-sunrise Dark Mode behavior.
- **[caco3 · #1810](https://github.com/coredevices/PebbleOS/pull/1810)** Delete-after-ring alarms, tweaked so missed alarms aren't wiped.
- **[oliver-leung · #2880](https://github.com/coredevices/PebbleOS/pull/2880)** Skip next recurring alarm.
- **[TheCodedKid · #2054](https://github.com/coredevices/PebbleOS/pull/2054)** Sleep-aware and Until Wake Quiet Time, wired to play nice with Work Mode.
- **[Scott Grant · #1447](https://github.com/coredevices/PebbleOS/pull/1447)** Quick Launch music controls, translated to Korean.
- **[twmccart · #2970](https://github.com/coredevices/PebbleOS/pull/2970)** Bigger & Bolder / Huge notification status bar clock options.
- **[JonahMMay · #2805](https://github.com/coredevices/PebbleOS/pull/2805)** Skip fast BLE connection requests for small AppMessages.
- **[ericmigi · #2989](https://github.com/coredevices/PebbleOS/pull/2989), [#3132](https://github.com/coredevices/PebbleOS/pull/3132)** Quiet Time notification auto-dismiss and instant dictation rendering.
- **[jmsunseri · #3112](https://github.com/coredevices/PebbleOS/pull/3112)** Smart alarm scheduling and state transition fixes.
- **[pebble-korean-language-pack](https://github.com/devuterian/pebble-korean-language-pack)** Korean translation base, adapted to the current firmware and new settings.
- **[TsFreddie/TUMBLED](https://github.com/TsFreddie/TUMBLED)** Built-in Korean fonts, tuned for flash space with Galmuri filling missing jamo.
- **[quiple/Galmuri](https://github.com/quiple/galmuri)** Used for small-size standalone jamo and symbols.
- **[Adobe Source Han Sans](https://github.com/adobe-fonts/source-han-sans)** Used for large-size standalone jamo and symbols.
- **[coredevices/mobileapp](https://github.com/coredevices/mobileapp)** Base for the companion Android app.
- **[multiplatform-markdown-renderer](https://github.com/mikepenz/multiplatform-markdown-renderer)** Renders release note markdown, images, and GIFs in the phone app (plus my HTML table image patch).
- **[iconography fork](https://github.com/devuterian/iconography)** Added notification icons for popular Korean apps.

## License

PebbleOS is licensed under the [Apache License 2.0](LICENSE).
Included fonts, icons, and third-party code may have separate licenses—please check the `NOTICE` and license files in each directory.
