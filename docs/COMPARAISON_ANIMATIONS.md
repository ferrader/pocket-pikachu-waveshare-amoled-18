# Animation correspondence: Original theme ↔ Color theme

Pocket Pikachu, Waveshare ESP32-S3 AMOLED 1.8" port. Updated on 1 January 2027 from the current source code (`src/pet.cpp`, `src/vcolor.cpp`, `src/vcolor.h`, `src/display.cpp`, `src/anims.h`, `src/anims_color.*`). Line numbers were taken from the code of 31 December 2026 and may have shifted since; function names are authoritative. Durations are in milliseconds; "BLANK" = empty screen; "mono" = original 1-bit frame drawn as is. "Color" always means the Color theme without VTest.

## 1. The themes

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

In the Color theme the original sequence keeps running (durations, timers, beeps). For each original frame shown, `showF()` (`pet.cpp:858`) asks `vColorAnim()` (`pet.cpp:498`) and `vcolor::animFor()` for the equivalent color animation; `colorRangeFor()` (`pet.cpp:927`) picks the frame range and `colorLoop()` (`pet.cpp:534`) plays it with its own frame durations (`colorFrameMs()`, `pet.cpp:472`). Without a match, the original frame stays in mono.

On top of this frame-by-frame mapping, the Color theme has its own behaviour in several places (section 5): going to bed, sleep and waking up, tooth brushing, the night view (`St::NightView`), building blocks, the lollipop / ice cream drop, the gift reactions (`St::GiftColor`), the kite (FishingPoke loop with a random fishing animation after steps), the A_HAPPY2 dance (Dance / DanceTwo, switched by steps), the reading activity (HulaHoop / Skipping drawn once, faster after steps), the angry standing pose (PikachuBack, section 5.14), the toast meal (EatApple, section 5.15) and the "like" standing pose (Waving, section 5.16). The "love" standing pose (A_STANDLOVE) temporarily shows the original mono frames (section 5.17).

VTest (`D.vColorTheme` and `D.vTestTheme`) uses no color animation: Pikachu's screen only shows the original A_HAPPY1 sequence in mono, in a loop (section 6).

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
| `A_FLYINGKITE` | 69: 6 kiteAux* (unused), kiteLeft1-23, kiteRight1-23, kiteLeftFast1-8, kiteRightFast1-9 | `flyKite()` (`pet.cpp:1338`) | 600; BLANK 8000 (normal) or 3000 (fast) |
| `A_YOYO` | 6: yoyo1-3, yoyoDog1-3 | `playingYoyo()` | 400; yoyo1 at the end of a round 1400 |
| `A_RADIOCONTROL` | 10: radio1-10 | `playingRC()` | 800 (radio5 and radio10: 3200); after steps: 400 (1600) |
| `A_COMPUTER` | 3: stand, lookup, tabtab | `computer()` | 1000; after steps: 500 |
| `A_SANDCASTLE` | 2: sand1, sand2 | `sandcastle()` | 2000; after steps: 500 for 6 s |
| `A_READING` | 3: sand1, sand2, nextPage | `reading()` (`pet.cpp:1276`) | 800; after steps: nextPage 1100 |
| `A_BUILDINGBLOCKS` | 5: hold, try, holdTry, shake, fall | `buildingBlocks()`, `buildingBlocksThrow()` | 1200, shaking at 125; fall 3000 |
| `A_SLEEP` | 8: goingToSleep, enteringBed, side/front/backSleep 1-2 | `sleeping()`, `sleepLoop()` | going to bed 2000 + 1000; sleep 1200 |
| `A_EATING` | 13: 3 × 3 dishes (toast, onigiri, chopsticks), 4 × angry | `eating()`, `eatingThrowTable()` | 500; anger 2000, 750, 2500 |
| `A_BRUSHTEETH` | 2: brush1, brush2 | `brushTeeth()` | 1500; after steps: 500 for 4 s |
| `A_BATH` | 6: shower1/2, showerLook, bath1/2, bathLook | `bathTime()` | 700; after steps: *Look 2000 |
| `A_WATCHTV` | 3: stand1, stand2, jump | `watchTV()` | 1000; after steps: 800 for 3 s |

The other 44 animations (`A_STATUS`, `A_SETTINGS*`, `A_GIFT`, `A_GAME*`, `A_WATTS_*`, `A_GIVENWATTS_*`, `A_CLOCK*`, `A_TOTALSTEPS_*`, `A_SETTINGSBACKUP`, `A_FINALSCREEN`, `A_RECORD*`) are used by menus, digits, the clock and the game. They are still images and are never replaced in the Color theme.

Who starts the greeting / reward functions (`randomGreeting()`, `pet.cpp:1473`): before tier 300, `yawnAnim()` (r ≤ 8) or `heartSmiles()`; tier 300 to 449, `heartSmiles()`, `happySteps()`, `writingLetter()` or `backFlip()`; tier 450, `backFlip()`, `playPiano()`, `playingHorn()` or `flying()`. `tongueAnim()`, `diving()` and `rollingBall()` are only called by `giftReaction()`, which no longer calls them in Color (section 5.9).

## 3. Color theme animations

Source: `ANIMS_COLOR[58]`, `anims_color.cpp:416-475`. All frames are 40 × 32 px unless stated otherwise. "debug": mapped in `vcolor.cpp` but disabled by the debug VColor mode (section 7). "gift": played by `giftColorAnim()` (section 5.9).

| Animation | Frames | Duration per frame | Used for |
|---|---|---|---|
| `AC_AEROBICSLEFT` | 5 | 500 | A_HORN (random greeting, tier 450) |
| `AC_AEROBICSUP` | 5 | 500 | A_BACKFLIP (random greeting) |
| `AC_ARTTIME` | 4 | 500 | A_COMPUTER (frames 1-2; 1-4 after steps) |
| `AC_BATHTIME` | 3 | 500 | A_BATH (shower, bath): frames 1-2 in a loop; frame 3 held 1 s after steps (section 5.4) |
| `AC_BRUSHTEETH` | 5 | 500 | A_BRUSHTEETH: frames 1-2 in a loop; 1-5 once after steps |
| `AC_BUOYS` | 2 | 500 | A_DIVING; never reached in Color (`diving()` is a gift reaction only) |
| `AC_COMEHERE` | 7 | 500 | wake-up after steps, drawn one chance in two with `AC_WalkWakeScreen`, frames 1-7 once (section 5.18) |
| `AC_DANCETWO` | 4 | 500 | A_HAPPY2, drawn at start (one chance in two) or after steps (section 5.11) |
| `AC_DANCE` | 3 | 500 | A_HAPPY2, drawn at start (one chance in two) or after steps (section 5.11) |
| `AC_DIGGINGDIGLETT` | 4 | 500, 500, 500, 1500 | sandcastle after steps (3 s) |
| `AC_DIGGINGSAND` | 4 | 500 | A_SANDCASTLE |
| `AC_EATAPPLE` | 4 | 500, 1000, 500, 500 | toast meal: frames 1-2 in a loop; 1-4 once after steps, then the meal ends (section 5.15) |
| `AC_FALLSOVERRUN` | 5 | 500 | not used (debug; mapped to A_BACKFROMLEFT) |
| `AC_FALLSOVERWALK` | 7 | 500 | not used |
| `AC_FIREWORKS` | 4 | 500 | night view: once after steps (NighttimeView variant) |
| `AC_FISHINGCAN` | 4 | 500, 500, 500, 1000 | kite, one of the three animations drawn after steps, played once, last frame + 1000 (section 5.10); not mapped to the fast kite frames |
| `AC_FISHINGLOST` | 5 | 500 | kite, one of the three animations drawn after steps, played once, last frame + 1000 |
| `AC_FISHINGPOKE` | 5 | 500 | A_FLYINGKITE, normal **and fast**: frames 1-2 in a loop (BLANK included); whole once, last frame + 1000, when drawn after steps |
| `AC_FRIENDLYPIKACHU` | 2 | 500 | not used |
| `AC_GREETINGS` | 5 | 500 | not used (debug; end of walk, `F_WALK_STAND` still) |
| `AC_GRUMPYPIKACHU` | 2 | 500 | not used (no longer mapped: A_STANDMAD uses PikachuBack) |
| `AC_HEADING` | 4 | 500 | A_ROLLINGBALL; never reached in Color (`rollingBall()` is a gift reaction only) |
| `AC_HULAHOOP` | 4 | 500 (250 for 3 s after steps) | A_READING, drawn once at start (one chance in two) (section 5.12) |
| `AC_ICECREAM` | 5 | 500 | ice cream (whole loop); drop: frames 4-5 once |
| `AC_JUICE` | 5 | 500 | lollipop, frames 1-3; drop: frames 4-5 once |
| `AC_MEALTIME` | 3 | 500 | chopsticks meal |
| `AC_NICETOMEETYOU` | 3 (38 × 32) | 500 | A_STANDBASIC (frame 2 still); `F_STANDBASIC_LOOK` (frames 2-3 once, then frame 3 still) |
| `AC_NIGHTTIMEVIEW` | 2 | 500 | night view (`St::NightView`), loop |
| `AC_PIKACHUBACK` | 2 | 500 | A_STANDMAD: frame 2 still, frame 1 for 2 s after steps (section 5.14); whole loop on the last frame of `backFromLeft()`; the A_STANDLEFT mapping stays disabled (debug) |
| `AC_PIKACHUSLEEPS` | 4 | 500 | A_SLEEP: frames 1-3 in a loop; frame 4 held 5 s after 3 steps |
| `AC_PIKACHUWALKS` | 3 | 500 | A_WALK (walking and end of walk) |
| `AC_POKEBALLTV` | 6 | 500 | A_WATCHTV (frames 1-2; 1-6 after steps) |
| `AC_POKEMONFOOD` | 3 | 500 | onigiri meal |
| `AC_PRESENTHAPPY` | 2 | 500 | gift 300 to 499 W |
| `AC_PRESENTTHANKYOU` | 3 | 500 | gift 100 to 299 W; the A_TONGUEMAD mapping is disabled (debug) |
| `AC_PRESENTTHANKS` | 2 | 100 | gift 0 W |
| `AC_PRESENTVERYHAPPY` | 2 | 500 | gift 500 to 699 W |
| `AC_PRESENTWINK` | 2 | 500 | gift 700 to 999 W (one chance in two); the study-answer mapping stays disabled (debug) |
| `AC_PULLUPSLOST` | 4 | 500 | A_BUILDINGBLOCKS, including the tower fall |
| `AC_PULLUPSMIDDLE` | 4 | 500 | not used |
| `AC_PULLUPSSUCCESS` | 6 | 500 | blocks after steps (once, at the end of a PullUpsLost cycle) |
| `AC_RADIO` | 2 | 500 | A_PIANO (random greeting, tier 450) |
| `AC_ROLLING` | 4 | 500 | A_HAPPY1 (`yawnAnim()`, random greeting before tier 300): frames 2-4 in a loop; frame 1 held 2 s after 3 steps (section 5.13) |
| `AC_SKIPPING` | 4 | 500 (250 for 3 s after steps) | A_READING, drawn once at start (one chance in two) (section 5.12) |
| `AC_SPARKLER` | 4 | 500 (frame 4: 2000 after steps) | night view, Sparkler variant: frames 1-3 in a loop, frame 4 after steps |
| `AC_SURFFIRSTTIME` | 3 | 500 | A_RADIOCONTROL |
| `AC_SURFMIDDLE` | 4 | 1000, 500, 500, 500 | not used |
| `AC_SURFSUCCESS` | 5 | 500 × 4, then 1500 | RC car after steps (3 s) |
| `AC_SWING` | 3 | 500 | A_FLYING (random greeting, tier 450) |
| `AC_VERYFRIENDLYPIKACHU` | 4 | 500 | not used (debug; the `standLikeLook()` frames now fall back to the A_STANDLIKE entry, Waving) |
| `AC_VERYHAPPYPIKACHU` | 2 | 500 | not used (debug; A_HEARTSMILES mapping disabled) |
| `AC_VERYHAPPY` | 6 | 500 | gift 700 to 999 W (one chance in two) |
| `AC_WAKINGPIKACHU` | 4 | 500 | going to bed (frames 4 → 1, then 3 → 1), entering bed, waking up from sleep (frame 4) |
| `AC_WAVE` | 5 | 500 | not mapped directly; its frames are used by the virtual animation `AC_WalkWakeScreen` (wake-up, Color and VTest, section 5.18) |
| `AC_WAVING` | 4 | 500 | A_STANDLIKE (`standLike()` and `standLikeLook()`): frames 1-3 in a loop; 1-4 once after steps (section 5.16). No longer used by A_STANDLOVE (mono for now, section 5.17); not used by VTest |
| `AC_WRITINGNAME` | 4 | 500 | A_LETTER (writing; random greeting, tier 300) |
| `AC_YAWN` | 3 | 500 | going to bed (once); gift 1 to 99 W |
| `AC_YOYO` | 4 | 500 | A_YOYO |

Summary: 49 color animations mapped or played (188 frames), 9 not used (35 frames). Of the 49, two (`AC_HEADING`, `AC_BUOYS`, 6 frames) are mapped but can no longer appear in Color, because their original functions are only started by `giftReaction()`; 47 animations (182 frames) can actually be seen. `src/vcolor.h` adds one virtual animation outside the generated table, `AC_WalkWakeScreen` (id 0xFE), which plays the frames of `AC_WAVE` (`VIRTUALS` table and `vcolor::sourceOf()`).

- 5 not mapped at all (19 frames): `AC_FALLSOVERWALK`, `AC_FRIENDLYPIKACHU`, `AC_GRUMPYPIKACHU`, `AC_PULLUPSMIDDLE`, `AC_SURFMIDDLE`.
- 4 not used because of the debug mode (16 frames): `AC_FALLSOVERRUN`, `AC_GREETINGS`, `AC_VERYFRIENDLYPIKACHU`, `AC_VERYHAPPYPIKACHU`.
- `AC_FISHINGCAN` is one of the three animations drawn after steps on the kite, and `AC_FISHINGPOKE` covers both the normal and the fast kite.

## 4. Mapping Original → Color

| Original | Color | Frames O → C | Duration per frame O → C |
|---|---|---|---|
| A_STANDBASIC (stand, extend) | `AC_NICETOMEETYOU` frame 2 (still) | 2 → 1 | 3000 / 1000 → still |
| A_STANDMAD (stand, extend) | `AC_PIKACHUBACK` frame 2 (still) | 2 → 1 | 3000 / 1000 → still |
| `F_STANDMAD_LOOK` (after steps) | `AC_PIKACHUBACK` frame 1 for 2 s, then frame 2 still (section 5.14) | 1 → 1 | still → 2000, then still |
| `F_STANDBASIC_LOOK` | `AC_NICETOMEETYOU` 2-3 once, then frame 3 still | 1 → 2 | still → 500, then still |
| A_STANDLIKE (`standLike()`: left, backRight, backLeft, right) | `AC_WAVING` 1-3 in a loop | 4 → 3 | 500 → 500 |
| `standLikeLook()` (lookLeft/Right, happyStand1/2, after steps) | `AC_WAVING`: the current 1-3 loop ends, then 1-4 once, then 1-3 again (section 5.16) | 4 → 4 | 600 / 2000 → 500 |
| A_STANDLOVE (tail, hello) | none (mono, temporary, section 5.17) | 6 → 0 | 333 / 500 → — |
| A_WALK (walk, end of walk) | `AC_PIKACHUWALKS` | 3 → 3 | 750 → 500 |
| A_HAPPY1 (`yawnAnim()`) | `AC_ROLLING` (2-4 loop; 1 held 2 s after 3 steps) | 4 → 4 | 500 to 1500 → 500 |
| A_HAPPY2 (`happySteps()`) | `AC_DANCE` or `AC_DANCETWO` (drawn at start, the other one after steps, section 5.11) | 3 → 3 or 4 | 1000 → 500 |
| A_TONGUEMAD | none (mono, debug) | 4 → 0 | 500 to 2000 → — |
| A_HEARTSMILES | none (mono, debug) | 3 → 0 | 1000 → — |
| A_BACKFLIP | `AC_AEROBICSUP` | 5 → 5 | 500 to 2000 → 500 |
| A_LETTER (write1/2) | `AC_WRITINGNAME` | 2 → 4 | 600 → 500 |
| `F_LETTER_LETTER` | none (mono, debug) | 1 → 0 | 4000 → — |
| A_PIANO | `AC_RADIO` | 2 → 2 | 600 → 500 |
| A_FLYING | `AC_SWING` | 27 → 3 | 500 → 500 |
| A_DIVING | `AC_BUOYS` (not reached in Color) | 17 → 2 | 100 to 1000 → 500 |
| A_ROLLINGBALL | `AC_HEADING` (whole, loop; not reached in Color) | 36 → 4 | 500 → 500 |
| A_HORN | `AC_AEROBICSLEFT` | 46 → 5 | 600 → 500 |
| A_LICKING lollypop1/2 | `AC_JUICE` 1-3 | 2 → 3 | 1000 → 500 |
| A_LICKING icecream1/2 | `AC_ICECREAM` (whole) | 2 → 5 | 1000 → 500 |
| A_LICKING lollypopFall / icecreamFall | `AC_JUICE` / `AC_ICECREAM` 4-5 once, then frame 5 still | 1 → 2 | 3000 → 500 (drop lasts 2000) |
| A_FLYINGKITE, normal (kiteLeft/Right, BLANK) | `AC_FISHINGPOKE` 1-2 in a loop, BLANK included; after steps one of FishingPoke / FishingCan / FishingLost once (section 5.10) | 46 → 2 (+ 4 or 5) | 600 and BLANK 8000 → 500 (last frame of the drawn animation + 1000) |
| A_FLYINGKITE, fast (kiteLeft/RightFast, BLANK) | same as normal: `AC_FISHINGPOKE` 1-2, same draw after steps | 17 → 2 (+ 4 or 5) | 600 and BLANK 3000 → 500 (last frame of the drawn animation + 1000) |
| A_YOYO (including yoyoDog) | `AC_YOYO` | 6 → 4 | 400 / 1400 → 500 |
| A_RADIOCONTROL | `AC_SURFFIRSTTIME` 1-3 | 10 → 3 | 800 / 3200 → 500 |
| `playingRC(true)` (after steps) | `AC_SURFSUCCESS` (3 s) | 10 → 5 | 400 / 1600 → 500 / 1500 |
| A_COMPUTER stand, lookup | `AC_ARTTIME` 1-2 | 2 → 2 | 1000 → 500 |
| `computer(true)` stand, tabtab | `AC_ARTTIME` 1-4 | 2 → 4 | 500 → 500 |
| A_SANDCASTLE | `AC_DIGGINGSAND` | 2 → 4 | 2000 → 500 |
| `sandcastle(true)` (after steps) | `AC_DIGGINGDIGLETT` (3 s) | 2 → 4 | 500 → 500 / 1500 |
| A_READING (sand1/2, nextPage) | `AC_HULAHOOP` or `AC_SKIPPING`, drawn once at start; same animation at double speed for 3 s after steps (section 5.12) | 3 → 4 | 800 / 1100 → 500 (250 after steps) |
| A_BUILDINGBLOCKS (including fall) | `AC_PULLUPSLOST` | 5 → 4 | 125 to 3000 → 500 |
| `buildingBlocksThrow()` | `AC_PULLUPSLOST`, then `AC_PULLUPSSUCCESS` once (section 5.6) | 3 → 6 | 125 to 3000 → 500 |
| A_SLEEP goingToSleep | `AC_YAWN` once, then `AC_WAKINGPIKACHU` 4 → 1, then 3 → 1 loop (section 5.1) | 1 → 3 + 4 | 2000 → 500 |
| A_SLEEP enteringBed | `AC_WAKINGPIKACHU` (whole, loop) | 1 → 4 | 1000 / 4000 → 500 |
| A_SLEEP (3 positions) | `AC_PIKACHUSLEEPS` 1-3; frame 4 after steps (section 5.2) | 6 → 4 | 1200 → 500 (frame 4: 5000) |
| A_EATING toast | `AC_EATAPPLE` 1-2 in a loop; 1-4 once after steps, then the meal ends (section 5.15) | 3 → 4 | 500 → 500 / 1000 |
| A_EATING onigiri | `AC_POKEMONFOOD` | 3 → 3 | 500 → 500 |
| A_EATING chopsticks | `AC_MEALTIME` | 3 → 3 | 500 → 500 |
| A_EATING angry (4 frames) | none (mono, on purpose) | 4 → 0 | 750 to 2500 → — |
| A_BRUSHTEETH | `AC_BRUSHTEETH` 1-2; 1-5 once after steps (section 5.4) | 2 → 5 | 1500 / 500 → 500 |
| A_BATH (shower, bath, *Look) | `AC_BATHTIME` (1-2 loop; 3 held 1 s after steps) | 6 → 3 | 700 / 2000 → 500 |
| A_WATCHTV stand1, stand2 | `AC_POKEBALLTV` 1-2 | 2 → 2 | 1000 → 500 |
| `watchTV(true)` stand1, jump | `AC_POKEBALLTV` 1-6 | 2 → 6 | 800 → 500 |
| night view (Color only) | `AC_NIGHTTIMEVIEW` / `AC_FIREWORKS`, or `AC_SPARKLER` (section 5.5) | — | — |
| gift reaction (Color only) | one of `AC_PRESENTTHANKS`, `AC_YAWN`, `AC_PRESENTTHANKYOU`, `AC_PRESENTHAPPY`, `AC_PRESENTVERYHAPPY`, `AC_PRESENTWINK` / `AC_VERYHAPPY`, once (section 5.9) | — | GIF durations, last frame + 1500 |
| A_START (hatching, Poké Ball) | none (outside `Mode::PET`) | 5 → 0 | — |
| BLANK screens of the sequences | none (empty screen), except the kite, where FishingPoke stays on screen | — | — |

## 5. Color theme behaviour

### 5.1 Going to bed (sleeping(), frame F_SLEEP_GOINGTOSLEEP)

The original sequence is unchanged: goingToSleep 2000, enteringBed 1000, then the sleep loop (`sleeping()`, `pet.cpp:1159`). In Color, `showF()` starts a dedicated sequence (`gtsPhase`, `pet.cpp:256-264`, advanced by `colorLoop()`, `pet.cpp:589`):

1. `AC_YAWN` frames 1 → 3, once (1.5 s);
2. `AC_WAKINGPIKACHU` frames 4 → 1, once, backwards;
3. `AC_WAKINGPIKACHU` frames 3 → 1 in a loop while the original frame stays on screen.

Any other `showF()` ends it. At enteringBed, WakingPikachu (from `FRAMES`) is restarted from frame 1 and played whole in a loop, then the sleep loop starts.

### 5.2 Sleep and waking up by steps (St::Sleeping, sleepLoop())

Constants `pet.cpp:358-363`; steps counted in `onStep()` (`pet.cpp:3223`), sequence in `colorLoop()` (`pet.cpp:607`).

1. The three sleeping positions all use `AC_PIKACHUSLEEPS`, frames 1-3 in a loop (`colorRangeFor()`).
2. After `SLEEP_HOLD_STEPS` = 3 steps, frame 4 is requested and shown at the end of the current 1-3 loop, alone, for `SLEEP_HOLD_MS` = 5000 ms. The step counter is reset when frame 4 appears.
3. At the end of frame 4: if at least `SLEEP_WAKE_STEPS` = 3 steps were counted since frame 4 appeared, frame 4 of `AC_WAKINGPIKACHU` is shown alone (500 ms), then Pikachu wakes up directly (`sleepColorWake()`, `pet.cpp:1662`): `clearAll()`, `isLateAwake = true`, friendship −200, `basicAnim(true, true, true, true)` (no activity, no sleep, no greeting, no meal), `consecutiveSteps = 0`. There is no goingToSleep frame and no Yawn on this path. Otherwise the 1-3 loop resumes.
4. A pause of 1 s in the steps (`stepReaction()`, `actionDelayFor()` = 1000) resets the counter; while frame 4 or WakingPikachu is shown, the usual sleep reaction is skipped. In practice the steps must still be going (last step less than 1 s before the end of frame 4) for the wake-up to happen.

Verified against the code: PikachuSleeps frame 4 after the 1-3 loop, then WakingPikachu frame 4 and a direct wake-up if 3 steps are detected during the 5 s.

### 5.3 Waking up by steps (usual sleep reaction)

When the frame-4 sequence is not running, the original reaction still applies: ≥ 15 steps in a row + 1 s → enteringBed for 4 s (Color: `AC_WAKINGPIKACHU`, whole loop); fewer than 10 more steps → back to sleep in a new position; otherwise dragged out of bed (`sleepLateWake()`, `pet.cpp:1648`): the goingToSleep frame for 2 s, then friendship −200 and `basicAnim(true, true, true, true)`. In Color this goingToSleep frame skips the Yawn (`gtsNoYawn`, `pet.cpp:1651`): `AC_WAKINGPIKACHU` 4 → 1 (exactly the 2 s), then 3 → 1 in a loop until `basicAnim()`. The screen wake-up after steps (`wake()`) has its own Color behaviour: see section 5.18.

### 5.4 Bath and tooth brushing

- Brushing (`brushTeeth()`): `AC_BRUSHTEETH` frames 1-2 in a loop. After a step reaction, the full animation (frames 1-5) is requested and played once at the end of the current 1-2 loop (`pet.cpp:691`), then the 1-2 loop resumes. Steps during the 1-5 playback are ignored. The original fast brushing (500 ms for 4 s) still runs underneath.
- Bath / shower (`bathTime()`): `AC_BATHTIME` frames 1-2 in a loop. A step reaction (`stepReaction()`, `St::BathTime`) no longer shows the "look" frames: it requests frame 3 (`bathPending`), shown alone at the end of the current 1-2 loop and held 1 s (`BATH_HOLD_MS`, `colorFrameMs()`), then the 1-2 loop resumes. Steps during frame 3 are ignored. `RANGES`: `{AC_BATHTIME, R_VCOLOR, 0, 1}` and `{AC_BATHTIME, R_VCOLOR_STEPS, 2, 2}`; reset by `clearAll()` and when `St::BathTime` is left (`bathAfterSteps()`).
- Bath and brushing done at 20:00 with tier 300 open the night view (5.5). Walking during the bath also sets both cookies (`onStep()`), so the night view follows the walk.

### 5.5 Night view (St::NightView, nightView(), pet.cpp:1233)

- Condition (`basicAnim()`, `pet.cpp:1555`): Color theme, not VTest, tier 300, bath hour (20:00-20:59), bath and brushing done in the last hour, not `justRestarted`. It replaces kite / TV / RC car / computer / greeting / standing at that hour.
- Variant drawn at each start (one chance in two): `AC_NIGHTTIMEVIEW` (2 frames, loop) or `AC_SPARKLER` (frames 1-3, loop). The original fallback frame is `F_STANDBASIC_STAND`.
- NighttimeView + steps (1 s after the last step): `AC_FIREWORKS` (4 frames, 2 s) once, at the end of the current NighttimeView cycle, then `nightFireworksDone()` → `basicAnim(no activity, no greeting)` → night view again (new draw) until 21:00, when Pikachu goes to bed. Steps during Fireworks are ignored.
- Sparkler + steps: frame 4 at the end of the current 1-3 loop, held `NIGHT_SPK_HOLD_MS` = 2000 ms, then back to frames 1-3. Steps during frame 4 are ignored. The Sparkler variant never leaves by itself.
- Not a walking state: 20 steps do not start the walking animation.

### 5.6 Building blocks

`buildingBlocksThrow()` sets `blocksPending`. When the last frame (4) of the current PullUpsLost cycle has finished, in state Busy or BuildingBlocks, `AC_PULLUPSSUCCESS` starts at frame 1 (`pet.cpp:644`), plays once (3 s, including during the FALL frame), then PullUpsLost resumes. At the end of the throw, Color goes back to `buildingBlocks()` instead of `basicAnim()` (`pet.cpp:1312`).

### 5.7 Lollipop / ice cream drop

`lickingThrow()` lasts 2000 ms in Color (3000 in Original and VTest). `AC_JUICE` / `AC_ICECREAM` frames 4-5 are played once, then frame 5 stays until the end of the sequence.

### 5.8 Standing look

A_STANDBASIC stays on frame 2 of NiceToMeetYou. After steps, `F_STANDBASIC_LOOK` plays frames 2-3 once, then frame 3 stays until the next `showF()` (3 s later `basicAnim()` → frame 2 again).

### 5.9 Gift reactions (giftReaction() pet.cpp:1501, giftColorAnim() pet.cpp:1487)

In Color (not VTest, amount 0 to 999, `pet.cpp:1503`), `giftReaction()` no longer uses the original reactions: it calls `giftColorAnim()` with one animation chosen by the amount, without any random draw except for 700-999 W:

| Amount | Animation | Frames × duration | Shown in total |
|---|---|---|---|
| 0 W | `AC_PRESENTTHANKS` | 2 × 100 | 1 700 |
| 1 to 99 W | `AC_YAWN` | 3 × 500 | 3 000 |
| 100 to 299 W | `AC_PRESENTTHANKYOU` | 3 × 500 | 3 000 |
| 300 to 499 W | `AC_PRESENTHAPPY` | 2 × 500 | 2 500 |
| 500 to 699 W | `AC_PRESENTVERYHAPPY` | 2 × 500 | 2 500 |
| 700 to 999 W | `AC_PRESENTWINK` or `AC_VERYHAPPY` (`rnd(1, 2)`) | 2 × 500 or 6 × 500 | 2 500 or 4 500 |

- `st = St::GiftColor`; the animation is played once from frame 1 (whole range, no `RANGES` entry, `pet.cpp:961`), and its last frame is frozen by `colorLoop()` (`pet.cpp:790`).
- The sequence lasts the sum of the GIF durations + `GIFT_COLOR_TAIL_MS` = 1500 ms (`pet.cpp:1486`): the last frame stays 1.5 s longer than its normal duration. The original fallback frame is `F_HEARTSMILES_STAND` (never drawn while the color animation is shown).
- At the end: `afterGreeting()` directly (no 1 / 1.5 / 2 s extra wait as in the original reactions).
- Original, Dark and VTest keep the original reactions (details in COMPARAISON_GIFT.pdf).

Verified against the code: amounts, animations and the 1.5 s extension match the expected behaviour.

### 5.10 Kite (flyKite(), normal and fast)

Code: `kiteColorOn()` / `kiteAfterSteps()` (`pet.cpp:414-419`), `vColorAnim()` (`pet.cpp:506`), `colorFrameMs()` (`pet.cpp:481`), `colorLoop()` (`pet.cpp:750-771`), `onStep()` (`pet.cpp:3235`), `stepReaction()` (`pet.cpp:1733`), `vcolor.cpp:68` and `RANGES` l. 151-152.

1. In `St::FlyKite` and `St::FlyKiteFast` (Color, not VTest), every original frame, BLANK screens included, shows `AC_FISHINGPOKE` frames 1-2 in a loop (500 + 500). The 8 s (normal) and 3 s (fast) empty screens of the original sequence are therefore not shown in Color. Normal and fast kite use the same mapping (no specific mapping of the fast frames in `animFor()`).
2. A step (`onStep()`) sets `kitePending`, only while no drawn animation is playing. At the end of the current 1-2 loop (frame 2 shown for its whole duration), one animation is drawn with equal chances (`rnd(0, 2)` over `KITE_ACS`): FishingPoke, FishingCan or FishingLost. It is played once, from frame 1, whole.
3. Its last frame is extended by `KITE_TAIL_MS` = 1000 ms: FishingPoke 4 × 500 + 1500, FishingCan 3 × 500 + 2000, FishingLost 4 × 500 + 1500, i.e. 3.5 s for each of the three.
4. At the end, back to the FishingPoke 1-2 loop without waiting for another step. Steps during the drawn animation are ignored; a new step after the return starts a new draw.
5. Step reaction (3 s without steps, `actionDelayFor()`): in Color no `clearAll()` and no empty screen; only the switch to the fast kite after 500 ms is kept (`flyKite(true)`), and the color animation continues without restarting. In the fast kite, the step reaction does nothing (no case for `St::FlyKiteFast`); the draw after steps works the same way. Original / Dark: unchanged (`clearAll()`, empty screen, fast kite after 500 ms).
6. `kitePending` / `kiteAc` are reset by `clearAll()` and as soon as the state is no longer a kite state.

Verified against the code: normal and fast kite both map to FishingPoke 1-2; the draw among the three fishing animations, the single playback and the 1 s extension of the last frame match the expected behaviour.

### 5.11 A_HAPPY2 dance (happySteps(), pet.cpp:1400)

Code: `danceAc` / `danceColorOn()` / `danceOther()` (`pet.cpp:420-450`), `vColorAnim()` (`pet.cpp:510`), `colorLoop()` (`pet.cpp:772-787`), `danceFinish()` (`pet.cpp:1395`), `onStep()` (`pet.cpp:3240`).

1. At start, `happySteps()` draws Dance (3 × 500) or DanceTwo (4 × 500), one chance in two, and plays it whole in a loop instead of Dance. The first BLANK second of the original sequence stays an empty screen.
2. A step sets `dancePending` without interrupting the animation. At the end of the current cycle (last frame shown for its whole duration) the other dance starts from its first frame. If the steps continue, the dance switches again at the end of each cycle (Dance ↔ DanceTwo).
3. End of the original sequence (9 001 ms) + the same 2 s as `afterGreetingDelayed2()`: `danceFinish()` returns to normal behaviour at once, unless a switch is pending or the dance started by a step has not finished its first cycle; in that case `danceEndWait` delays `afterGreeting()` to the end of that cycle (at most 1.5 s or 2 s more). Steps after that point are ignored.
4. A_HAPPY2 is only reached in Color through `randomGreeting()` (tier 300 to 449); the 100-299 W gift uses PresentThankYou. HappySteps is not a walking state. Original / Dark / VTest: `danceAc = NONE`, unchanged behaviour.
5. State reset by `clearAll()` and at each `happySteps()`.

Verified against the code: random Dance / DanceTwo at start and change to the other dance at the end of the current cycle after steps match the expected behaviour.

### 5.12 Reading (reading(), St::Reading, pet.cpp:1276)

Code: `readingDraw()` (`pet.cpp:452`), `READING_STEPS_MS` / `readingFastOn()` (`pet.cpp:460-468`), `colorFrameMs()` (`pet.cpp:483`), `reading(bool nextPage)` (`pet.cpp:1276-1280`), `stepReaction()` (`pet.cpp:1696-1700`), `onStep()` (`pet.cpp:3240`), same dance variables as 5.11.

1. At start (`reading()`), `readingDraw()` draws HulaHoop or Skipping (one chance in two). This is the only draw: the page turn and `reading(true)`, called 1100 ms after it, keep the same animation.
2. The drawn animation is played whole in a loop with the GIF durations (500 per frame).
3. Step reaction (1 s after the last step): `readingFast` is set, the original nextPage frame is shown, and the same color animation continues without restarting, at double speed (GIF durations halved, at least `READING_FAST_MIN_MS` = 100 ms, i.e. 250 ms per frame) for `READING_STEPS_MS` = 3000 ms. Then the normal durations come back.
4. Steps never switch the animation: `onStep()` does not set `dancePending` in `St::Reading`, and `danceEndWait` is never used for reading.
5. Reading remains a walking state: 20 steps in a row start the walk.

### 5.13 A_HAPPY1 (yawnAnim(), pet.cpp:1378)

`{A_HAPPY1, AC_ROLLING}` (`vcolor.cpp:56`) is an active line: in Color, `yawnAnim()` shows Rolling frames 2-4 (500 ms each, `RANGES` entry `{AC_ROLLING, R_VCOLOR, 1, 3}`) in a loop for the 9 s of the original sequence, then 1.5 s more until `afterGreeting()`. In Color it is only reached through `randomGreeting()` before tier 300 (the 1-99 W gift uses Yawn).

Steps (`onStep()`): after 3 steps (`ROLL_STEPS`) during the 2-4 loop, frame 1 is requested (`rollPending`) and shown alone at the end of the current loop, held 2 s (`ROLL_HOLD_MS`, `RANGES` entry `{AC_ROLLING, R_VCOLOR_STEPS, 0, 0}`), without looping. A step during frame 1 (`rollHoldStep`) ends A_HAPPY1 at once (`rollingDone()`: `clearAll()` then `afterGreeting()`, without the 1.5 s delay). Without a step, the 2-4 loop resumes and the counter is reset (3 new steps needed). Steps while frame 1 is pending are ignored. State reset by `clearAll()`, `yawnAnim()` and when `St::YawnHappy` is left (`rollAfterSteps()`).

### 5.14 Angry standing pose (standMad(), St::StandMad, pet.cpp:1095)

Code: `{A_STANDMAD, AC_PIKACHUBACK}` (`vcolor.cpp:50`), `MAD_LOOK_MS` / `madLookOn()` (`pet.cpp:313-319`), `colorLoop()` (`pet.cpp:574-584`), `colorRangeFor()` (`pet.cpp:959`), `stepReaction()` (`pet.cpp:1683-1691`).

1. In `St::StandMad` (Color, not VTest), both frames of the original loop (stand 3000, extend 1000) show frame 2 of `AC_PIKACHUBACK`, still.
2. Step reaction (`stepReaction()`): `clearAll()`, then 1 s later `madLook` is set and the original look frame `F_STANDMAD_LOOK` is shown still. In Color it shows frame 1 of PikachuBack for `MAD_LOOK_MS` = 2000 ms; `colorLoop()` then switches back to frame 2 without waiting for another original frame. `basicAnim()` follows 4 s after the reaction, as in the original.
3. `standMad()` clears `madLook`, and `madLookOn()` ends it as soon as the state is no longer `St::StandMad`.
4. The last frame of `backFromLeft()` (`F_STANDMAD_STAND`, 1000 ms, state `St::BackFromLeft`) also maps to PikachuBack, but the frame 1 / frame 2 rule is limited to `St::StandMad`: there the animation plays whole in a loop (frames 1-2, 500 each).
5. Original / Dark / VTest: unchanged (`madLook` is set in every theme but only read in Color).

### 5.15 Toast meal (eating(), St::Eating, pet.cpp:1179)

Code: `eatPending` / `eatFull` / `eatAfterSteps()` (`pet.cpp:380-391`), `colorLoop()` (`pet.cpp:733-749`), `eatAppleDone()` (`pet.cpp:1202`), `stepReaction()` (`pet.cpp:1753-1757`), `RANGES` (`vcolor.cpp:145-146`).

1. Toast meal only (EATINGTOAST / NOMNOMTOAST / NOMNOMTOAST2): `AC_EATAPPLE` frames 1-2 in a loop (500 + 1000). Onigiri (PokemonFood) and chopsticks (MealTime) are unchanged (whole animation in a loop).
2. Step reaction (1 s after the last step) with fewer than 15 steps in a row, or without table throw allowed: the full playback is requested (`eatPending`) and starts at the end of the current 1-2 loop.
3. Frames 1-4 are played once (2.5 s), then `eatAppleDone()` ends the meal: `clearAll()` and `basicAnim(true, false, true, true)` (no activity, no greeting, no meal), so the meal is not restarted. There is no friendship penalty.
4. Steps during the 1-4 playback are ignored. 15 steps or more in a row still throw the table (`eatingThrowTable()`, mono angry frames); 20 steps in a row start the walk.
5. Flags reset by `clearAll()` and as soon as the state is no longer `St::Eating`.

### 5.16 "Like" standing pose (standLike() / standLikeLook(), St::StandLike, pet.cpp:1100-1120)

Code: `{A_STANDLIKE, AC_WAVING}` (`vcolor.cpp:51`), `likeWavePending` / `likeWaveFull` / `likeWaveAfterSteps()` (`pet.cpp:392-403`), `colorLoop()` (`pet.cpp:711-732`), `colorRangeFor()` (`pet.cpp:940`), `stepReaction()` (`pet.cpp:1719-1724`), `RANGES` (`vcolor.cpp:131-132`).

1. Every A_STANDLIKE frame (the 17-step `standLike()` loop and the `standLikeLook()` look / happy frames) shows `AC_WAVING` frames 1-3 in a loop (500 each). A change of original frame does not restart it.
2. Step reaction (1 s after the last step): `standLikeLook()` runs as in the original and `likeWavePending` is set. The current 1-3 loop is not interrupted; when frame 3 has been shown for its whole duration, frames 1-4 are played once (2 s), then the 1-3 loop resumes.
3. Steps during the 1-4 playback are ignored (no restart). Several step reactions during one 1-3 loop give a single 1-4 playback.
4. Flags reset by `clearAll()` and as soon as the state is no longer `St::StandLike`. This is the same "pending" mechanism as tooth brushing (5.4) and the toast meal (5.15), not the 3 s timer (`WAVING_STEPS_MS`) used before by A_STANDLOVE.
5. VTest: `showF()` (`pet.cpp:863-869`) shows the original A_STANDLIKE frames in mono in this state (no A_HAPPY1 loop, no color).

### 5.17 "Love" standing pose (standLove() / standLoveLook(), St::StandLove, pet.cpp:1122-1138)

Temporary state, pending a new behaviour: both `vcolor.cpp` entries of A_STANDLOVE are commented out ("A_STANDLOVE : image d'origine en attendant", l. 17 for the hello frames and l. 52 for the animation). In Color, the tail loop (333 ms per frame) and the hello frames after steps (500 ms) are drawn in mono, exactly as in the Original theme. `standLoveLook()` still sets `wavingSteps` (`pet.cpp:1135`), but it has no visible effect any more, because no color animation is mapped in this state.

### 5.18 Wake-up after steps (wake(), wwsStartColor(), AC_WalkWakeScreen and ComeHere)

When the screen wakes up after more than `WAKE_WALK_MIN_STEPS` (5) steps in the last `WAKE_WALK_WINDOW_MS` (10 s), and Pikachu is not asleep, the Color theme replaces the wake-up walk (`A_WALK`) with an animation drawn at random (one chance in two, `rnd(1, 2)`), played in full (`wwsStartColor()`, after `clearAll()` and `stopPlaying = false`):

- `AC_WalkWakeScreen` (renamed from `AC_WalWakeScreen`; virtual animation defined in `src/vcolor.h`, frames of `AC_WAVE`): Pikachu starts off screen on the right and moves left by `WWS_STEP_PX` (6 px) every `WWS_STEP_MS` (40 ms), about 150 px/s, until the centre (`x = (screen width − image width) / 2`), while playing Wave frames 1-2 in a loop with the Wave durations (`RANGES` kind `R_VTEST_WALK`). At the centre, frames 3-5 play once (`R_VTEST_ARRIVED`). The frame is drawn with `lcd::showColorFrameAt()` (`src/display.cpp`), clipped to the grid area; while the image is moved, the fixed background grid is drawn and white pixels are left transparent.
- `AC_COMEHERE`: centred (`lcd::showColorFrame()`), no movement, frames 1-7 once with the GIF durations.

At the end, `wakeColorDone()` runs the normal behaviour, as after a wake-up without steps (`clearAll()`, `randomAnim` / `randomActivity` redrawn, screen-off re-armed, `basicAnim()`). The player (`WWS`, `wwsLoop()` called first by `colorLoop()`) is stopped by `clearAll()` (menu, screen-off) or a theme change; `showF()` keeps the wake-up animation on screen until it ends.

## 6. VTest theme

`showF()` (`pet.cpp:871-878`) and `colorLoop()` (`pet.cpp:535-544`): for any original frame requested on Pikachu's screen (including BLANK), VTest shows the current frame of `VTEST_SEQ` (`pet.cpp:520`), the original A_HAPPY1 sequence in mono with the durations of `yawnAnim()`, in a loop:

happyStand 1500, happyStartScream 500, scream1 1000, scream2 1500, scream1 1000, scream2 1500, scream1 1000, happyStartScream 500, happyStand 500 (9 s per loop).

The loop runs on its own clock (`VT`, `pet.cpp:525`), independent of the original sequence still running underneath; it freezes outside `Mode::PET` and resumes where it stopped. Every other behaviour (gift reactions, durations, timers) follows the Original theme; the Color-only behaviours of section 5 (kite, dance, reading, gifts, sleep, night view, angry pose, toast meal, "like" pose, bath, Rolling) are all disabled by `!vTestOn()`. Juice and Waving are not shown.

Wake-up: every `wake()` in VTest sets `wwsPending`; at the first Pikachu frame (`showF()`), `AC_WalkWakeScreen` plays first (same movement, speed, centre and Wave frames as in section 5.18: 1-2 while moving in from the right, 3-5 once at the centre), then `VTEST_SEQ` starts from its first frame (`wwsDone()`). It freezes outside `Mode::PET`, and is stopped by a theme change or by the `St::StandLike` frames. This is the only color animation VTest draws.

Exception: in `St::StandLike` (`standLike()` / `standLikeLook()`), VTest stops the A_HAPPY1 loop and shows the original A_STANDLIKE frames in mono (`showF()`, `pet.cpp:863-869`); the loop starts again from its first frame when the state changes.

Verified against the code: matches the expected behaviour.

## 7. Debug VColor mode (temporary)

In Color (not VTest), the mappings below are commented out in `vcolor.cpp` ("debug VColor" lines) or set to NONE: the original mono frames are shown. VTest is not affected (it does not use `vcolor.cpp`).

| Original | `vcolor.cpp` | Disabled color animation |
|---|---|---|
| `standLikeLook()` (lookLeft/Right, happyStand1/2) | l. 14-15 | `AC_VERYFRIENDLYPIKACHU` (the frames now fall back to the A_STANDLIKE entry: Waving) |
| `F_LETTER_LETTER` | l. 19 (NONE) | `AC_PRESENTTHANKYOU` (now used by the 100-299 W gift) |
| A_STUDY ask, answer | l. 26-29 | `AC_HEADING` (mapped to the ball), `AC_PRESENTWINK` (now used by the 700-999 W gift) |
| A_STUDY sleep1/2, awake | l. 30-31 | `AC_PIKACHUSLEEPS`, `AC_WAKINGPIKACHU` (still used by sleep) |
| A_STANDLEFT | l. 53 | `AC_PIKACHUBACK` |
| A_BACKFROMLEFT | l. 54 | `AC_FALLSOVERRUN` |
| A_TONGUEMAD (`tongueAnim()`) | l. 58 | `AC_PRESENTTHANKYOU` (now used by the 100-299 W gift) |
| A_HEARTSMILES (`heartSmiles()`) | l. 59 | `AC_VERYHAPPYPIKACHU` (no other use) |
| A_STUDY (stand) | l. 67 | `AC_WRITINGNAME` (still used by the letter) |
| `F_WALK_STAND` still (`walkingStop()`) | l. 175 | `AC_GREETINGS` (end of walk shows PikachuWalks) |

A_STANDLOVE (l. 17 and 52) is also commented out, with its own "image d'origine en attendant" comment (section 5.17); it is not a "debug VColor" line but has the same effect.

The walk (A_WALK), the angry standing pose (A_STANDMAD, PikachuBack), the "like" standing pose (A_STANDLIKE, Waving), A_HAPPY1 (Rolling), A_HAPPY2 (Dance / DanceTwo), the kite, the reading and the ball (A_ROLLINGBALL) are mapped. In practice `tongueAnim()` is not reached in Color (gift only), so only `heartSmiles()` from `randomGreeting()` (before tier 300, and tier 300-449) is visibly mono.

## 8. Points to check

- A_STANDLOVE pending: the "love" pose is mono in Color until a new behaviour is chosen; `wavingSteps`, `WAVING_STEPS_MS` and `wavingAfterSteps()` (`pet.cpp:299-308`) are now dead code for Color, and the comments `pet.cpp:299-300`, `pet.cpp:1135` and `vcolor.cpp:126-128` still describe the former Waving behaviour of A_STANDLOVE.
- Toast meal shortened by steps: in Color the 1-4 EatApple playback after steps ends the meal (`eatAppleDone()`); in Original the meal goes on until the next `basicAnim()`.
- Reading speed-up: the 3 s double-speed window starts at the step reaction (1 s after the last step), not at the first step.
- Dance end tied to the color player: when `danceEndWait` is set, the return to normal behaviour (`afterGreeting()`) only happens in `colorLoop()`. If the color animation stopped being active in PET mode at that moment (`CP.anim` reset, `lcd::colorActive()` false), Pikachu would stay in `St::HappySteps` until a menu or screen-off. Not observed in the code paths reviewed, but there is no time-out.
- Kite without empty screens: in Color the 8 s / 3 s BLANK screens of the kite become FishingPoke; this differs from the original rhythm (where the empty screen shows the kite flying away).
- Unreachable mappings in Color: `diving()`, `rollingBall()` and `tongueAnim()` are only started by `giftReaction()`, which returns early in Color. `AC_BUOYS` and `AC_HEADING` can no longer appear, and the A_TONGUEMAD debug entry has no visible effect.
- Dead code for the hearts gift: `giftHeartSmiles` and the VeryHappy substitution in `vColorAnim()` (`pet.cpp:487-493, 514`) can no longer trigger.
- Angry pose after `backFromLeft()`: the last frame of the return (`F_STANDMAD_STAND`, 1 s) shows PikachuBack whole in a loop (frames 1-2), not frame 2 still as in `standMad()`. Intended according to the comment in `pet.cpp:309-312`.
- Out-of-date comments and dead VTest code: `vcolor.cpp:56` says "yawnAnim() (cadeau < 100)", but in Color A_HAPPY1 / Rolling only comes from `randomGreeting()`; `vcolor.cpp:73` (`{A_READING, AC_HULAHOOP}`) does not mention the Skipping draw; the VTest entries of `RANGES` (`vcolor.cpp:153-161`, Juice and Waving; l. 157 still cites the removed `vTestAnim()`), `vtestSteps` / `vtestAfterSteps()` (`pet.cpp:269-275`, set at l. 1672 with the comment "Juice images 1 à 5") and the VTest part of `colorRangeFor()` (`pet.cpp:939`) are no longer used; `vcolor.cpp:134` still cites `BLOCKS_STEPS_MS`, which was removed; the comment of `danceAc` (`pet.cpp:433`) only mentions `happySteps()`, although reading uses it too.
- Duplicated sequence: `VTEST_SEQ` copies the `yawnAnim()` steps; a change to one will not follow in the other.
- Wake-up animation: `AC_WalkWakeScreen` movement and clipping (`showColorFrameAt()`) are not verified on the board. The helper `vcolor::walWakeRange()` still uses the former spelling of the name. In Color the wake-up walk is replaced, so no walk starts on wake-up even if you keep walking (the walk needs 20 new steps in a walking state).
- Rolling (A_HAPPY1) and BathTime after steps: frame 1 held 2 s after 3 steps, frame 3 held 1 s after a step reaction; not verified on the board.
- Going to bed cut short: goingToSleep lasts 2000 ms while Yawn (1.5 s) + WakingPikachu 4 → 1 (2 s) needs 3.5 s. Only frame 4 of WakingPikachu is seen (0.5 s) before enteringBed restarts WakingPikachu from frame 1.
- Waking up much easier in Color: about 3 + 3 steps without a 1 s pause wake Pikachu, against ≥ 15 then ≥ 10 steps in Original. Friendship −200 in both cases.
- Night view without an exit (Sparkler): only Fireworks calls `basicAnim()`. With Sparkler, or without steps, the night view lasts until screen-off or a menu, even after 21:00.
- Blocks without an automatic exit in Color: after a throw `buildingBlocks()` loops; Pikachu leaves only by walking, a menu or screen-off. Each throw costs 30 friendship points. `blocksPending` is set in every theme but only cleared in Color.
- Ice cream: no range for icecream1/2, so frames 4-5 (the drop) are already part of the licking loop.
- Walking beeps: PikachuWalks runs at 500 ms per frame while the beep follows the 750 ms original steps.
- Meal anger: the 4 angry frames stay mono (on purpose according to `vcolor.cpp`).

## 9. Summary: unused color animations and debug entries

Checked on 1 January 2027 against `src/anims_color.h`, `src/anims_color.cpp`, `src/vcolor.cpp` and `src/pet.cpp`. Only `pet.cpp` and `vcolor.cpp` use the `AC_*` constants; Original and Dark draw no color animation, and VTest only draws `AC_WalkWakeScreen` (Wave frames) on wake-up (section 6). No animation below is therefore used by another theme.

### 9.1 Color animations not associated with any frame in the Color theme

9 animations out of 58, 35 frames out of 223. None of them appears in an active line of `vcolor.cpp` or `pet.cpp`, except `AC_VERYHAPPYPIKACHU` (see its row).

| Color animation | Frames | Duration per frame | Why it is unused |
|---|---|---|---|
| `AC_FALLSOVERRUN` | 5 | 500 | debug: A_BACKFROMLEFT entry commented out (`vcolor.cpp:54`) |
| `AC_FALLSOVERWALK` | 7 | 500 | never mapped |
| `AC_FRIENDLYPIKACHU` | 2 | 500 | never mapped |
| `AC_GREETINGS` | 5 | 500 | debug: end-of-walk test commented out (`vcolor.cpp:175`) |
| `AC_GRUMPYPIKACHU` | 2 | 500 | never mapped (A_STANDMAD uses PikachuBack, `vcolor.cpp:50`) |
| `AC_PULLUPSMIDDLE` | 4 | 500 | never mapped |
| `AC_SURFMIDDLE` | 4 | 1000, 500, 500, 500 | never mapped |
| `AC_VERYFRIENDLYPIKACHU` | 4 | 500 | debug: `standLikeLook()` frames commented out (`vcolor.cpp:14-15`); they fall back to Waving |
| `AC_VERYHAPPYPIKACHU` | 2 | 500 | debug: A_HEARTSMILES entry commented out (`vcolor.cpp:59`); the only reference left is a comparison in `vColorAnim()` (`pet.cpp:514`) that can no longer match, so it is never drawn |

In short: 5 not mapped (19 frames), 4 unused because of the debug mode (16 frames). `AC_COMEHERE` and `AC_WAVE` are no longer in this list: they are used by the wake-up animation (section 5.18). `AC_PIKACHUBACK` is used by A_STANDMAD (section 5.14) although its A_STANDLEFT entry stays disabled.

Mapped, but not listed above because they are still associated with original frames: `AC_HEADING` (A_ROLLINGBALL) and `AC_BUOYS` (A_DIVING). They can no longer be seen in Color, because `rollingBall()` and `diving()` are only started by `giftReaction()`, which uses `giftColorAnim()` in Color. In Original, Dark and VTest those functions still run, but with the original frames, not these color animations.

### 9.2 Original frames and animations in debug mode (vcolor.cpp, "debug VColor")

14 commented-out lines (plus `F_LETTER_LETTER`, which is still active but forced to NONE), grouped below into 12 rows by original function. The two A_STANDLOVE lines (l. 17 and 52, section 5.17) are not "debug VColor" lines and are not counted here. In every case the theme draws the original mono frame instead; the color animation named in the line may still be used elsewhere.

| `vcolor.cpp` | Original frames / animation | Color animation disabled | Current state, what is shown instead | Other use of that color animation |
|---|---|---|---|---|
| l. 14-15 | `F_STANDLIKE_LOOKLEFT`, `F_STANDLIKE_LOOKRIGHT`, `F_STANDLIKE_HAPPYSTAND1`, `F_STANDLIKE_HAPPYSTAND2` (`standLikeLook()`) | `AC_VERYFRIENDLYPIKACHU` | commented out; the frames fall back to the A_STANDLIKE entry (Waving, section 5.16) | none |
| l. 19 | `F_LETTER_LETTER` (`writingLetter()`, 4 s) | `AC_PRESENTTHANKYOU` (former value) | active line set to NONE; mono finished letter after the color WritingName | 100-299 W gift (Color) |
| l. 26-27 | `F_STUDY_STUDYASKHISTORY`, …ASKMATHS, …ASKENGLISH | `AC_HEADING` | commented out; mono questions | A_ROLLINGBALL (mapped, not reachable in Color) |
| l. 28-29 | `F_STUDY_STUDYANSWERHISTORY`, …ANSWERMATHS, …ANSWERENGLISH | `AC_PRESENTWINK` | commented out; mono answers | 700-999 W gift (Color) |
| l. 30 | `F_STUDY_STUDYSLEEP1`, `F_STUDY_STUDYSLEEP2` | `AC_PIKACHUSLEEPS` | commented out; mono dozing at the desk | sleep (A_SLEEP) |
| l. 31 | `F_STUDY_STUDYAWAKE` | `AC_WAKINGPIKACHU` | commented out; mono wake-up at the desk | going to bed, entering bed, waking up |
| l. 53 | A_STANDLEFT (1 frame, blinking with BLANK) | `AC_PIKACHUBACK` | commented out; mono "Pikachu has left" frame | A_STANDMAD (Color) |
| l. 54 | A_BACKFROMLEFT (4 frames) | `AC_FALLSOVERRUN` | commented out; mono fall and dizziness | none |
| l. 58 | A_TONGUEMAD (4 frames, `tongueAnim()`) | `AC_PRESENTTHANKYOU` | commented out; would show mono tongue frames, but `tongueAnim()` is not reached in Color (0 W gift → PresentThanks) | 100-299 W gift (Color) |
| l. 59 | A_HEARTSMILES (3 frames, `heartSmiles()`) | `AC_VERYHAPPYPIKACHU` | commented out; mono hearts for the random greeting (before tier 450) | none |
| l. 67 | A_STUDY (10 frames, `study()`: studyStand and every study frame without its own entry) | `AC_WRITINGNAME` | commented out; the whole study activity is mono (with l. 26-31) | letter writing (A_LETTER) |
| l. 175 | `F_WALK_STAND` drawn still (`walkingStop()`) | `AC_GREETINGS` | commented out; the frame falls back to the A_WALK entry: PikachuWalks keeps looping after the walk stops | none |

A_HAPPY1 is not in debug mode: `{A_HAPPY1, AC_ROLLING}` (`vcolor.cpp:56`) is an active line, so `yawnAnim()` shows Rolling (whole, loop) in Color. Only VTest shows the original A_HAPPY1 frames, through `VTEST_SEQ` (section 6), which is not a "debug VColor" entry.
