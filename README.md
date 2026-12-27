# Pocket Pikachu – Waveshare ESP32-S3-Touch-AMOLED-1.8

A personal port of the web emulator
[Pocket-pikachu-emulator](https://github.com/Alberto-rp/Pocket-pikachu-emulator) (a Pikachu
pedometer / virtual pet) to the **Waveshare ESP32-S3-Touch-AMOLED-1.8** board (1.8″ AMOLED,
368 × 448). Written in C++ with the Arduino framework and PlatformIO. The original 36 × 30 pixel
LCD is drawn on the AMOLED with 10 × 10 px pixels; board-specific code is isolated in
`src/board_waveshare.*`.

## Hardware and build

### Board

- **Waveshare ESP32-S3-Touch-AMOLED-1.8**: ESP32-S3R8, 16 MB QIO flash, 8 MB octal PSRAM.
- Display: QSPI AMOLED, CO5300 controller by default (`WS_USE_CO5300` in
  `src/board_waveshare.h`, set to `0` for an SH8601).
- On the shared I2C bus: FT3168 touch, AXP2101 PMU, QMI8658 IMU (pedometer), PCF85063 RTC,
  TCA9554 expander, ES8311 audio codec.

### PlatformIO

From `platformio.ini`:

| Setting | Value |
|---|---|
| Environment | `esp32s3` (`[env:esp32s3]`) |
| Platform | `espressif32` |
| Board | `waveshare_esp32_s3_touch_amoled_18` |
| Framework | `arduino` |
| Libraries | `moononournation/GFX Library for Arduino@^1.6.0`, `teddokano/RTC_NXP_Arduino@^1.1.3` |
| Upload port | `/dev/ttyACM0` |
| Pre-build script | `tools/pio_skip_lib_tests.py` |

> Note: the environment is named `esp32s3`, not `esp32dev`.
> If the `waveshare_esp32_s3_touch_amoled_18` board definition is not available, `platformio.ini`
> suggests `board = esp32-s3-devkitc-1` with `board_upload.flash_size = 16MB`.

Build and upload:

```bash
pio run              # build
pio run -t upload    # build and upload (default port: /dev/ttyACM0)
```

## Controls

The board has no physical A / B / C buttons: they are touch zones (`src/input.cpp`).

| Input | Action |
|---|---|
| Left third of the screen | **A** — previous / back / decrease |
| Centre third | **B** — confirm / action |
| Right third | **C** — next / increase |
| Touch held without moving (`HOLD_MS`) | long A, long B or long C |
| Swipe (`FLICK_PX`) | simulated step |
| **BOOT** button | click = B, long press = long B |
| **BOOT + finger on the screen held 3 s** (`RESET_COMBO_MS`) | **RESET** (new game) |

On the Pikachu screen:

- **A / C** move through the top menu icons (Clock, Gift, Game, Settings); **B** opens the item.
- **Long B**: status screen (friendship and total steps).
- **Long C**: Settings.
- **Long A**: back to the Pikachu screen from most submenus.
- Screen off: A, B or C wakes it up.

### Settings

Pages, browsed with A / C, B acts on the page: DIFF LEVEL, REL DROP, SOUND, ALARM VOL, BRIGHT,
LIMITLESS, ECO, THEME, WIFI MODE, WIFI (read-only), RESET.

### RESET

- **BOOT + finger for 3 s**, from any mode except RESTART / POKEBALL.
- **Settings > RESET > ALL**: B shows `SURE?`, a second B resets the game.
- **Settings > RESET > STEP**: resets only the displayed step counter.
- On the end-of-game screen, A, B or C (or long B) starts a new game.

## Features

- **Friendship**: five states (gone, angry, normal, likes, loves) driven by a friendship value.
  It drops by 100 per day when REL DROP is on, and changes with gifts and some reactions.
- **Sleep**: Pikachu sleeps during sleep hours. Steps can wake it up, or drag it out of bed
  (friendship penalty).
- **Meals and hygiene**: meals, tooth brushing, shower / bath and lollipop / ice cream at set
  hours, with one-hour "cookies" so they are not repeated.
- **Activities**: sandcastle, reading, building blocks, studying, kite, yo-yo, TV, RC car,
  computer, depending on the hour, random draws and unlocked tiers.
- **Greetings and gifts**: random greetings at set hours. In the Gift menu you give watts, and
  Pikachu reacts depending on the amount.
- **Walking with the pedometer**: the QMI8658 accelerometer counts steps. 20 steps = 1 watt
  (the in-game currency). Pikachu walks when you walk (see [Animation behavior](#animation-behavior)).
- **Slot machine game** that uses watts.
- **Clock menu**: time and date (PCF85063 RTC, optional NTP sync over Wi-Fi), **alarm** (PCM
  "pika-pikachu" ringtone, separate volume), **timer** (1 min to 99 h 59 min), time zone
  (UTC−12 to UTC+12, no automatic daylight saving time).
- **Tiers**: animations unlocked by total steps, at thresholds that depend on the difficulty
  (easy / medium / hard). The last threshold ends the game.
- **LIMITLESS mode** (Settings): no end of game. Tiers use the hard-mode thresholds whatever the
  difficulty.
- **Power saving**: ECO mode (dimming, screen off, light sleep on battery), dark theme.
- **Wi-Fi**: up to 5 saved networks, configuration web page, fallback access point, WIFI MODE
  AUTO / FORCE OFF / FORCE ON.

Settings and game data are stored in NVS (`Preferences`).

## Version history

The full history is in [CHANGELOG.md](CHANGELOG.md) (in French).

**V8 (27/12/2026)**

- **No walking while asleep**: `isWalking` is now cleared on screen-off and on wake-up. Steps
  received while Pikachu is sleeping never start or resume the walking animation.
- **LIMITLESS**: when it is turned on, tiers 150 and 300 (and their daily cookies) are reset if
  the total step count is below the hard-mode thresholds. Tier 450 is kept.
- **Wake-up walk**: steps taken while the screen is off are timestamped. If enough steps were
  taken just before wake-up and Pikachu is not asleep, the walking animation starts directly and
  lasts at least `WAKE_WALK_MIN_LOOPS` loops.

According to the CHANGELOG, these V8 changes are compiled but have not been tested on the board.

## Animation behavior

Pikachu's animations are driven by a non-blocking state machine in `src/pet.cpp`. When the pet
screen is shown, `basicAnim()` picks the animation: it tests a list of priorities from top to
bottom (P1 to P11) and runs the first one whose condition is true. The conditions use the RTC
hour, the friendship value, one-hour or one-day "cookies", random draws and unlocked tiers.
Steps cause a delayed reaction that depends on the current state. A long enough run of steps
switches some states to **walking**. Waking the screen redraws the animation, or starts a
walking animation if you were walking with the screen off. **Sleep** blocks walking entirely.

![Animation behavior diagram](images/behavior_diagram_en.svg)

### Diagram zones

- **A. Startup, new game and end of game**: power-on, RESET, the Poké Ball and hatching
  sequence, and the end-of-game screen.
- **B. Screen off and wake-up**: what `switchOff()` resets and what `wake()` does, including the
  daily friendship drop and the wake-up walk.
- **C. basicAnim()**: the P1–P11 priority list that chooses the next animation.
- **D. Friendship and idling**: the Gone, Angry, Standing, Likes and Loves states, and the
  return from "gone" after 20 steps.
- **E. Sleep**: going to bed, sleeping, waking up and being dragged out of bed by steps.
- **F. Meals, hygiene, snack**: meals (and the flipped table), tooth brushing, shower / bath,
  lollipop / ice cream.
- **G. Activities**: sandcastle, reading, blocks, studying, TV, kite, yo-yo, RC car and
  computer, with their step reactions.
- **H. Walking**: what starts the walking animation, what stops it, and which states can switch
  to it.
- **I. Greetings and gift reactions**: random greetings (P10) and the reactions to watt gifts.
- **J. Animation tiers and LIMITLESS mode**: tier thresholds by difficulty and the effect of
  LIMITLESS.

### Key rules

- **No walking while asleep.** In the Sleeping state, steps never start or resume the walking
  animation, and the wake-up walk is not started either. Steps go through the usual sleep
  reaction instead (wake-up or dragged out of bed).
- **Walking triggers** (screen on, pet screen, not asleep):
  - **20 consecutive steps** while Pikachu is in one of the states allowed to walk (`walkOk`
    list in `onStep()`). The walk stops 1 s after the last step.
  - **On wake-up**: if more than `WAKE_WALK_MIN_STEPS` steps were recorded with the screen off
    in the last `WAKE_WALK_WINDOW_MS`, the walking animation starts directly. It lasts **at least
    `WAKE_WALK_MIN_LOOPS` (2) full animation loops**, even if you stop walking.
- **LIMITLESS**: no end of game. Tiers use the hard-mode thresholds (`unlockRow()`). When it is
  turned on, tiers 150 and 300 are reset if the total is below those thresholds.
- **Thresholds and timings** (step detection, walk triggers, screen-off delays, etc.) are defined
  in [`src/config.h`](src/config.h). Tier thresholds are in the `UNLOCK` table in
  `src/pet.cpp`. Check those files for current values rather than relying on copies.
- Steps in menus, with the screen off or in other states are counted without any reaction.
  Steps are ignored during RESTART, POKEBALL and time setting.

## License

Creative Commons Attribution-NonCommercial 4.0 International (**CC BY-NC 4.0**). See
[LICENSE](LICENSE).

This project is a port of
[Pocket-pikachu-emulator](https://github.com/Alberto-rp/Pocket-pikachu-emulator). Check the
original project's license and reuse terms (code and animation images) before distributing.
