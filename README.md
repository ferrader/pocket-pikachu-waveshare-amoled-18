# Pocket Pikachu – Waveshare ESP32-S3-Touch-AMOLED-1.8 (color)

A personal port of the web emulator
[Pocket-pikachu-emulator](https://github.com/Alberto-rp/Pocket-pikachu-emulator) (a Pikachu
pedometer / virtual pet) to the **Waveshare ESP32-S3-Touch-AMOLED-1.8** board (ESP32-S3,
1.8″ AMOLED, 368 × 448). Written in C++ with the Arduino framework and PlatformIO. The original
36 × 30 pixel LCD is drawn on the AMOLED with 10 × 10 px pixels; board-specific code is isolated
in `src/board_waveshare.*`.

This version adds **color animations** (four-color palette: white, black, yellow, brown) that
replace Pikachu's original monochrome frames when the **Color** theme is selected.

## Themes

The theme is chosen in **Settings > THEME** (B moves to the next theme, the screen is redrawn at
once). Themes are listed in cycle order:

| Theme | Description |
|---|---|
| **Original** | Original monochrome images with the light palette. |
| **Color** | Color animations (VColor): each original Pikachu frame is replaced by an equivalent color animation from `src/anims_color.*`. Light palette for the rest of the screen. |
| **Dark** | Original images with the dark AMOLED palette (default on a fresh install). |
| **VTest** | Test theme: `AC_WAVING` is shown for every original image, frames 1–3 normally and frames 1–4 in the window after a step reaction. |

After VTest, the cycle returns to Original. The choice is saved in NVS (`thm`, `vcol`, `vtst`
keys).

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
THEME cycles through Original, Color, Dark and VTest (see [Themes](#themes)).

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
- **Power saving**: ECO mode (dimming, screen off, light sleep on battery), Dark theme.
- **Themes**: Original, Color (color animations), Dark and VTest (see [Themes](#themes)).
- **Wi-Fi**: up to 5 saved networks, configuration web page, fallback access point, WIFI MODE
  AUTO / FORCE OFF / FORCE ON.

Settings and game data are stored in NVS (`Preferences`).

## Version history

**27/12/2026**

- **No walking while asleep**: `isWalking` is now cleared on screen-off and on wake-up. Steps
  received while Pikachu is sleeping never start or resume the walking animation.
- **LIMITLESS**: when it is turned on, tiers 150 and 300 (and their daily cookies) are reset if
  the total step count is below the hard-mode thresholds. Tier 450 is kept.
- **Wake-up walk**: steps taken while the screen is off are timestamped. If enough steps were
  taken just before wake-up and Pikachu is not asleep, the walking animation starts directly and
  lasts at least `WAKE_WALK_MIN_LOOPS` loops.

These changes are compiled but have not been tested on the board.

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

## Color animations (VColor)

The color animations come from the GIFs in `anims_colors_gifs/`, converted into
`src/anims_color.h` / `src/anims_color.cpp` (generated files: 58 animations `AC_*`, 223
frames `FC_*`, 2 bits per pixel, frame durations taken from the GIFs). The game logic does not
change: the original state machine still plays its frame sequences, timers and beeps. Only the
rendering of Pikachu's screen changes.

- **Mapping, `src/vcolor.cpp`**: `vcolor::animFor()` returns the color animation for an
  original frame (`F_*` from `anims.h`). A frame table (`FRAMES`) has priority over a
  per-animation table (`ANIMS_MAP`). If there is no match, the original frame is drawn. The
  `RANGES` table limits some animations to a range of frames (for example `AC_POKEBALLTV`
  frames 1–2 normally and 1–6 after steps), with separate entries for Color / VTest and
  without / after steps.
- **Dispatch, `src/pet.cpp`**: `showF()` picks the color animation (`vTestAnim()` in VTest,
  `vColorAnim()` in Color), `colorRangeFor()` picks the frame range, and `colorLoop()` plays it
  in a loop with its own frame durations (`colorFrameMs()`).
- **Windows after step detection**: when a step reaction happens in some states, a short window
  (3 s, constants `*_STEPS_MS` in `src/pet.cpp`) switches to another animation or range, then
  `colorLoop()` goes back to the normal one without waiting for the next original frame:
  - sandcastle: `AC_DIGGINGSAND` → `AC_DIGGINGDIGLETT` (`sandAfterSteps()`);
  - remote-control car: `AC_SURFFIRSTTIME` → `AC_SURFSUCCESS` (`rcAfterSteps()`);
  - "loves" greeting: `AC_WAVING` frames 1–3 → 1–4 (`wavingAfterSteps()`);
  - reading: `AC_HULAHOOP` played twice as fast (`readingAfterSteps()`);
  - VTest: `AC_WAVING` frames 1–3 → 1–4 (`vtestAfterSteps()`).
- **Played once at the end of the current loop** (Color theme, not VTest), after a step reaction:
  - building blocks: `AC_PULLUPSSUCCESS` once, then back to `AC_PULLUPSLOST`; after a throw,
    Pikachu goes back to the blocks instead of `basicAnim()`;
  - tooth brushing: `AC_BRUSHTEETH` frames 1–2 in a loop, frames 1–5 once after steps;
  - night view: `AC_FIREWORKS` once after `AC_NIGHTTIMEVIEW`, or frame 4 of `AC_SPARKLER` held 2 s.
- **Color-only sequences**: going to bed (`AC_YAWN`, then `AC_WAKINGPIKACHU` frames 4 → 1 and a
  3 → 1 loop), sleep (`AC_PIKACHUSLEEPS` frames 1–3; frame 4 held 5 s after 3 steps; 3 more steps
  wake Pikachu through frame 4 of `AC_WAKINGPIKACHU`), night view at 20:00 with tier 300 once
  bath and brushing are done (`St::NightView`), and `AC_VERYHAPPY` for the hearts gift reaction.
  See the behavior diagram (zone K) and the two PDF documents.

The full mapping table is documented in
[`CORRESPONDANCE_ANIMATIONS.pdf`](CORRESPONDANCE_ANIMATIONS.pdf), and the gift reactions in both
themes in [`COMPARAISON_CADEAU.pdf`](COMPARAISON_CADEAU.pdf).

## TODO

Color animations defined in `src/anims_color.h` but not used anywhere in `src/*.cpp` (searched
as whole words outside comments, computed from the code on 29/12/2026):

- [ ] AC_DANCETWO — Pikachu dances, arms waving and eyes closed; could vary `AC_DANCE` in happy reactions.
- [ ] AC_FALLSOVERWALK — trips while walking, falls flat, gets up dizzy; could end a walk or replace the return from "gone".
- [ ] AC_FISHINGLOST — fishing, the line goes slack and the catch is lost; could be a kite failure or a lost slot game.
- [ ] AC_FRIENDLYPIKACHU — close-up, friendly; formerly used for the standing look.
- [ ] AC_PRESENTHAPPY — close-up, smiling then eyes closed; could be a reaction to a medium watt gift.
- [ ] AC_PRESENTTHANKS — close-up, pleased then eyes closed (100 ms frames); could be a reaction to a small watt gift.
- [ ] AC_PRESENTVERYHAPPY — close-up, very happy with open mouth; could be a reaction to a large watt gift.
- [ ] AC_PULLUPSMIDDLE — pull-ups on a bar, halfway; could sit between `AC_PULLUPSLOST` and `AC_PULLUPSSUCCESS`.
- [ ] AC_ROLLING — rolling ball; the ball gift reaction now uses `AC_HEADING`.
- [ ] AC_SKIPPING — jumping rope; could be a new activity or a step reaction.
- [ ] AC_SURFMIDDLE — wipes out in the water and disappears; could be an intermediate step between `AC_SURFFIRSTTIME` and `AC_SURFSUCCESS`.
- [ ] AC_WAVE — gets up from a crouch and waves both arms; could be another greeting.

Seven more are mapped in `src/vcolor.cpp` but disabled by the temporary "debug VColor" mode
(original monochrome frames shown instead): `AC_COMEHERE`, `AC_FALLSOVERRUN`, `AC_GREETINGS`,
`AC_GRUMPYPIKACHU`, `AC_PIKACHUBACK`, `AC_PRESENTWINK`, `AC_VERYFRIENDLYPIKACHU`.

## License

Creative Commons Attribution-NonCommercial 4.0 International (**CC BY-NC 4.0**). See
[LICENSE](LICENSE).

This project is a port of
[Pocket-pikachu-emulator](https://github.com/Alberto-rp/Pocket-pikachu-emulator). Check the
original project's license and reuse terms (code and animation images) before distributing.
