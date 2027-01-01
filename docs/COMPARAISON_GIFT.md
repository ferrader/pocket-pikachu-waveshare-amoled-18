# Gift system: Original theme and Color theme animations

Pocket Pikachu, Waveshare ESP32-S3 AMOLED 1.8" port. Updated on 1 January 2027 from the current source code (`src/pet.cpp`, `src/vcolor.cpp`, `src/vcolor.h`, `src/display.cpp`, `src/anims.h`, `src/anims_color.*`). Line numbers were taken from the code of 31 December 2026 and may have shifted since; function names are authoritative. Durations are in milliseconds; "BLANK" = empty screen; "mono" = original 1-bit frame (`anims.h`) drawn as is. "Color" always means the Color theme without VTest.

## 1. Reminders

| Item | Detail |
|---|---|
| Themes | "Original": `vColorTheme = false` (Dark included). "Color": `vColorTheme = true`, `vTestTheme = false`. "VTest": both true. |
| Color rendering | The original player keeps the sequence and the durations. For each frame, `showF()` (`pet.cpp:858`) asks `vColorAnim()` (`pet.cpp:498`) and `vcolor::animFor()` for the equivalent color animation, played by `colorLoop()` (`pet.cpp:534`) with its own durations. |
| No equivalent | BLANK frame or frame mapped to NONE: mono rendering. |
| Outside Pikachu's screen | No color outside `Mode::PET`: every screen of the Gift menu stays mono. |
| Gift rule in Color | `giftReaction()` (`pet.cpp:1501`) returns early (`pet.cpp:1503`) and calls `giftColorAnim()` (`pet.cpp:1487`): one color animation chosen by the amount, played once, last frame held 1.5 s longer (section 3). The original reactions are not used for gifts in Color. |
| Original and Dark | Original reactions unchanged (section 4). |
| VTest | Original reaction logic and durations (the early return excludes VTest), but Pikachu's screen only shows the original A_HAPPY1 sequence in mono, in a loop (`VTEST_SEQ`, `pet.cpp:520`), whatever the reaction. |
| Debug mode | "debug VColor" lines in `vcolor.cpp`: A_TONGUEMAD (l. 58) and A_HEARTSMILES (l. 59) are back to the original frames, and so is the finished letter (`{F_LETTER_LETTER, NONE}`, l. 19). In Color these only matter outside gifts (`heartSmiles()` and `writingLetter()` from `randomGreeting()`). |

## 2. Gift menu (Mode::GIFT)

| Function | Original: animation, frames | Color | Duration | Differences |
|---|---|---|---|---|
| `openGift()` `pet.cpp:1808`, Pikachu gone (friendship ≤ −1500) | still frame `F_GIFT_WHEREISPIKACHU` | no color mapping: mono | still until a button | none |
| `openGift()`, sleep time | still frame `F_GIFT_SLEEPING` | no color mapping: mono | still | none |
| `drawGift()` `pet.cpp:1060`, watts entry | `F_GIFT_BASE`, digits `A_GIVENWATTS_UNIT / DEC / CENT`, then `F_GIFT_GIVE` or `F_GIFT_NOTENOUFF` | no color mapping: mono, `lcd::orFrame()` | 500 ms blink; "not enough": back to the hundreds digit after 500 ms | same frames; in Color the Original palette is forced even if Dark was chosen before (`darkPalette()`, `storage.h:77`) |
| `giftInteractive()` `pet.cpp:1818` | true if friendship > −1500 and Pikachu awake | – | – | same |
| `giftGive()` `pet.cpp:1820` | friendship −100 (gift of 0) or + amount; `clearAll()`, `mode = Mode::PET`, then `giftReaction()` | – | – | same friendship and watts accounting in every theme; the reaction is drawn in PET mode |

## 3. Gift reactions in Color (giftColorAnim())

Condition: `D.vColorTheme && !vTestOn() && amount >= 0 && amount <= 999` (`pet.cpp:1503`). No random draw except for 700-999 W; the original friendship state (`originalState`) is not used.

| Amount | Color animation (`anims_color.cpp`) | Frames × duration | Animation | + hold | Total shown | Original reaction replaced (total) |
|---|---|---|---|---|---|---|
| 0 W | PresentThanks (l. 452) | 2 × 100 | 200 | 1 500 | 1 700 | `tongueAnim()` (9 500) |
| 1 to 99 W | Yawn (l. 473) | 3 × 500 | 1 500 | 1 500 | 3 000 | `yawnAnim()` (10 500) |
| 100 to 299 W | PresentThankYou (l. 451) | 3 × 500 | 1 500 | 1 500 | 3 000 | `happySteps()` (11 001) |
| 300 to 499 W | PresentHappy (l. 450) | 2 × 500 | 1 000 | 1 500 | 2 500 | hearts / backflip / letter (6 500 to 20 000) |
| 500 to 699 W | PresentVeryHappy (l. 453) | 2 × 500 | 1 000 | 1 500 | 2 500 | hearts / backflip / letter (6 500 to 20 000) |
| 700 to 999 W | PresentWink (l. 454) or VeryHappy (l. 468), `rnd(1, 2)` | 2 × 500 or 6 × 500 | 1 000 or 3 000 | 1 500 | 2 500 or 4 500 | ball, diving, flying, piano, horn (18 000 to about 44 850) |

How it runs:

1. `st = St::GiftColor`, `giftColorAc` = chosen animation, `CP.anim` reset so that it always restarts from frame 1 (`pet.cpp:1487-1490`).
2. One sequence step (`F_HEARTSMILES_STAND`, fallback only, never drawn while the color animation is shown) lasting the sum of the GIF durations + `GIFT_COLOR_TAIL_MS` = 1500 (`pet.cpp:1486`), capped at 65 535 ms.
3. `showF()` gives priority to `giftColorAc` over every other mapping; `colorRangeFor()` takes the whole animation (`pet.cpp:961`); `colorLoop()` plays frames 1 → n once and freezes the last frame (`pet.cpp:790`). The last frame is therefore shown for its normal duration + 1.5 s.
4. End of the sequence: `giftColorAc = NONE`, then `afterGreeting()` (`pet.cpp:1080`) directly, then `basicAnim()` (no activity, no greeting, no meal). There is no extra 1 / 1.5 / 2 s wait.
5. During the reaction, steps are counted without any reaction (`St::GiftColor` is not a walking state, has no case in `stepReaction()`, and the kite / dance / sleep step handling of `onStep()` only applies to their own states).

Verified against the code: the six amount ranges, the animations and the 1.5 s extension of the last frame match the expected behaviour.

## 4. Original reactions (Original, Dark, VTest)

Draw `r = rnd(1, 10)`. Thresholds: 0; < 100; < 300; < 400; < 500; < 700; < 800; < 899; rest (899 to 999). The "Color mapping" column applies when the same function is started outside gifts (`randomGreeting()`, `pet.cpp:1473`); in VTest every frame is replaced by the A_HAPPY1 loop.

| Reaction (function), amount | Original: animation, frames | Total duration | Color mapping of the function (outside gifts) |
|---|---|---|---|
| `tongueAnim()` `pet.cpp:1385`, 0 W | tongueMad, 4 frames: start 2000, tongue1-3 (500 / 1000), start 2000 | 9 500, then `afterGreeting()` | none (mono, debug); never reached in Color |
| `yawnAnim()` `pet.cpp:1378`, 1 to 99 | happy1, 4 frames, 500 to 1500 | 9 000 + 1 500 (`afterGreetingDelayed15`) | Rolling (frames 2-4 × 500 in a loop; frame 1 held 2 s after 3 steps), random greeting before tier 300 |
| `happySteps()` `pet.cpp:1400`, 100 to 299 | happy2, 3 frames; BLANK 1000 first, then 1000 per frame | 9 001 + 2 000 (`afterGreetingDelayed2`) | Dance (3 × 500) or DanceTwo (4 × 500) drawn at start, the other one after steps (random greeting, tier 300) |
| `heartSmiles(true)` `pet.cpp:1411`, 300 to 699 (depending on the draw) | heartSmiles, 3 frames, 1000 each | 7 000 + 1 000 (`afterGreetingDelayed1`) | none (mono, debug) |
| `backFlip()` `pet.cpp:1424`, 300 to 699 | backflip, 5 frames; BLANK 500 first | 6 500 | AerobicsUp (5 × 500) |
| `writingLetter()` `pet.cpp:1418`, 400 to 699 | letter, 3 frames: write1 / write2 × 600 in a loop, then letter | 16 000 + 4 000 | WritingName (4 × 500), then mono letter (debug) |
| `rollingBall()` `pet.cpp:1454`, 700 to 999 | rollingBall, 36 frames: rollingLeft1-18 × 500, BLANK 10 000, rollingRight1-18 × 500, BLANK 6 000 | 34 000 | Heading (mapped, but never reached in Color) |
| `flying()` `pet.cpp:1436`, 700 to 999 | flying, 27 frames: enter1-9 × 500, BLANK 9 000, flyAway1-18 × 500, BLANK 1 000 | 23 500 | Swing (3 × 500) |
| `diving()` `pet.cpp:1445`, 700 to 999 | diving, 17 frames: diving1-3 (1000 / 100 / 1000) in a loop for 35 s, then diving1-17 × 550, BLANK 500 | about 44 850 | Buoys (mapped, but never reached in Color) |
| `playPiano()` `pet.cpp:1430`, 800 to 999 | piano, 2 frames: BLANK 600, right / left × 600, then right / left loop 16 200 | 18 000 | Radio (2 × 500) |
| `playingHorn()` `pet.cpp:1463`, 899 to 999 (r ≥ 9) | horn, 52 frames, 46 played: hornLeft1-23 × 600, BLANK 8 000, hornRight1-23 × 600, BLANK 6 000 | 41 600 | AerobicsLeft (5 × 500) |

## 5. Distribution by amount

| Amount | Original, Dark, VTest (`giftReaction()`) | Color |
|---|---|---|
| 0 | `tongueAnim()` | PresentThanks |
| 1 to 99 | `yawnAnim()` | Yawn |
| 100 to 299 | `happySteps()` | PresentThankYou |
| 300 to 399 | r ≥ 5: `heartSmiles(true)`; otherwise `backFlip()` | PresentHappy |
| 400 to 499 | r ≤ 4 or original friendship state = 1: `heartSmiles(true)`; r ≤ 8: `backFlip()`; otherwise `writingLetter()` | PresentHappy |
| 500 to 699 | r ≤ 3: `heartSmiles(true)`; r ≤ 6: `backFlip()`; otherwise `writingLetter()` | PresentVeryHappy |
| 700 to 799 | r ≤ 4: `rollingBall()`; r ≤ 8: `diving()`; otherwise `flying()` | PresentWink or VeryHappy (1 in 2) |
| 800 to 898 | r ≤ 3: `playPiano()`; r ≤ 6: `flying()`; r ≤ 8: `diving()`; otherwise `rollingBall()` | PresentWink or VeryHappy |
| 899 to 999 | r ≤ 2: `playPiano()`; r ≤ 4: `flying()`; r ≤ 6: `diving()`; r ≤ 8: `rollingBall()`; otherwise `playingHorn()` | PresentWink or VeryHappy |

After each original reaction: `afterGreeting()`, directly or after 1 / 1.5 / 2 s, then `basicAnim()`. During a reaction, steps are counted without any reaction.

## 6. Gift-related color animations

| Color animation | Frames, durations | Current use |
|---|---|---|
| PresentThanks (`anims_color.cpp:452`) | 2, 100 / 100 | 0 W gift (Color) |
| Yawn (l. 473) | 3, 500 each | 1-99 W gift (Color); first step of the going-to-bed sequence |
| PresentThankYou (l. 451) | 3, 500 each | 100-299 W gift (Color); tongue and finished-letter mappings disabled (debug) |
| PresentHappy (l. 450) | 2, 500 / 500 | 300-499 W gift (Color) |
| PresentVeryHappy (l. 453) | 2, 500 / 500 | 500-699 W gift (Color) |
| PresentWink (l. 454) | 2, 500 / 500 | 700-999 W gift, one chance in two (Color); study answers still disabled (debug) |
| VeryHappy (l. 468) | 6, 500 each | 700-999 W gift, one chance in two (Color) |
| VeryHappyPikachu (l. 467) | 2, 500 each | not used: A_HEARTSMILES mapping disabled (debug) |
| Rolling (l. 459) | 4, 500 each | A_HAPPY1 (`yawnAnim()`), only from `randomGreeting()` in Color: frames 2-4 in a loop, frame 1 held 2 s after 3 steps |
| Dance (l. 425) / DanceTwo (l. 424) | 3 / 4, 500 each | A_HAPPY2 (`happySteps()`), only from `randomGreeting()` in Color (the 100-299 W gift does not start it) |

## 7. Reminder: lollipop and ice cream (not a gift, triggered by steps)

| Function | Original | Color | Frames shown in Color | Duration |
|---|---|---|---|---|
| `licking()` `pet.cpp:1251` | licking, 6 frames: lollypop1 / 2 or icecream1 / 2, 1000 each | Juice frames 1-3 (`vcolor.cpp:21`, range l. 119); IceCream whole (`vcolor.cpp:23`) | Juice 1 → 3; IceCream 1 → 5 | loop |
| `lickingThrow()` `pet.cpp:1257` | single frame lollypopFall or icecreamFall, 3 000 | Juice / IceCream frames 4-5 (`vcolor.cpp:22, 24, 115, 118`) | frame 4 (500), frame 5 (500), then frame 5 frozen | 2 000 in Color; 3 000 in Original and VTest |

## 8. Points to check

1. Very short reactions in Color: 1.7 to 4.5 s against 6.5 to about 45 s in Original. The 0 W gift shows PresentThanks for only 0.2 s (frames at 100 ms) before the 1.5 s hold.
2. Meaning of the 0 W gift: a gift of 0 costs 100 friendship points, but Color shows a "thanks" animation (PresentThanks), where the Original shows a tongue out.
3. Unreachable original reactions in Color: `tongueAnim()`, `diving()` and `rollingBall()` are only called by `giftReaction()`; their mappings (Buoys, Heading, and the disabled tongue entry) have no effect in Color.
4. Dead code: `giftHeartSmiles` (`pet.cpp:493`, set at l. 1413) and the VeryHappy substitution in `vColorAnim()` (`pet.cpp:514`) can no longer trigger; the comments `pet.cpp:487-492` and `vcolor.cpp:56` ("yawnAnim() (cadeau < 100)") are out of date for Color.
5. `giftColorAc` not reset on interruption: it is only cleared by the end-of-sequence callback (not by `clearAll()`); if a menu or screen-off interrupts the reaction, it keeps its value. Harmless, because `giftColorOn()` also checks `st == St::GiftColor`.
6. VTest: the original reactions run underneath (durations up to about 45 s), but the screen only shows the 9 s A_HAPPY1 loop, not synchronized with the reaction; the BLANK screens of the reactions are not shown. `VTEST_SEQ` duplicates the `yawnAnim()` steps.
7. Gift menu screens in Color: Original palette forced; readability of the `F_GIFT_NOTENOUFF` blink.
8. Threshold < 899 (Original): a gift of 899 falls into the last branch (can play `playingHorn()`); compare with the original game.
