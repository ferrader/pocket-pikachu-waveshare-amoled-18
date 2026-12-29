# Gift system: Original theme and Color theme animations

Pocket Pikachu, Waveshare ESP32-S3 AMOLED 1.8" port. Written on 29 December 2026 from the source code
(`src/pet.cpp`, `src/vcolor.cpp`, `src/anims.h`, `src/anims_color.*`). Line numbers refer to that code.
Durations are in milliseconds; "BLANK" = empty screen; "mono" = original 1-bit frame (`anims.h`) drawn as is.
"Color" always means the Color theme without VTest.

## 1. Reminders

| Item | Detail |
|---|---|
| Themes | "Original": `vColorTheme = false`. "Color": `vColorTheme = true`, `vTestTheme = false`. |
| Color rendering | The original player keeps the sequence and the durations. For each frame, `showF()` (`pet.cpp:658`) asks `vColorAnim()` (`pet.cpp:402`) and `vcolor::animFor()` for the equivalent color animation, played in a loop by `colorLoop()` (`pet.cpp:425`) with its own durations. |
| No equivalent | BLANK frame or frame mapped to `NONE`: mono rendering. |
| Outside Pikachu's screen | No color outside `Mode::PET`: every screen of the Gift menu stays mono. |
| Durations | The total duration of a reaction is the same in both themes. |
| Gift-specific Color rule | `giftReaction()` calls `heartSmiles(true)`; in Color, `vColorAnim()` (`pet.cpp:412`) then shows **VeryHappy** instead of VeryHappyPikachu. |
| Debug mode | "debug VColor" lines in `vcolor.cpp`. For the gift, only the finished letter of `writingLetter()` is still affected (`{F_LETTER_LETTER, NONE}`, `vcolor.cpp:19`). Tongue, yawn and ball are mapped again. |
| VTest theme | Every frame shows Waving (`vTestAnim()`, `pet.cpp:417`), gift included. Not detailed here. |

## 2. Gift menu (`Mode::GIFT`)

| Function | Original: animation, frames | Color | Duration | Differences |
|---|---|---|---|---|
| `openGift()` `pet.cpp:1511`, Pikachu gone (friendship ≤ −1500) | still frame `F_GIFT_WHEREISPIKACHU` | **no color mapping**: mono | still until a button | none |
| `openGift()`, sleep time | still frame `F_GIFT_SLEEPING` | **no color mapping**: mono | still | none |
| `drawGift()` `pet.cpp:828`, watts entry | `F_GIFT_BASE`, digits `A_GIVENWATTS_UNIT / DEC / CENT`, then `F_GIFT_GIVE` or `F_GIFT_NOTENOUFF` | **no color mapping**: mono, `lcd::orFrame()` | 500 ms blink; "not enough": back to the hundreds digit after 500 ms | same frames; in Color the Original palette is forced even if Dark was chosen before (`darkPalette()`, `storage.h:77`) |
| `giftInteractive()` `pet.cpp:1521` | true if friendship > −1500 and Pikachu awake | – | – | same |
| `giftGive()` `pet.cpp:1523` | friendship −100 (gift of 0) or + amount; `mode = Mode::PET`, then `giftReaction()` | – | – | the reaction is colorized because PET mode is restored before the call |

## 3. Gift reactions (`giftReaction()`, `pet.cpp:1229`)

Draw `r = rnd(1, 10)`. Thresholds: 0; < 100; < 300; < 400; < 500; < 700; < 800; < 899; rest (899 to 999).

| Reaction (function), amount | Original: animation, frames | Color mapping | Frames shown in Color | Total duration | Differences |
|---|---|---|---|---|---|
| `tongueAnim()` `pet.cpp:1143`, 0 W | `tongueMad`, 4 frames: start 2000, tongue1-3 (500 / 1000), start 2000 | **PresentThankYou**, 3 frames × 500 (`vcolor.cpp:58`, `anims_color.cpp:451`) | PresentThankYou 1 → 3 in a loop | 9 500, then `afterGreeting()` | a "thank you" close-up instead of a tongue out for a gift of 0 W |
| `yawnAnim()` `pet.cpp:1136`, 1 to 99 | `happy1`, 4 frames, 500 to 1500 | **Yawn**, 3 frames × 500 (`vcolor.cpp:56`, `anims_color.cpp:473`) | Yawn 1 → 3 in a loop | 9 000 + 1 500 (`afterGreetingDelayed15`) | Yawn also opens the going-to-bed sequence |
| `happySteps()` `pet.cpp:1150`, 100 to 299 | `happy2`, 3 frames; BLANK 1000 first, then 1000 per frame | **Dance**, 3 frames × 500 (`vcolor.cpp:57`) | 1 s empty, then Dance 1 → 3 in a loop | 9 001 + 2 000 (`afterGreetingDelayed2`) | Dance keeps running during the 2 s wait; not synchronized with the left / right steps |
| `heartSmiles(true)` `pet.cpp:1156`, 300 to 699 (depending on the draw) | `heartSmiles`, 3 frames, 1000 each | **VeryHappy**, 6 frames × 500 (`pet.cpp:412`, `anims_color.cpp:468`) | VeryHappy 1 → 6 in a loop (3 s cycle) | 7 000 + 1 000 (`afterGreetingDelayed1`) | **new**: full-screen face that smiles then laughs; a random greeting keeps VeryHappyPikachu (2 frames) |
| `backFlip()` `pet.cpp:1169`, 300 to 699 | `backflip`, 5 frames; BLANK 500 first | **AerobicsUp**, 5 frames × 500 (`vcolor.cpp:60`) | 0.5 s empty, then 1 → 5 in a loop (2.5 s cycle) | 6 500 | cycle not synchronized with the jump |
| `writingLetter()` `pet.cpp:1163`, 400 to 699 | `letter`, 3 frames: write1 / write2 × 600 in a loop, then letter | writing: **WritingName**, 4 frames × 500 (`vcolor.cpp:61`); letter: **none (debug)**, `{F_LETTER_LETTER, NONE}` (`vcolor.cpp:19`) | WritingName 1 → 4 for 16 s, then mono letter 4 s | 16 000 + 4 000 | color → mono switch during the reaction |
| `rollingBall()` `pet.cpp:1199`, 700 to 999 (depending on the draw) | `rollingBall`, 36 frames: rollingLeft1-18 × 500, BLANK 10 000, rollingRight1-18 × 500, BLANK 6 000 | **Heading**, 4 frames × 500 (`vcolor.cpp:65`, `anims_color.cpp:438`) | Heading 9 s, empty 10 s, Heading 9 s, empty 6 s | 34 000 | no crossing of the screen; 16 s of empty screen |
| `flying()` `pet.cpp:1181`, 700 to 999 (depending on the draw) | `flying`, 27 frames: enter1-9 × 500, BLANK 9 000, flyAway1-18 × 500, BLANK 1 000 | **Swing**, 3 frames × 500 (`vcolor.cpp:63`) | Swing 4.5 s, empty 9 s, Swing 9 s, empty 1 s | 23 500 | no crossing of the screen; 10 s of empty screen |
| `diving()` `pet.cpp:1190`, 700 to 999 (depending on the draw) | `diving`, 17 frames: diving1-3 (1000 / 100 / 1000) in a loop for 35 s, then diving1-17 × 550, BLANK 500 | **Buoys**, 2 frames × 500 (`vcolor.cpp:64`) | Buoys 1 ↔ 2 for about 44.4 s, then 0.5 s empty | about 44 850 | the 17 dive phases reduced to 2 frames |
| `playPiano()` `pet.cpp:1175`, 800 to 999 (depending on the draw) | `piano`, 2 frames: BLANK 600, right / left × 600, then right / left loop 16 200 | **Radio**, 2 frames × 500 (`vcolor.cpp:62`) | 0.6 s empty, then Radio 1 ↔ 2 | 18 000 | 500 alternation instead of 600 |
| `playingHorn()` `pet.cpp:1208`, 899 to 999 (r ≥ 9) | `horn`, 52 frames, 46 played: hornLeft1-23 × 600, BLANK 8 000, hornRight1-23 × 600, BLANK 6 000 | **AerobicsLeft**, 5 frames × 500 (`vcolor.cpp:66`, `anims_color.cpp:417`) | AerobicsLeft 13.8 s, empty 8 s, AerobicsLeft 13.8 s, empty 6 s | 41 600 | no left / right movement; 14 s of empty screen |

Distribution by amount (`giftReaction()`):

| Amount | Reaction |
|---|---|
| 0 | `tongueAnim()` |
| 1 to 99 | `yawnAnim()` |
| 100 to 299 | `happySteps()` |
| 300 to 399 | r ≥ 5: `heartSmiles(true)`; otherwise `backFlip()` |
| 400 to 499 | r ≤ 4 or original friendship state = 1: `heartSmiles(true)`; r ≤ 8: `backFlip()`; otherwise `writingLetter()` |
| 500 to 699 | r ≤ 3: `heartSmiles(true)`; r ≤ 6: `backFlip()`; otherwise `writingLetter()` |
| 700 to 799 | r ≤ 4: `rollingBall()`; r ≤ 8: `diving()`; otherwise `flying()` |
| 800 to 898 | r ≤ 3: `playPiano()`; r ≤ 6: `flying()`; r ≤ 8: `diving()`; otherwise `rollingBall()` |
| 899 to 999 | r ≤ 2: `playPiano()`; r ≤ 4: `flying()`; r ≤ 6: `diving()`; r ≤ 8: `rollingBall()`; otherwise `playingHorn()` |

After each reaction: `afterGreeting()` (`pet.cpp:848`), directly or after 1 / 1.5 / 2 s, then `basicAnim()`
(no activity, no greeting, no meal). During a reaction, steps are counted without any reaction.

## 4. Gift-related color animations

| Color animation | Frames, durations | Current use |
|---|---|---|
| VeryHappy (`anims_color.cpp:468`) | 6, 500 each | **hearts gift reaction** (`heartSmiles(true)`), Color only |
| VeryHappyPikachu (`anims_color.cpp:467`) | 2, 500 each | hearts from a random greeting (`heartSmiles()`) |
| PresentThankYou (`anims_color.cpp:451`) | 3, 500 each | **0 W gift reaction** (`tongueAnim()`); no longer used for the finished letter (debug) |
| PresentHappy (l. 450) | 2, 500 / 500 | **never used** |
| PresentThanks (l. 452) | 2, **100 / 100** | **never used** |
| PresentVeryHappy (l. 453) | 2, 500 / 500 | **never used** |
| PresentWink (l. 454) | 2, 500 / 500 | **disabled (debug)**; mapped to the study answers, unrelated to the gift |

## 5. Reminder: lollipop and ice cream (not a gift, triggered by steps)

| Function | Original | Color | Frames shown in Color | Duration |
|---|---|---|---|---|
| `licking()` `pet.cpp:1011` | `licking`, 6 frames: lollypop1 / 2 or icecream1 / 2, 1000 each | Juice frames 1-3 (`vcolor.cpp:21`, range l. 119); IceCream whole (`vcolor.cpp:23`) | Juice 1 → 3; IceCream **1 → 5** | loop |
| `lickingThrow()` `pet.cpp:1017` | single frame `lollypopFall` or `icecreamFall`, 3 000 | Juice / IceCream frames 4-5 (`vcolor.cpp:22`, `24`, `115`, `118`) | frame 4 (500), frame 5 (500), then frame 5 frozen | **2 000** in Color; 3 000 in Original and VTest |

## 6. Points to check on the board

1. Hearts gift: VeryHappy (6 frames, 3 s cycle) over 7 s + 1 s wait: the cycle restarts in the middle of the
   wait; check that the last frame shown before `basicAnim()` looks right.
2. `giftHeartSmiles` is only reset by the next `heartSmiles()` call; harmless because `vColorAnim()` also
   checks `st == St::HeartSmiles`, but worth knowing.
3. Tongue reaction: PresentThankYou ("thank you") for a gift of 0 W, which costs 100 friendship points;
   the meaning is the opposite of the original tongue out.
4. `writingLetter()`: WritingName in color, then the mono letter for 4 s; check that no color frame remains.
5. Final waits (`afterGreetingDelayed1 / 15 / 2`): in Color, Yawn, Dance and VeryHappy keep running while the
   Original stays frozen.
6. Long empty screens (`flying()` 10 s, `playingHorn()` 14 s, `rollingBall()` 16 s): screen properly cleared.
7. Desynchronization: AerobicsUp against the `backFlip()` jump, Dance against the `happySteps()` steps.
8. Gift menu screens in Color: Original palette forced; readability of the `F_GIFT_NOTENOUFF` blink.
9. Threshold `< 899`: a gift of 899 falls into the last branch (can play `playingHorn()`); compare with the
   original game.
