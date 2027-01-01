# Pocket Pikachu – Waveshare ESP32-S3-Touch-AMOLED-1.8

A Pikachu pedometer / virtual pet running on an ESP32 board with a **Waveshare 1.8″ AMOLED**
touch screen. It is a personal port of the web emulator
[Pocket-pikachu-emulator](https://github.com/Alberto-rp/Pocket-pikachu-emulator), written in C++
with the Arduino framework and built with PlatformIO.

![Pocket Pikachu](images/IMG_20261221_203523_recadre.jpg)

## Hardware

- **Waveshare ESP32-S3-Touch-AMOLED-1.8**: ESP32-S3R8, 16 MB QIO flash, 8 MB octal PSRAM.
- **Display**: 1.8″ QSPI AMOLED, 368 × 448, CO5300 controller by default (`WS_USE_CO5300` in
  `src/board_waveshare.h`, set it to `0` for an SH8601).
- On the shared I2C bus: FT3168 touch panel, AXP2101 PMU (battery, charge), QMI8658 IMU
  (pedometer), PCF85063 RTC, TCA9554 expander, ES8311 audio codec and speaker.
- Optional LiPo battery on the board connector.

All board-specific code is isolated in `src/board_waveshare.*` (small I2C drivers written for the
project) and `src/rtc_clock.cpp`.

## How it works

The original 36 × 30 pixel LCD is drawn on the AMOLED with 10 × 10 px pixels. The firmware is a
non-blocking loop (`src/main.cpp`): each turn reads the touch panel and the BOOT button, feeds the
pedometer, runs Pikachu's state machine (`src/pet.cpp`), saves settings in NVS and manages power
and Wi-Fi.

- **Pedometer**: the QMI8658 accelerometer counts your steps; 20 steps = 1 watt, the in-game
  currency. Pikachu reacts to your steps and walks with you.
- **Virtual pet**: friendship (gone, angry, normal, likes, loves), sleep hours, meals, hygiene,
  activities, greetings and gifts, driven by the RTC time, random draws and the tiers unlocked
  by your total steps.
- **Clock menu**: time and date, alarm, timer and time zone; optional NTP sync over Wi-Fi.
- **Power saving**: ECO mode (dimming, screen off, light sleep on battery), CPU at 80 MHz while
  the screen is off.
- **Themes**: six rendering themes, chosen in the settings (see below).

## Themes

| Theme | Description |
|---|---|
| **Original** | Original monochrome frames with the light LCD palette. |
| **Remaster** | Exactly the Original theme (same sequences, durations and logic), with Pikachu's frames replaced by colorized versions where they exist (`src/anims_remaster.*`, generated from `anims_originals_color/` by `tools/gen_anims_remaster.py`; 32 animations, 330 frames). Menus, clock and counters stay monochrome. |
| **Ultimate** | At every start-up the firmware draws Remaster or Color at random (hardware entropy, `storage::drawUltimate()`) and keeps that mode for the whole session. The drawn mode is shown for 1.5 s at boot. |
| **Color** | Light palette, and Pikachu's frames replaced by four-color animations (`src/anims_color.*`, mapping in `src/vcolor.cpp`). Some sequences and gift reactions are specific to this theme (see [Color theme](#color-theme)). |
| **Dark** | Original monochrome frames with a dark AMOLED palette (black background, green pixels). Default on a fresh install. |
| **VTest** | Test theme: the Pikachu screen only plays the original **A_HAPPY1** sequence, in monochrome, in a loop (see [VTest theme](#vtest-theme)). |

### Selecting a theme

Open **Settings** (long C on the Pikachu screen), go to the **THEME** page with A / C, then press
**B** to move to the next theme. The screen is redrawn at once and the choice is saved
immediately. Cycle order:

Original → Remaster → Ultimate → Color → Dark → VTest → Original

The choice is stored in NVS (`thm`, `vcol`, `vtst`, `rmst`, `ultm` keys). With Ultimate, only
`ultm` is saved: a new mode is drawn at each start-up. A full reset (RESET ALL) keeps the theme.

## Build

Install [PlatformIO](https://platformio.org/) (CLI or the VS Code extension), then from the
project folder:

```bash
pio run
```

PlatformIO downloads the platform and the libraries on the first build. Settings from
`platformio.ini`:

| Setting | Value |
|---|---|
| Environment | `esp32s3` |
| Platform | `espressif32@8.0.0` (Arduino-ESP32 3.3.x) |
| Board | `waveshare_esp32_s3_touch_amoled_18` |
| Flash / PSRAM | `qio_opi` memory type, QIO flash, 16 MB, `default_16MB.csv` partitions |
| Build flags | `-DBOARD_HAS_PSRAM`, `-DARDUINO_USB_MODE=1` |
| Libraries | `moononournation/GFX Library for Arduino@^1.6.0`, `teddokano/RTC_NXP_Arduino@^1.1.3` |
| Pre-build script | `tools/pio_skip_lib_tests.py` (skips a library test file that does not build on ESP32-S3) |

If the `waveshare_esp32_s3_touch_amoled_18` board definition is missing on your machine, use
`board = esp32-s3-devkitc-1` with `board_upload.flash_size = 16MB`.

## Upload

Connect the board over USB-C, then:

```bash
pio run -t upload
```

The upload port is set to `/dev/ttyACM0` in `platformio.ini` (`upload_port`); change it for your
system (for example `COM3` on Windows) or remove the line to let PlatformIO detect it. If the
board is not detected, hold **BOOT** while plugging in the USB cable to enter download mode.

## Controls

The board has no A / B / C buttons: they are touch zones (`src/input.cpp`).

| Input | Action |
|---|---|
| Left third of the screen | **A**: previous / back / decrease |
| Centre third | **B**: confirm / action |
| Right third | **C**: next / increase |
| Touch held without moving | long A, long B or long C |
| Swipe | simulated step |
| **BOOT** button | click = B, long press = long B |
| **BOOT + finger on the screen for 3 s** | **RESET** (new game) |

On the Pikachu screen: **A / C** move through the menu icons (Clock, Gift, Game, Settings) and
**B** opens the item; **long B** shows the status screen (friendship, total steps); **long C**
opens Settings; **long A** goes back to Pikachu from most submenus. When the screen is off, A, B
or C wakes it up.

### Settings

Pages, browsed with A / C; B acts on the current page: DIFF LEVEL, REL DROP, SOUND, ALARM VOL,
BRIGHT, LIMITLESS, ECO, **THEME**, WIFI MODE, WIFI (read-only), RESET.

- **RESET > ALL**: B shows `SURE?`, a second B resets the game. **RESET > STEP** only resets the
  displayed step counter.
- **LIMITLESS**: no end of game; tiers use the hard-mode thresholds.

### Wi-Fi

Up to 5 saved networks, entered from a configuration web page. When no saved network is
reachable, the board opens an access point (`Pikachu`, default password set in `src/config.h`)
with the same page at `http://192.168.4.1/`. WIFI MODE: AUTO (radio on USB power only, default),
OFF or ON (also on battery above a minimum charge). Wi-Fi is used for NTP time sync.

## Features in detail

- **Friendship** drops by 100 per day when REL DROP is on and changes with gifts and some
  reactions.
- **Sleep**: Pikachu sleeps during sleep hours; steps can wake it up or drag it out of bed
  (friendship −200).
- **Meals and hygiene**: meals, tooth brushing, shower / bath, lollipop / ice cream at set hours.
- **Activities**: sandcastle, reading, building blocks, studying, kite, yo-yo, TV, RC car,
  computer, depending on the hour, random draws and unlocked tiers.
- **Gifts**: give 0 to 999 watts in the Gift menu; a gift of 0 lowers friendship by 100, any
  other amount raises it by the amount given. The reaction depends on the amount and the theme.
- **Slot machine game** that uses watts.
- **Clock**: PCF85063 RTC, alarm with a PCM "pika-pikachu" ringtone and its own volume, timer
  (1 min to 99 h 59 min), time zone UTC−12 to UTC+12 (no automatic daylight saving time).
- **Tiers**: animations unlocked by total steps, at thresholds that depend on the difficulty.
  The last threshold ends the game (unless LIMITLESS is on).

## Project layout

| Path | Content |
|---|---|
| `src/` | Firmware sources (`main.cpp`, `pet.cpp` state machine, `display.cpp`, `board_waveshare.cpp`, `storage.cpp`, `wifi_config.cpp`, etc.) |
| `src/anims.h`, `src/anims_color.*`, `src/anims_remaster.*`, `src/alarm_sound.h` | Generated data: original frames, color animations, Remaster frames, ringtone |
| `tools/` | Generators (`gen_anims.py`, `gen_anims_remaster.py`, `gen_alarm_sound.py`) and the PlatformIO pre-build script |
| `anims_colors_gifs/` | Color animations (PNG frames and GIF timings) used by the Color theme |
| `anims_originals_full/`, `anims_originals_only_pika/` | Original frames exported as PNG / PBM |
| `anims_originals_color/` | Colorized Original frames (PNG / PPM), source of the Remaster theme |
| `docs/` | Animation comparison documents (Markdown and PDF) |
| `images/` | Photo and behavior diagram |

## Documentation

- [Animation behavior diagram](images/behavior_diagram_en.svg): states and transitions of
  Pikachu's animations, theme cycle and Ultimate start-up draw.
- Original frame → color animation mapping:
  [`docs/COMPARAISON_ANIMATIONS.md`](docs/COMPARAISON_ANIMATIONS.md) ·
  [PDF](docs/COMPARAISON_ANIMATIONS.pdf)
- Gift reactions in each theme:
  [`docs/COMPARAISON_GIFT.md`](docs/COMPARAISON_GIFT.md) ·
  [PDF](docs/COMPARAISON_GIFT.pdf)

The PDFs are exported from the Markdown files with LibreOffice:
`soffice --headless --convert-to pdf --outdir docs docs/*.md`.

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

Original, Remaster, Dark and VTest keep the original reactions (tongue, A_HAPPY1, A_HAPPY2, heart smiles,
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
