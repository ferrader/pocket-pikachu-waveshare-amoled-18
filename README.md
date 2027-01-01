# Pocket Pikachu – Waveshare ESP32-S3-Touch-AMOLED-1.8 (color)

A personal port of the web emulator
[Pocket-pikachu-emulator](https://github.com/Alberto-rp/Pocket-pikachu-emulator) (a Pikachu
pedometer / virtual pet) to the **Waveshare ESP32-S3-Touch-AMOLED-1.8** board (ESP32-S3,
1.8″ AMOLED, 368 × 448). Written in C++ with the Arduino framework and PlatformIO. The original
36 × 30 pixel LCD is drawn on the AMOLED with 10 × 10 px pixels; board-specific code is isolated
in `src/board_waveshare.*`.

This port adds **color animations** (four-color palette: white, black, yellow, brown) that
replace Pikachu's original monochrome frames when the **Color** theme is selected.

## Documentation

- [Animation behavior diagram](images/behavior_diagram_en.svg) (`images/behavior_diagram_en.svg`)
- Original frame → color animation mapping:
  [`docs/COMPARAISON_ANIMATIONS.md`](docs/COMPARAISON_ANIMATIONS.md) ·
  [`docs/COMPARAISON_ANIMATIONS.pdf`](docs/COMPARAISON_ANIMATIONS.pdf)
- Gift reactions in each theme:
  [`docs/COMPARAISON_GIFT.md`](docs/COMPARAISON_GIFT.md) ·
  [`docs/COMPARAISON_GIFT.pdf`](docs/COMPARAISON_GIFT.pdf)

## Themes

The theme is chosen in **Settings > THEME** (B moves to the next theme, the screen is redrawn at
once with the new palette). Themes in cycle order:

| Theme | Description |
|---|---|
| **Original** | Original monochrome images with the light palette. |
| **Color** | Light palette for the whole screen, and Pikachu's frames replaced by color animations (`src/anims_color.*`, mapping in `src/vcolor.cpp`). Some sequences and gift reactions are specific to this theme (see [Color theme](#color-theme)). |
| **Dark** | Original monochrome images with the dark AMOLED palette. Default on a fresh install. |
| **VTest** | Test theme: the Pikachu screen only plays the original **A_HAPPY1** sequence, in monochrome, in a loop (see [VTest theme](#vtest-theme)). |

After VTest, the cycle returns to Original. The choice is saved in NVS (`thm`, `vcol`, `vtst`
keys; a missing `thm` key selects Dark).

In every theme the game logic is the same: state machine, timers, friendship, beeps. Only the
rendering of Pikachu's screen changes, except for the Color-only sequences and gift reactions
described below.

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
| Platform | `espressif32@8.0.0` |
| Board | `waveshare_esp32_s3_touch_amoled_18` |
| Framework | `arduino` |
| Flash / PSRAM | `qio_opi` memory type, QIO flash mode, 16 MB, `default_16MB.csv` partitions |
| Build flags | `-DBOARD_HAS_PSRAM`, `-DARDUINO_USB_MODE=1` |
| Libraries | `moononournation/GFX Library for Arduino@^1.6.0`, `teddokano/RTC_NXP_Arduino@^1.1.3` |
| Upload port | `/dev/ttyACM0` |
| Pre-build script | `tools/pio_skip_lib_tests.py` (skips a library test file that does not build on ESP32-S3) |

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
  (friendship −200).
- **Meals and hygiene**: meals, tooth brushing, shower / bath and lollipop / ice cream at set
  hours, with one-hour "cookies" so they are not repeated.
- **Activities**: sandcastle, reading, building blocks, studying, kite, yo-yo, TV, RC car,
  computer, depending on the hour, random draws and unlocked tiers.
- **Greetings and gifts**: random greetings at set hours. In the Gift menu you give watts
  (0 to 999); a gift of 0 lowers friendship by 100, any other amount raises it by the amount
  given. Pikachu reacts depending on the amount and the theme.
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
- **Wi-Fi**: up to 5 saved networks, configuration web page, fallback access point, WIFI MODE
  AUTO / FORCE OFF / FORCE ON.

Settings and game data are stored in NVS (`Preferences`).

## Animation behavior

Pikachu's animations are driven by a non-blocking state machine in `src/pet.cpp`. When the pet
screen is shown, `basicAnim()` picks the animation: it tests a list of priorities from top to
bottom and runs the first one whose condition is true. The conditions use the RTC hour, the
friendship value, one-hour or one-day "cookies", random draws and unlocked tiers. Steps cause a
delayed reaction (`stepReaction()`) that depends on the current state. A long enough run of
steps switches some states to **walking**. Waking the screen redraws the animation, or starts a
walking animation if you were walking with the screen off (in the Color theme, a wake-up
animation instead, see [Wake-up after steps](#wake-up-after-steps-ac_walkwakescreen-and-comehere)).
**Sleep** blocks walking entirely.

![Animation behavior diagram](images/behavior_diagram_en.svg)

### Key rules

- **No walking while asleep.** In the Sleeping state, steps never start or resume the walking
  animation, and the wake-up walk is not started either. Steps go through the usual sleep
  reaction instead (wake-up or dragged out of bed).
- **Walking triggers** (screen on, pet screen, not asleep):
  - **20 consecutive steps** while Pikachu is in one of the states allowed to walk (`walkOk`
    list in `onStep()`). The walk stops shortly after the last step.
  - **On wake-up**: if more than `WAKE_WALK_MIN_STEPS` steps were recorded with the screen off
    in the last `WAKE_WALK_WINDOW_MS`, the walking animation starts directly. It lasts at least
    `WAKE_WALK_MIN_LOOPS` full animation loops, even if you stop walking. In the Color theme
    this walk is replaced by `AC_WalkWakeScreen` or `AC_COMEHERE` (see
    [Color theme](#wake-up-after-steps-ac_walkwakescreen-and-comehere)).
- **LIMITLESS**: no end of game. Tiers use the hard-mode thresholds (`unlockRow()`). When it is
  turned on, tiers 150 and 300 (and their daily cookies) are reset if the total is below those
  thresholds; tier 450 is kept.
- **Thresholds and timings** (step detection, walk triggers, screen-off delays, etc.) are defined
  in [`src/config.h`](src/config.h). Tier thresholds are in the `UNLOCK` table in
  `src/pet.cpp`. Check those files for current values rather than relying on copies.
- Steps in menus, with the screen off or in other states are counted without any reaction.
  Steps are ignored during RESTART, POKEBALL and time setting.

## Color theme

The color animations come from the GIFs in `anims_colors_gifs/`, converted into
`src/anims_color.h` / `src/anims_color.cpp` (generated files: 58 animations `AC_*`, 223 frames
`FC_*`, 2 bits per pixel, frame durations taken from the GIFs). `src/vcolor.h` also defines one
virtual animation outside that generated table: `AC_WalkWakeScreen`, which uses the frames of
`AC_WAVE` (`VIRTUALS` table and `vcolor::sourceOf()` in `src/vcolor.cpp`).

### How the mapping works

- **`src/vcolor.cpp`**: `vcolor::animFor()` returns the color animation for an original frame
  (`F_*` from `anims.h`). The per-frame table `FRAMES` has priority over the per-animation table
  `ANIMS_MAP`. If there is no match, the original monochrome frame is drawn. The `RANGES` table
  limits some animations to a range of frames, with separate entries without / after steps.
- **`src/pet.cpp`**: `showF()` picks the color animation (`vColorAnim()`), `colorRangeFor()`
  picks the frame range, and `colorLoop()` plays it in a loop with the GIF frame durations
  (`colorFrameMs()`). A blank original frame stays blank, except for the kite (see below).

Some mappings are disabled in `src/vcolor.cpp` (marked "debug VColor"), so these states keep
the **original monochrome frames** in the Color theme: Pikachu gone and its return, tongue and
heart-smiles greetings, studying, the finished letter, the walk-stop frame, and the angry meal /
flipped table. Standing with "loves" friendship (`A_STANDLOVE`) is also drawn in monochrome for
now, until a new color behavior is chosen.

### Main mappings

| Original | Color animation |
|---|---|
| Standing, normal friendship (`A_STANDBASIC`) | `AC_NICETOMEETYOU` frame 2 held; frames 2–3 when Pikachu looks at you after steps |
| Standing, "likes" (`A_STANDLIKE`, look frames included) | `AC_WAVING`, see below |
| Standing, "loves" (`A_STANDLOVE`) | none for now: original monochrome frames |
| Angry (`A_STANDMAD`) | `AC_PIKACHUBACK`, see below |
| Walking (`A_WALK`) | `AC_PIKACHUWALKS` |
| Greeting `A_HAPPY1` (`yawnAnim()`) | `AC_ROLLING` frames 2–4 in a loop; frame 1 held 2 s after 3 steps, see below |
| Greeting `A_HAPPY2` (`happySteps()`) | `AC_DANCE` or `AC_DANCETWO`, see below |
| Reading (`A_READING`) | `AC_HULAHOOP` or `AC_SKIPPING`, see below |
| Kite (`A_FLYINGKITE`, normal and fast) | `AC_FISHINGPOKE`, see below |
| Back flip, letter writing, piano, flying, diving, rolling ball, horn | `AC_AEROBICSUP`, `AC_WRITINGNAME`, `AC_RADIO`, `AC_SWING`, `AC_BUOYS`, `AC_HEADING`, `AC_AEROBICSLEFT` |
| Yo-yo, computer, TV | `AC_YOYO`; `AC_ARTTIME` frames 1–2 (1–4 after steps); `AC_POKEBALLTV` frames 1–2 (1–6 after steps) |
| Sandcastle | `AC_DIGGINGSAND`; `AC_DIGGINGDIGLETT` frames 1–4 for 3 s after a step reaction |
| RC car | `AC_SURFFIRSTTIME` frames 1–3; `AC_SURFSUCCESS` frames 1–5 for 3 s after a step reaction |
| Building blocks | `AC_PULLUPSLOST`; after a step reaction, `AC_PULLUPSSUCCESS` once at the end of the current loop |
| Meals (toast, onigiri, chopsticks) | `AC_EATAPPLE` (see below), `AC_POKEMONFOOD`, `AC_MEALTIME` |
| Lollipop / ice cream | `AC_JUICE` frames 1–3 / `AC_ICECREAM`; the fall plays frames 4–5 (fall shortened to 2 s) |
| Tooth brushing | `AC_BRUSHTEETH` frames 1–2 in a loop; after a step reaction, frames 1–5 once at the end of the current loop |
| Shower / bath | `AC_BATHTIME` frames 1–2 in a loop; after a step reaction, frame 3 held 1 s at the end of the current loop, then frames 1–2 again |
| Wake-up after steps | `AC_WalkWakeScreen` or `AC_COMEHERE` (one chance in two), see below |
| Going to bed, sleeping | `AC_YAWN`, `AC_WAKINGPIKACHU`, `AC_PIKACHUSLEEPS`, see below |

The full table is in [`docs/COMPARAISON_ANIMATIONS.md`](docs/COMPARAISON_ANIMATIONS.md)
([PDF](docs/COMPARAISON_ANIMATIONS.pdf)).

### A_HAPPY1 and A_HAPPY2 greetings

- **A_HAPPY1** (`yawnAnim()`, random greeting before tier 300): `AC_ROLLING` frames 2–4 play in a
  loop for the length of the original sequence. After 3 steps (`ROLL_STEPS`), frame 1 is shown
  alone at the end of the current loop and held 2 s (`ROLL_HOLD_MS`). A step during frame 1 ends
  the greeting at once and goes back to the normal behavior (`rollingDone()`); without a step,
  the 2–4 loop resumes and the step counter is reset (3 new steps are needed). Steps while
  frame 1 is pending are ignored.
- **A_HAPPY2** (`happySteps()`, random greeting from tier 300 until tier 450): `AC_DANCE` or `AC_DANCETWO` is
  drawn at random and played in a loop. A step asks for the other dance: it starts from its first
  frame at the end of the current cycle, without interrupting it. If the original sequence ends
  while a switch is pending, or before the dance started by a step has finished its first cycle,
  the return to the normal behavior waits for the end of that cycle; further steps are then
  ignored.

### Reading (A_READING)

`AC_HULAHOOP` or `AC_SKIPPING` is drawn at random once, when reading starts. The drawn animation
plays in full, in a loop, with the GIF durations, the page-turn frame included. A step reaction
(page turn) keeps the same animation without restarting it and plays it at double speed (250 ms
per frame) for 3 s (`READING_STEPS_MS`), then the normal speed comes back. Steps never switch to
the other animation.

### Standing with "likes" friendship (A_STANDLIKE)

Every frame of `standLike()` and `standLikeLook()` shows `AC_WAVING` frames 1–3 in a loop. A
step reaction does not interrupt the current loop: when it ends, frames 1–4 play once, then the
1–3 loop resumes. Steps during the 1–4 playback are ignored. This uses the same "pending" flag as
tooth brushing and the toast meal, cleared when Pikachu leaves the state.

### Shower / bath (BathTime)

For the shower and the bath, `AC_BATHTIME` frames 1–2 play in a loop. A step reaction no longer
shows the "look" frames: it asks for frame 3, shown alone at the end of the current loop and held
1 s (`BATH_HOLD_MS`), then the 1–2 loop resumes. Steps during frame 3 are ignored. This uses the
same "pending" mechanism as tooth brushing.

### Toast meal (EatApple)

For the toast meal, `AC_EATAPPLE` frames 1–2 play in a loop. A step reaction (fewer than 15
steps in a row, otherwise the table is thrown as in the other themes) asks for the full
animation: frames 1–4 play once at the end of the current loop, then the meal ends and Pikachu
goes back to the normal behavior. Steps during the 1–4 playback are ignored. Onigiri and
chopsticks meals are unchanged.

### Kite

For the normal and fast kite, `AC_FISHINGPOKE` frames 1–2 play in a loop for every original
frame, blank frames included. A step asks for a draw: at the end of the current 1–2 loop,
`AC_FISHINGPOKE`, `AC_FISHINGCAN` or `AC_FISHINGLOST` (at random) plays once in full, its last
frame held 1 s longer, then the 1–2 loop resumes. Steps during the drawn animation are ignored.
The step reaction still switches to the fast kite after 500 ms, without the blank screen of the
other themes.

### Angry Pikachu (A_STANDMAD with PikachuBack)

In the angry state (`standMad()`), `AC_PIKACHUBACK` frame 2 is held. After a step reaction,
Pikachu looks at you: frame 1 for 2 s (`MAD_LOOK_MS`), then back to frame 2; the usual
`basicAnim()` follows 4 s after the reaction. This only applies to the angry state: the last
frame of the return from "gone" keeps the whole `AC_PIKACHUBACK` animation in a loop.

### Gifts

In the Color theme a gift triggers a single color animation, played once (all its frames, GIF
durations), its last frame held 1.5 s longer, then back to the normal behavior. The friendship
change is the same as in the other themes.

| Watts given | Color animation |
|---|---|
| 0 | `AC_PRESENTTHANKS` |
| 1–99 | `AC_YAWN` |
| 100–299 | `AC_PRESENTTHANKYOU` |
| 300–499 | `AC_PRESENTHAPPY` |
| 500–699 | `AC_PRESENTVERYHAPPY` |
| 700–999 | `AC_PRESENTWINK` or `AC_VERYHAPPY` (one chance in two) |

Original, Dark and VTest keep the original reactions (tongue, A_HAPPY1, A_HAPPY2, heart smiles,
back flip, letter, rolling ball, diving, flying, piano, horn, depending on the amount and a random
draw). Both are compared in [`docs/COMPARAISON_GIFT.md`](docs/COMPARAISON_GIFT.md)
([PDF](docs/COMPARAISON_GIFT.pdf)).

### Going to bed, sleep and wake-up

- **Going to bed**: `AC_YAWN` once, then `AC_WAKINGPIKACHU` frames 4 → 1 once, then frames
  3 → 1 in a loop while the going-to-bed frame is shown.
- **Sleeping**: `AC_PIKACHUSLEEPS` frames 1–3 in a loop. After 3 steps, frame 4 is shown at the
  end of the current loop and held 5 s. If 3 more steps are counted during frame 4, frame 4 of
  `AC_WAKINGPIKACHU` is shown (GIF duration), then Pikachu wakes up directly: it stays awake,
  friendship −200, back to the normal behavior. Otherwise the 1–3 loop resumes. When the steps
  stop, the step counter is reset.
- **Dragged out of bed** (the usual sleep reaction, after 15 consecutive steps then 10 more):
  same wake-up as the other themes (friendship −200), but the going-to-bed frame is drawn without
  `AC_YAWN`: `AC_WAKINGPIKACHU` frames 4 → 1, then 3 → 1 in a loop.

### Night view

From tier 300, between 20:00 and 21:00, once bath and tooth brushing are done, Pikachu shows a
night view (`nightView()`) instead of the TV / RC car / standing pose. One chance in two:

- `AC_NIGHTTIMEVIEW` in a loop; a step reaction plays `AC_FIREWORKS` once at the end of the
  current cycle, then back to the normal behavior;
- `AC_SPARKLER` frames 1–3 in a loop; a step reaction shows frame 4 for 2 s at the end of the
  current loop, then frames 1–3 again.

### Wake-up after steps (AC_WalkWakeScreen and ComeHere)

When the screen wakes up after more than `WAKE_WALK_MIN_STEPS` steps in the last
`WAKE_WALK_WINDOW_MS` and Pikachu is not asleep, the Color theme replaces the wake-up walk with
one of two animations, drawn at random (one chance in two, `wwsStartColor()` in `src/pet.cpp`):

- **`AC_WalkWakeScreen`** (virtual animation, frames of `AC_WAVE`): Pikachu enters from the right
  edge of the screen and moves left by 6 px every 40 ms (about 150 px/s) until it reaches the
  centre, playing Wave frames 1–2 in a loop. At the centre, frames 3–5 play once. The frame is
  drawn with `lcd::showColorFrameAt()`, clipped to the grid area.
- **`AC_COMEHERE`**: centred, no movement, frames 1–7 played once with the GIF durations.

At the end, `wakeColorDone()` returns to the normal behavior, as after a wake-up without steps.
The animation is stopped by `clearAll()` (menu, screen-off) or a theme change.

### After a building-block fall

In the Color theme, after the tower falls (friendship −30), Pikachu goes back to the building
blocks instead of calling `basicAnim()`.

## VTest theme

VTest uses the light palette. On the Pikachu screen it ignores the requested frame and always
plays the original **A_HAPPY1** sequence (the frames and durations of `yawnAnim()`), in
monochrome, in a loop (`VTEST_SEQ` in `src/pet.cpp`), blank frames included. The sequence is
frozen while a menu is shown and resumes where it was when you come back to the Pikachu screen.
Exception: with "likes" friendship (`St::StandLike`), VTest shows the original `A_STANDLIKE`
frames instead.

On every wake-up, VTest first plays **`AC_WalkWakeScreen`** (same movement, speed, centre and
frames as in the Color theme: Wave 1–2 while moving in from the right, then 3–5 once at the
centre), then the `VTEST_SEQ` sequence from the start. It is frozen while a menu is shown, and
stopped by the "likes" frames or a theme change.

Step reactions have no visible effect. The state machine, timers and gift reactions are those of
the Original theme.

## TODO

Color animations defined in `src/anims_color.h` but never referenced in the code of `src/*.cpp`
(comments excluded):

- [ ] AC_FALLSOVERRUN — mapping for the return from "gone", disabled.
- [ ] AC_FALLSOVERWALK — trips while walking, falls flat, gets up dizzy; could end a walk.
- [ ] AC_FRIENDLYPIKACHU — close-up, friendly.
- [ ] AC_GREETINGS — mapping for the walk-stop frame, disabled.
- [ ] AC_GRUMPYPIKACHU — former angry mapping (now `AC_PIKACHUBACK`).
- [ ] AC_PULLUPSMIDDLE — pull-ups halfway; could sit between `AC_PULLUPSLOST` and `AC_PULLUPSSUCCESS`.
- [ ] AC_SURFMIDDLE — wipes out in the water; could sit between `AC_SURFFIRSTTIME` and `AC_SURFSUCCESS`.
- [ ] AC_VERYFRIENDLYPIKACHU — mapping for "likes" looks, disabled (they show `AC_WAVING`).

`AC_VERYHAPPYPIKACHU` is still referenced in `src/pet.cpp`, but its heart-smiles mapping is
disabled, so it is never displayed. `AC_COMEHERE` and `AC_WAVE` (through `AC_WalkWakeScreen`)
are now used by the Color wake-up animation.

- [ ] `A_STANDLOVE` — choose a new Color behavior ("loves" standing is monochrome for now; the
  `wavingSteps` / `WAVING_STEPS_MS` timer in `src/pet.cpp` is no longer used by it).

## License

Creative Commons Attribution-NonCommercial 4.0 International (**CC BY-NC 4.0**). See
[LICENSE](LICENSE).

This project is a port of
[Pocket-pikachu-emulator](https://github.com/Alberto-rp/Pocket-pikachu-emulator). Check the
original project's license and reuse terms (code and animation images) before distributing.
