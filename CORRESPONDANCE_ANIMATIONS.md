# Animation correspondence: Original theme ↔ Color theme

Pocket Pikachu, Waveshare ESP32-S3 AMOLED 1.8" port. Written on 29 December 2026 from the source code
(`src/pet.cpp`, `src/vcolor.cpp`, `src/anims.h`, `src/anims_color.*`). Line numbers refer to that code.
Durations are in milliseconds; "BLANK" = empty screen; "mono" = original 1-bit frame drawn as is.
"Color" always means the Color theme without VTest.

## 1. The two themes

| Item | Original | Color |
|---|---|---|
| Selection | Settings › THEME: Original → Color → Dark → VTest | same page; `D.vColorTheme = true` ("VColor" in the code) |
| Data | `src/anims.h` / `anims.cpp` | `src/anims_color.h` / `anims_color.cpp`, sources in `anims_colors_gifs/` |
| Mapping | — | `src/vcolor.cpp`: tables `FRAMES[]`, `ANIMS_MAP[]`, `RANGES[]` |
| Size | 77 animations, 622 frames | 58 animations, 223 frames |
| Format | 36 × 30 px, 1 bit per pixel | 40 × 32 px (NiceToMeetYou: 38 × 32), 2 bits per pixel |
| Colors | LCD green: background 0x9DEE, pixel on 0x18C3, off 0x94AC (Dark: black background) | white (drawn as pixel off), black, yellow 0xFF67, brown 0x7A89 |
| Scale | 10 px pixels (360 × 300) | 9 px pixels (360 × 288) |
| Timing | duration per frame, set in each `pet.cpp` sequence | duration per frame from the GIF, played in a loop |
| Scope | every screen | Pikachu's screen only (`Mode::PET`) |

In the Color theme the original sequence keeps running (durations, timers, beeps). For each original frame
shown, `showF()` (`pet.cpp:658`) asks `vColorAnim()` (`pet.cpp:402`) and `vcolor::animFor()` for the
equivalent color animation; `colorRangeFor()` (`pet.cpp:710`) picks the frame range and `colorLoop()`
(`pet.cpp:425`) plays it with its own frame durations (`colorFrameMs()`, `pet.cpp:383`). Without a match,
the original frame stays in mono.

On top of this frame-by-frame mapping, the Color theme now has its **own behaviour** in several places
(section 5): going to bed, sleep and waking up, tooth brushing, a new night view state
(`St::NightView`) with NighttimeView / Fireworks / Sparkler, building blocks, the lollipop / ice cream drop and
the hearts gift reaction (VeryHappy).

## 2. Original theme animations (Pikachu screen)

| Animation | Frames | Function (`pet.cpp`) | Duration per frame |
|---|---|---|---|
| `A_START` | 5: words, leftGiggle, rightGigle, pop1, pop2 | `hatch()`, `pokeInit()` | hatching: BLANK 200, pop1 800, pop2 500, BLANK 1500; Poké Ball: 250 (last 1000), loop |
| `A_STANDBASIC` | 3: stand, look, extend | `standBasic()` | stand 3000, extend 1000; after steps: look still |
| `A_STANDMAD` | 3: stand, extend, look | `standMad()` | stand 3000, extend 1000; after steps: look still |
| `A_STANDLIKE` | 8: left, backRight, backLeft, right, lookLeft, lookRight, happyStand1/2 | `standLike()`, `standLikeLook()` | 500 (17 steps); after steps: look 600, happyStand 2000 |
| `A_STANDLOVE` | 6: tailLeftDown/Up, tailRightDown/Up, helloLeft/Right | `standLove()`, `standLoveLook()` | tail 333 (20 steps); after steps: hello 500 |
| `A_STANDLEFT` | 1: standLeft | `leftAnim()` | 500, alternating with BLANK 500 |
| `A_BACKFROMLEFT` | 4: fall, hit, dizzyLeft, dizzyRight | `backFromLeft()` | 500 (8 steps), then standMad.stand 1000 |
| `A_WALK` | 3: stand, walking1, walking2 | `walkingStart()`, `walkingStop()` | 750; beep on each step |
| `A_HAPPY1` | 4: happyStand, happyStartScream, scream1, scream2 | `yawnAnim()` | 500 to 1500 (9 s in total) |
| `A_HAPPY2` | 3: start, rightStep, leftStep | `happySteps()` | 1000 (BLANK 1000 first) |
| `A_TONGUEMAD` | 4: start, tongue1, tongue2, tongue3 | `tongueAnim()` | start 2000, tongue 500 / 1000 |
| `A_HEARTSMILES` | 3: stand, loveRight, loveLeft | `heartSmiles()` | 1000 (7 steps) |
| `A_BACKFLIP` | 5: stand, charge, jump1-3 | `backFlip()` | 500; stand 1500 then 2000 |
| `A_LETTER` | 3: write1, write2, letter | `writingLetter()` | write 600 for 16 s, letter 4000 |
| `A_PIANO` | 2: right, left | `playPiano()` | 600 (18 s in total) |
| `A_FLYING` | 27: enter1-9, flyAway1-18 | `flying()` | 500; BLANK 9000 and 1000 |
| `A_DIVING` | 17: diving1-17 | `diving()` | 1000 / 100 / 1000 for 35 s, then 550 |
| `A_ROLLINGBALL` | 36: rollingLeft1-18, rollingRight1-18 | `rollingBall()` | 500; BLANK 10000 and 6000 |
| `A_HORN` | 52: 6 aux* (unused), hornLeft1-23, hornRight1-23 | `playingHorn()` | 600; BLANK 8000 and 6000 |
| `A_LICKING` | 6: lollypop1/2, lollypopFall, icecream1/2, icecreamFall | `licking()`, `lickingThrow()` | 1000; drop 3000 (2000 in Color) |
| `A_STUDY` | 10: studyStand, 3 × ask, 3 × answer, studySleep1/2, studyAwake | `study()`, `studyAsk()` | stand still; ask 2500, answer 2000 to 3500; sleep 2000 |
| `A_FLYINGKITE` | 69: 6 kiteAux* (unused), kiteLeft1-23, kiteRight1-23, kiteLeftFast1-8, kiteRightFast1-9 | `flyKite()` | 600; BLANK 8000 (normal) or 3000 (fast) |
| `A_YOYO` | 6: yoyo1-3, yoyoDog1-3 | `playingYoyo()` | 400; yoyo1 at the end of a round 1400 |
| `A_RADIOCONTROL` | 10: radio1-10 | `playingRC()` | 800 (radio5 and radio10: 3200); after steps: 400 (1600) |
| `A_COMPUTER` | 3: stand, lookup, tabtab | `computer()` | 1000; after steps: 500 |
| `A_SANDCASTLE` | 2: sand1, sand2 | `sandcastle()` | 2000; after steps: 500 for 6 s |
| `A_READING` | 3: sand1, sand2, nextPage | `reading()` | 800; after steps: nextPage 1100 |
| `A_BUILDINGBLOCKS` | 5: hold, try, holdTry, shake, fall | `buildingBlocks()`, `buildingBlocksThrow()` | 1200, shaking at 125; fall 3000 |
| `A_SLEEP` | 8: goingToSleep, enteringBed, side/front/backSleep 1-2 | `sleeping()`, `sleepLoop()` | going to bed 2000 + 1000; sleep 1200 |
| `A_EATING` | 13: 3 × 3 dishes (toast, onigiri, chopsticks), 4 × angry | `eating()`, `eatingThrowTable()` | 500; anger 2000, 750, 2500 |
| `A_BRUSHTEETH` | 2: brush1, brush2 | `brushTeeth()` | 1500; after steps: 500 for 4 s |
| `A_BATH` | 6: shower1/2, showerLook, bath1/2, bathLook | `bathTime()` | 700; after steps: *Look 2000 |
| `A_WATCHTV` | 3: stand1, stand2, jump | `watchTV()` | 1000; after steps: 800 for 3 s |

The other 44 animations (`A_STATUS`, `A_SETTINGS*`, `A_GIFT`, `A_GAME*`, `A_WATTS_*`, `A_GIVENWATTS_*`,
`A_CLOCK*`, `A_TOTALSTEPS_*`, `A_SETTINGSBACKUP`, `A_FINALSCREEN`, `A_RECORD*`) are used by menus, digits,
the clock and the game. They are still images and are never replaced in the Color theme.

## 3. Color theme animations

Source: `ANIMS_COLOR[58]`, `anims_color.cpp:416-475`. All frames are 40 × 32 px unless stated otherwise.
"debug": mapped in `vcolor.cpp` but disabled by the debug VColor mode (section 6).

| Animation | Frames | Duration per frame | Used for |
|---|---|---|---|
| `AC_AEROBICSLEFT` | 5 | 500 | `A_HORN` |
| `AC_AEROBICSUP` | 5 | 500 | `A_BACKFLIP` |
| `AC_ARTTIME` | 4 | 500 | `A_COMPUTER` (frames 1-2; 1-4 after steps) |
| `AC_BATHTIME` | 3 | 500 | `A_BATH` (shower, bath and both looks) |
| `AC_BRUSHTEETH` | 5 | 500 | `A_BRUSHTEETH`: frames 1-2 in a loop; 1-5 once after steps |
| `AC_BUOYS` | 2 | 500 | `A_DIVING` |
| `AC_COMEHERE` | 7 | 500 | not used (debug; mapped to `A_STANDLIKE`) |
| `AC_DANCETWO` | 4 | 500 | not used |
| `AC_DANCE` | 3 | 500 | `A_HAPPY2` |
| `AC_DIGGINGDIGLETT` | 4 | 500, 500, 500, 1500 | sandcastle after steps (3 s) |
| `AC_DIGGINGSAND` | 4 | 500 | `A_SANDCASTLE` |
| `AC_EATAPPLE` | 4 | 500, 1000, 500, 500 | toast meal |
| `AC_FALLSOVERRUN` | 5 | 500 | not used (debug; mapped to `A_BACKFROMLEFT`) |
| `AC_FALLSOVERWALK` | 7 | 500 | not used |
| `AC_FIREWORKS` | 4 | 500 | night view: once after steps (NighttimeView variant) |
| `AC_FISHINGCAN` | 4 | 500, 500, 500, 1000 | fast kite (*Fast frames) |
| `AC_FISHINGLOST` | 5 | 500 | not used |
| `AC_FISHINGPOKE` | 5 | 500 | `A_FLYINGKITE` (normal) |
| `AC_FRIENDLYPIKACHU` | 2 | 500 | not used |
| `AC_GREETINGS` | 5 | 500 | not used (debug; end of walk, `F_WALK_STAND` still) |
| `AC_GRUMPYPIKACHU` | 2 | 500 | not used (debug; mapped to `A_STANDMAD`) |
| `AC_HEADING` | 4 | 500 | `A_ROLLINGBALL` (ball gift reaction) |
| `AC_HULAHOOP` | 4 | 500 (250 for 3 s after steps) | `A_READING` |
| `AC_ICECREAM` | 5 | 500 | ice cream (whole loop); drop: frames 4-5 once |
| `AC_JUICE` | 5 | 500 | lollipop, frames 1-3; drop: frames 4-5 once |
| `AC_MEALTIME` | 3 | 500 | chopsticks meal |
| `AC_NICETOMEETYOU` | 3 (38 × 32) | 500 | `A_STANDBASIC` (frame 2 still); `F_STANDBASIC_LOOK` (frames 2-3 once, then frame 3 still) |
| `AC_NIGHTTIMEVIEW` | 2 | 500 | night view (`St::NightView`), loop |
| `AC_PIKACHUBACK` | 2 | 500 | not used (debug; mapped to `A_STANDLEFT`) |
| `AC_PIKACHUSLEEPS` | 4 | 500 | `A_SLEEP`: frames 1-3 in a loop; frame 4 held 5 s after 3 steps |
| `AC_PIKACHUWALKS` | 3 | 500 | `A_WALK` (walking and end of walk) |
| `AC_POKEBALLTV` | 6 | 500 | `A_WATCHTV` (frames 1-2; 1-6 after steps) |
| `AC_POKEMONFOOD` | 3 | 500 | onigiri meal |
| `AC_PRESENTHAPPY` | 2 | 500 | not used |
| `AC_PRESENTTHANKYOU` | 3 | 500 | `A_TONGUEMAD` (0 W gift reaction) |
| `AC_PRESENTTHANKS` | 2 | 100 | not used |
| `AC_PRESENTVERYHAPPY` | 2 | 500 | not used |
| `AC_PRESENTWINK` | 2 | 500 | not used (debug; mapped to the 3 study answers) |
| `AC_PULLUPSLOST` | 4 | 500 | `A_BUILDINGBLOCKS`, including the tower fall |
| `AC_PULLUPSMIDDLE` | 4 | 500 | not used |
| `AC_PULLUPSSUCCESS` | 6 | 500 | blocks after steps (once, at the end of a PullUpsLost cycle) |
| `AC_RADIO` | 2 | 500 | `A_PIANO` |
| `AC_ROLLING` | 4 | 500 | not used (the ball now uses Heading) |
| `AC_SKIPPING` | 4 | 500 | not used |
| `AC_SPARKLER` | 4 | 500 (frame 4: 2000 after steps) | night view, Sparkler variant: frames 1-3 in a loop, frame 4 after steps |
| `AC_SURFFIRSTTIME` | 3 | 500 | `A_RADIOCONTROL` |
| `AC_SURFMIDDLE` | 4 | 1000, 500, 500, 500 | not used |
| `AC_SURFSUCCESS` | 5 | 500 × 4, then 1500 | RC car after steps (3 s) |
| `AC_SWING` | 3 | 500 | `A_FLYING` |
| `AC_VERYFRIENDLYPIKACHU` | 4 | 500 | not used (debug; mapped to `standLikeLook()`) |
| `AC_VERYHAPPYPIKACHU` | 2 | 500 | `A_HEARTSMILES` from a random greeting |
| `AC_VERYHAPPY` | 6 | 500 | `A_HEARTSMILES` from a gift (`heartSmiles(true)`) |
| `AC_WAKINGPIKACHU` | 4 | 500 | going to bed (frames 4 → 1, then 3 → 1), entering bed, waking up from sleep |
| `AC_WAVE` | 5 | 500 | not used |
| `AC_WAVING` | 4 | 500 | `A_STANDLOVE` (frames 1-3; 1-4 after steps); only animation of VTest |
| `AC_WRITINGNAME` | 4 | 500 | `A_LETTER` (writing) |
| `AC_YAWN` | 3 | 500 | going to bed (once); `A_HAPPY1` (yawn gift / greeting) |
| `AC_YOYO` | 4 | 500 | `A_YOYO` |

Summary: **39 color animations used (151 frames), 19 not used (72 frames).**

- 12 not used at all (45 frames): `AC_DANCETWO`, `AC_FALLSOVERWALK`, `AC_FISHINGLOST`, `AC_FRIENDLYPIKACHU`,
  `AC_PRESENTHAPPY`, `AC_PRESENTTHANKS`, `AC_PRESENTVERYHAPPY`, `AC_PULLUPSMIDDLE`, `AC_ROLLING`,
  `AC_SKIPPING`, `AC_SURFMIDDLE`, `AC_WAVE`.
- 7 not used because of the debug mode (27 frames): `AC_COMEHERE`, `AC_FALLSOVERRUN`, `AC_GREETINGS`,
  `AC_GRUMPYPIKACHU`, `AC_PIKACHUBACK`, `AC_PRESENTWINK`, `AC_VERYFRIENDLYPIKACHU`.
- Newly used since the previous document: `AC_FIREWORKS`, `AC_NIGHTTIMEVIEW`, `AC_SPARKLER`, `AC_VERYHAPPY`,
  `AC_HEADING` (ball), `AC_PRESENTTHANKYOU` (tongue), `AC_PIKACHUWALKS` (walk), `AC_YAWN` (yawn reaction).

## 4. Mapping Original → Color

| Original | Color | Frames O → C | Duration per frame O → C |
|---|---|---|---|
| `A_STANDBASIC` (stand, extend) | `AC_NICETOMEETYOU` frame 2 (still) | 2 → 1 | 3000 / 1000 → still |
| `F_STANDBASIC_LOOK` | `AC_NICETOMEETYOU` 2-3 once, then frame 3 still | 1 → 2 | still → 500, then still |
| `A_STANDLOVE` (tail) | `AC_WAVING` 1-3 | 4 → 3 | 333 → 500 |
| `standLoveLook()` (hello) | `AC_WAVING` 1-4 (3 s) | 2 → 4 | 500 → 500 |
| `A_WALK` (walk, end of walk) | `AC_PIKACHUWALKS` | 3 → 3 | 750 → 500 |
| `A_HAPPY1` | `AC_YAWN` (whole, loop) | 4 → 3 | 500 to 1500 → 500 |
| `A_HAPPY2` | `AC_DANCE` | 3 → 3 | 1000 → 500 |
| `A_TONGUEMAD` | `AC_PRESENTTHANKYOU` (whole, loop) | 4 → 3 | 500 to 2000 → 500 |
| `A_HEARTSMILES` (greeting) | `AC_VERYHAPPYPIKACHU` | 3 → 2 | 1000 → 500 |
| `A_HEARTSMILES` (gift) | `AC_VERYHAPPY` | 3 → 6 | 1000 → 500 |
| `A_BACKFLIP` | `AC_AEROBICSUP` | 5 → 5 | 500 to 2000 → 500 |
| `A_LETTER` (write1/2) | `AC_WRITINGNAME` | 2 → 4 | 600 → 500 |
| `F_LETTER_LETTER` | none (mono, debug) | 1 → 0 | 4000 → — |
| `A_PIANO` | `AC_RADIO` | 2 → 2 | 600 → 500 |
| `A_FLYING` | `AC_SWING` | 27 → 3 | 500 → 500 |
| `A_DIVING` | `AC_BUOYS` | 17 → 2 | 100 to 1000 → 500 |
| `A_ROLLINGBALL` | `AC_HEADING` (whole, loop) | 36 → 4 | 500 → 500 |
| `A_HORN` | `AC_AEROBICSLEFT` | 46 → 5 | 600 → 500 |
| `A_LICKING` lollypop1/2 | `AC_JUICE` 1-3 | 2 → 3 | 1000 → 500 |
| `A_LICKING` icecream1/2 | `AC_ICECREAM` (whole) | 2 → 5 | 1000 → 500 |
| `A_LICKING` lollypopFall / icecreamFall | `AC_JUICE` / `AC_ICECREAM` 4-5 once, then frame 5 still | 1 → 2 | 3000 → 500 (drop lasts 2000) |
| `A_FLYINGKITE` (normal) | `AC_FISHINGPOKE` | 46 → 5 | 600 → 500 |
| `A_FLYINGKITE` (fast) | `AC_FISHINGCAN` | 17 → 4 | 600 → 500 / 1000 |
| `A_YOYO` (including yoyoDog) | `AC_YOYO` | 6 → 4 | 400 / 1400 → 500 |
| `A_RADIOCONTROL` | `AC_SURFFIRSTTIME` 1-3 | 10 → 3 | 800 / 3200 → 500 |
| `playingRC(true)` (after steps) | `AC_SURFSUCCESS` (3 s) | 10 → 5 | 400 / 1600 → 500 / 1500 |
| `A_COMPUTER` stand, lookup | `AC_ARTTIME` 1-2 | 2 → 2 | 1000 → 500 |
| `computer(true)` stand, tabtab | `AC_ARTTIME` 1-4 | 2 → 4 | 500 → 500 |
| `A_SANDCASTLE` | `AC_DIGGINGSAND` | 2 → 4 | 2000 → 500 |
| `sandcastle(true)` (after steps) | `AC_DIGGINGDIGLETT` (3 s) | 2 → 4 | 500 → 500 / 1500 |
| `A_READING` (including nextPage) | `AC_HULAHOOP` | 3 → 4 | 800 → 500 (250 after steps) |
| `A_BUILDINGBLOCKS` (including fall) | `AC_PULLUPSLOST` | 5 → 4 | 125 to 3000 → 500 |
| `buildingBlocksThrow()` | `AC_PULLUPSLOST`, then `AC_PULLUPSSUCCESS` once (section 5.6) | 3 → 6 | 125 to 3000 → 500 |
| `A_SLEEP` goingToSleep | `AC_YAWN` once, then `AC_WAKINGPIKACHU` 4 → 1, then 3 → 1 loop (section 5.1) | 1 → 3 + 4 | 2000 → 500 |
| `A_SLEEP` enteringBed | `AC_WAKINGPIKACHU` (whole, loop) | 1 → 4 | 1000 / 4000 → 500 |
| `A_SLEEP` (3 positions) | `AC_PIKACHUSLEEPS` 1-3; frame 4 after steps (section 5.2) | 6 → 4 | 1200 → 500 (frame 4: 5000) |
| `A_EATING` toast | `AC_EATAPPLE` | 3 → 4 | 500 → 500 / 1000 |
| `A_EATING` onigiri | `AC_POKEMONFOOD` | 3 → 3 | 500 → 500 |
| `A_EATING` chopsticks | `AC_MEALTIME` | 3 → 3 | 500 → 500 |
| `A_EATING` angry (4 frames) | none (mono, on purpose) | 4 → 0 | 750 to 2500 → — |
| `A_BRUSHTEETH` | `AC_BRUSHTEETH` 1-2; 1-5 once after steps (section 5.4) | 2 → 5 | 1500 / 500 → 500 |
| `A_BATH` (shower, bath, *Look) | `AC_BATHTIME` | 6 → 3 | 700 / 2000 → 500 |
| `A_WATCHTV` stand1, stand2 | `AC_POKEBALLTV` 1-2 | 2 → 2 | 1000 → 500 |
| `watchTV(true)` stand1, jump | `AC_POKEBALLTV` 1-6 | 2 → 6 | 800 → 500 |
| night view (Color only) | `AC_NIGHTTIMEVIEW` / `AC_FIREWORKS`, or `AC_SPARKLER` (section 5.5) | — | — |
| `A_START` (hatching, Poké Ball) | none (outside `Mode::PET`) | 5 → 0 | — |
| BLANK screens of the sequences | none (empty screen) | — | — |

## 5. Color theme behaviour

### 5.1 Going to bed (`sleeping()`, frame `F_SLEEP_GOINGTOSLEEP`)

The original sequence is unchanged: goingToSleep 2000, enteringBed 1000, then the sleep loop. In Color,
`showF()` starts a dedicated sequence (`gtsPhase`, `pet.cpp:255-263`, advanced by `colorLoop()`):

1. `AC_YAWN` frames 1 → 3, **once** (1.5 s);
2. `AC_WAKINGPIKACHU` frames 4 → 1, **once, backwards**;
3. `AC_WAKINGPIKACHU` frames 3 → 1 in a loop while the original frame stays on screen.

Any other `showF()` ends it. At enteringBed, WakingPikachu (from `FRAMES`) is restarted from frame 1 and played
whole in a loop, then the sleep loop starts.

### 5.2 Sleep (`St::Sleeping`, `sleepLoop()`)

- The three sleeping positions all use `AC_PIKACHUSLEEPS`, **frames 1-3 in a loop** (`colorRangeFor()`).
- After `SLEEP_HOLD_STEPS` = 3 steps (`onStep()`), frame 4 is requested and shown **at the end of the current
  1-3 loop**, alone, for `SLEEP_HOLD_MS` = 5000 ms.
- At the end of frame 4: if at least `SLEEP_WAKE_STEPS` = 3 more steps were counted during it (the steps go
  on), **frame 4 of `AC_WAKINGPIKACHU`** is shown alone (500 ms), then Pikachu wakes up directly
  (`sleepColorWake()`, `pet.cpp:1380`): `isLateAwake = true`, friendship −200, `basicAnim()` with everything
  avoided. Otherwise the 1-3 loop resumes.
- When the steps stop (`stepReaction()`), the step counter is reset. While frame 4 or WakingPikachu is shown,
  the usual sleep reaction is skipped.

### 5.3 Waking up by steps (usual sleep reaction)

When the frame-4 sequence is not running, the original reaction still applies: ≥ 15 steps in a row + 1 s
→ enteringBed for 4 s (Color: `AC_WAKINGPIKACHU`, whole loop); fewer than 10 more steps → back to sleep in a
new position; otherwise **dragged out of bed** (`sleepLateWake()`, `pet.cpp:1366`): the goingToSleep frame
for 2 s, then friendship −200. In Color this goingToSleep frame skips the Yawn (`gtsNoYawn`):
`AC_WAKINGPIKACHU` 4 → 1, then 3 → 1 in a loop.

### 5.4 Bath and tooth brushing

- **Brushing** (`brushTeeth()`): `AC_BRUSHTEETH` **frames 1-2 in a loop**. After a step reaction, the full
  animation (frames 1-5) is requested and played **once at the end of the current 1-2 loop**, then the 1-2
  loop resumes. Steps during the 1-5 playback are ignored. The original fast brushing (500 ms for 4 s) still
  runs underneath.
- **Bath / shower** (`bathTime()`): `AC_BATHTIME` (3 frames) for the shower, the bath and the "look" frames
  shown after steps; no distinct rendering.
- Bath and brushing done at 20:00 with tier 300 open the night view (5.5). Walking during the bath also sets
  both cookies (`onStep()`), so the night view follows the walk.

### 5.5 Night view (`St::NightView`, `nightView()`, `pet.cpp:993`)

- **Condition** (`basicAnim()`, `pet.cpp:1272`, right after P6): Color theme, not VTest, tier 300, bath hour
  (20:00-20:59), bath **and** brushing done in the last hour, not justRestarted. It replaces kite / TV / RC car
  / computer / greeting / standing at that hour.
- **Variant drawn at each start** (one chance in two): `AC_NIGHTTIMEVIEW` (2 frames, loop) or
  `AC_SPARKLER` (frames 1-3, loop). The original fallback frame is `F_STANDBASIC_STAND`.
- **NighttimeView + steps** (1 s after the last step): `AC_FIREWORKS` (4 frames, 2 s) **once**, at the end of
  the current NighttimeView cycle, then `nightFireworksDone()` → `basicAnim(no activity, no greeting)` →
  night view again (new draw) until 21:00, when Pikachu goes to bed. Steps during Fireworks are ignored.
- **Sparkler + steps**: frame 4 at the end of the current 1-3 loop, held `NIGHT_SPK_HOLD_MS` = 2000 ms, then
  back to frames 1-3. Steps during frame 4 are ignored. The Sparkler variant never leaves by itself.
- Not an M state: 20 steps do not start the walking animation.

### 5.6 Building blocks

`buildingBlocksThrow()` sets `blocksPending`. When the last frame (4) of the current PullUpsLost cycle has
finished, in state `Busy` or `BuildingBlocks`, `AC_PULLUPSSUCCESS` starts at frame 1, plays **once** (3 s,
including during the `FALL` frame), then PullUpsLost resumes. At the end of the throw, Color goes back to
`buildingBlocks()` instead of `basicAnim()` (`pet.cpp:1070`).

### 5.7 Lollipop / ice cream drop

`lickingThrow()` lasts **2000 ms** in Color (3000 in Original and VTest). `AC_JUICE` / `AC_ICECREAM` frames 4-5
are played once, then frame 5 stays until the end of the sequence.

### 5.8 Standing look

`A_STANDBASIC` stays on frame 2 of NiceToMeetYou. After steps, `F_STANDBASIC_LOOK` plays frames 2-3 once, then
frame 3 stays until the next `showF()` (3 s later `basicAnim()` → frame 2 again).

### 5.9 Gift reaction with hearts

`giftReaction()` calls `heartSmiles(true)` (300 to 699 W, depending on the draw); `vColorAnim()`
(`pet.cpp:412`) then shows `AC_VERYHAPPY` (6 frames, 3 s loop) instead of `AC_VERYHAPPYPIKACHU`. A hearts
animation started by `randomGreeting()` keeps VeryHappyPikachu. Details in `COMPARAISON_CADEAU.pdf`.

## 6. Debug VColor mode (temporary)

In Color (not VTest), the mappings below are commented out in `vcolor.cpp` ("debug VColor" lines) or set to
`NONE`: the original mono frames are shown. VTest is not affected.

| Original | `vcolor.cpp` | Disabled color animation |
|---|---|---|
| `standLikeLook()` (lookLeft/Right, happyStand1/2) | l. 14-15 | `AC_VERYFRIENDLYPIKACHU` |
| `F_LETTER_LETTER` | l. 19 (`NONE`) | `AC_PRESENTTHANKYOU` (still used by the tongue reaction) |
| `A_STUDY` ask, answer | l. 26-29 | `AC_HEADING` (still used by the ball), `AC_PRESENTWINK` |
| `A_STUDY` sleep1/2, awake | l. 30-31 | `AC_PIKACHUSLEEPS`, `AC_WAKINGPIKACHU` (still used by sleep) |
| `A_STANDMAD` | l. 50 | `AC_GRUMPYPIKACHU` |
| `A_STANDLIKE` | l. 51 | `AC_COMEHERE` |
| `A_STANDLEFT` | l. 53 | `AC_PIKACHUBACK` |
| `A_BACKFROMLEFT` | l. 54 | `AC_FALLSOVERRUN` |
| `A_STUDY` (stand) | l. 67 | `AC_WRITINGNAME` (still used by the letter) |
| `F_WALK_STAND` still (`walkingStop()`) | l. 162 | `AC_GREETINGS` (end of walk now shows PikachuWalks) |

The walk (`A_WALK`), yawn (`A_HAPPY1`), tongue (`A_TONGUEMAD`) and ball (`A_ROLLINGBALL`) are mapped again.

## 7. Points to check

- **Going to bed cut short**: goingToSleep lasts 2000 ms while Yawn (1.5 s) + WakingPikachu 4 → 1 (2 s) needs
  3.5 s. Only frame 4 of WakingPikachu is seen (0.5 s) before enteringBed restarts WakingPikachu from frame 1;
  the 3 → 1 loop is never reached at bedtime.
- **Waking up much easier in Color**: about 3 + 3 steps without a 1 s pause wake Pikachu (frame 4, then
  WakingPikachu, `sleepColorWake()`), against ≥ 15 then ≥ 10 steps in Original. Friendship −200 in both cases.
- **Night view without an exit (Sparkler)**: only Fireworks calls `basicAnim()`. With Sparkler, or without
  steps, the night view lasts until screen-off or a menu, even after 21:00 (no hourly re-evaluation).
- **Blocks without an automatic exit in Color**: after a throw `buildingBlocks()` loops and ignores
  `stopPlaying`; Pikachu leaves only by walking, a menu or screen-off. Each throw costs 30 friendship points.
- **`blocksPending` in Original / VTest**: set in every theme but only cleared in Color.
- **Ice cream**: no range for icecream1/2, so frames 4-5 (the drop) are already part of the licking loop.
- **Walking beeps**: PikachuWalks runs at 500 ms per frame while the beep follows the 750 ms original steps.
- **Out-of-date comments**: the VTest Juice entries
  (`vcolor.cpp:119-120`, `141-143`) are no longer reached (VTest shows Waving); `vcolor.cpp:91` speaks of a
  "loop" on frames 2-3, played once; `vcolor.cpp:132` still cites `BLOCKS_STEPS_MS`, which was removed.
- **Meal anger**: the 4 angry frames stay mono (on purpose according to `vcolor.cpp`).
- **PresentThanks**: the only GIF at 100 ms per frame; check it before using it.
