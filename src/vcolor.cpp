// Thème VColor : table des correspondances image d'origine -> animation couleur (voir vcolor.h).
#include "vcolor.h"
#include "anims.h"
#include "anims_color.h"

namespace vcolor {
namespace {
// Images particulières (prioritaires sur la table par animation ci-dessous).
struct FrameMap { uint16_t f; uint8_t ac; };
const FrameMap FRAMES[] = {
  // Debout, amitié normale : regard vers le joueur après des pas -> gros plan « normal »
  {F_STANDBASIC_LOOK, AC_NICETOMEETYOU},   // images 2 à 3 (voir RANGES)
  // Amitié « like » : regard gauche / droite puis contentement
  // debug VColor (image d'origine) : {F_STANDLIKE_LOOKLEFT, AC_VERYFRIENDLYPIKACHU}, {F_STANDLIKE_LOOKRIGHT, AC_VERYFRIENDLYPIKACHU},
  // debug VColor (image d'origine) : {F_STANDLIKE_HAPPYSTAND1, AC_VERYFRIENDLYPIKACHU}, {F_STANDLIKE_HAPPYSTAND2, AC_VERYFRIENDLYPIKACHU},
  // Amitié « love » : salut
  // A_STANDLOVE : image d'origine en attendant (était {F_STANDLOVE_HELLOLEFT, AC_WAVING}, {F_STANDLOVE_HELLORIGHT, AC_WAVING})
  // Lettre terminée, montrée au joueur
  {F_LETTER_LETTER, NONE},   // debug VColor : image d'origine monochrome (était AC_PRESENTTHANKYOU)
  // Sucette / glace
  {F_LICKING_LOLLYPOP1, AC_JUICE}, {F_LICKING_LOLLYPOP2, AC_JUICE},
  {F_LICKING_LOLLYPOPFALL, AC_JUICE},   // chute de la sucette : images 4 à 5 (voir RANGES)
  {F_LICKING_ICECREAM1, AC_ICECREAM}, {F_LICKING_ICECREAM2, AC_ICECREAM},
  {F_LICKING_ICECREAMFALL, AC_ICECREAM},   // chute de la glace : images 4 à 5 (voir RANGES)
  // Études
  // debug VColor (image d'origine) : {F_STUDY_STUDYASKHISTORY, AC_HEADING}, {F_STUDY_STUDYASKMATHS, AC_HEADING},
  // debug VColor (image d'origine) : {F_STUDY_STUDYASKENGLISH, AC_HEADING},
  // debug VColor (image d'origine) : {F_STUDY_STUDYANSWERHISTORY, AC_PRESENTWINK}, {F_STUDY_STUDYANSWERMATHS, AC_PRESENTWINK},
  // debug VColor (image d'origine) : {F_STUDY_STUDYANSWERENGLISH, AC_PRESENTWINK},
  // debug VColor (image d'origine) : {F_STUDY_STUDYSLEEP1, AC_PIKACHUSLEEPS}, {F_STUDY_STUDYSLEEP2, AC_PIKACHUSLEEPS},
  // debug VColor (image d'origine) : {F_STUDY_STUDYAWAKE, AC_WAKINGPIKACHU},
  // Cubes : la tour tombe
  {F_BUILDINGBLOCKS_FALL, AC_PULLUPSLOST},
  // Sommeil : coucher (bâillement), entrée au lit / réveillé par des pas
  {F_SLEEP_GOINGTOSLEEP, AC_YAWN},
  {F_SLEEP_ENTERINGBED, AC_WAKINGPIKACHU},
  // Repas : un plat par aliment (colère / table renversée : images d'origine)
  {F_EATING_EATINGTOAST, AC_EATAPPLE}, {F_EATING_NOMNOMTOAST, AC_EATAPPLE},
  {F_EATING_NOMNOMTOAST2, AC_EATAPPLE},
  {F_EATING_EATINGONIGIRI, AC_POKEMONFOOD}, {F_EATING_NONOMONIGIRI, AC_POKEMONFOOD},
  {F_EATING_NONOMONIGIRI2, AC_POKEMONFOOD},
  {F_EATING_EATINGCHOPSTICKS, AC_MEALTIME}, {F_EATING_NOMNOMCHOPSTICKS, AC_MEALTIME},
  {F_EATING_NOMNOMCHOPSTICKS2, AC_MEALTIME},
};

// Animation d'origine (A_*) -> animation couleur, pour toutes ses autres images.
struct AnimMap { uint16_t a; uint8_t ac; };
const AnimMap ANIMS_MAP[] = {
  {A_STANDBASIC, AC_NICETOMEETYOU},      // debout, amitié normale (image 2 fixe, voir RANGES)
  {A_STANDMAD, AC_PIKACHUBACK},          // debout, fâché (standMad() et regard F_STANDMAD_LOOK après pas) : image 2 fixe, image 1 après pas (pet.cpp)
  {A_STANDLIKE, AC_WAVING},              // debout, amitié « like » (standLike() / standLikeLook()) : 1 à 3, 1 à 4 une fois après pas (likeWave* de pet.cpp)
  // A_STANDLOVE : image d'origine en attendant (était {A_STANDLOVE, AC_WAVING}, debout, amitié « love », queue qui remue)
  // debug VColor (image d'origine) : {A_STANDLEFT, AC_PIKACHUBACK},         // Pikachu est parti (clignote avec l'écran vide)
  // debug VColor (image d'origine) : {A_BACKFROMLEFT, AC_FALLSOVERRUN},     // retour : chute, étourdi
  {A_WALK, AC_PIKACHUWALKS},             // marche (walkingStart() : STAND / WALKING1 / WALKING2)
  {A_HAPPY1, AC_ROLLING},                // yawnAnim() (cadeau < 100) : Rolling 2 à 4 en boucle, 1 seule 2 s après 3 pas (voir RANGES)
  {A_HAPPY2, AC_DANCE},                  // happySteps() : Dance ou DanceTwo au hasard, l'autre après pas (danceAc de pet.cpp)
  // debug VColor (image d'origine) : {A_TONGUEMAD, AC_PRESENTTHANKYOU},     // tongueAnim() (cadeau de 0) : PresentThankYou entière en boucle
  // debug VColor (image d'origine) : {A_HEARTSMILES, AC_VERYHAPPYPIKACHU},  // heartSmiles()
  {A_BACKFLIP, AC_AEROBICSUP},           // backFlip()
  {A_LETTER, AC_WRITINGNAME},            // writingLetter() (écriture)
  {A_PIANO, AC_RADIO},                   // playPiano()
  {A_FLYING, AC_SWING},                  // flying()
  {A_DIVING, AC_BUOYS},                  // diving()
  {A_ROLLINGBALL, AC_HEADING},           // rollingBall() : Heading entière en boucle (BLANK : écran vide)
  {A_HORN, AC_AEROBICSLEFT},             // playingHorn()
  // debug VColor (image d'origine) : {A_STUDY, AC_WRITINGNAME},             // study() (au bureau)
  {A_FLYINGKITE, AC_FISHINGPOKE},        // flyKite() normal et rapide (voir RANGES et kiteColorOn() de pet.cpp)
  {A_YOYO, AC_YOYO},                     // playingYoyo()
  {A_RADIOCONTROL, AC_SURFFIRSTTIME},    // playingRC() (après pas : AC_SURFSUCCESS, voir RANGES)
  {A_COMPUTER, AC_ARTTIME},              // computer()
  {A_SANDCASTLE, AC_DIGGINGSAND},        // sandcastle() (après pas : DiggingDiglett, voir showF())
  {A_READING, AC_HULAHOOP},              // reading()
  {A_BUILDINGBLOCKS, AC_PULLUPSLOST},    // buildingBlocks() (après pas : AC_PULLUPSSUCCESS, voir RANGES)
  {A_SLEEP, AC_PIKACHUSLEEPS},           // sleeping()
  {A_BRUSHTEETH, AC_BRUSHTEETH},         // brushTeeth()
  {A_BATH, AC_BATHTIME},                 // bathTime() (douche et bain)
  {A_WATCHTV, AC_POKEBALLTV},            // watchTV()
};

// Plages d'images (indices 0-based inclusifs : image 1 = 0) jouées dans l'animation couleur
// pour une image d'origine donnée. Image absente : toute l'animation, sauf si une autre image
// de la séquence en cours (même animation couleur) a une plage (voir showF() de pet.cpp).
// kind : thème et cas de l'entrée (VColor sans / après détection de pas, ou VTest sans /
// après détection de pas).
enum : uint8_t { R_VCOLOR, R_VTEST_NORMAL, R_VTEST_STEPS, R_VCOLOR_STEPS,
                 R_VTEST_WALK, R_VTEST_ARRIVED };   // AC_WalkWakeScreen : déplacement / au centre
constexpr uint16_t ANY_F = 0xFFFE;   // toute image d'origine (y compris BLANK en VTest)
struct FrameRangeMap { uint16_t f; uint8_t ac; uint8_t kind; uint8_t first, last; };
const FrameRangeMap RANGES[] = {
  // Debout, amitié normale (A_STANDBASIC : STAND / EXTEND) : image 2 fixe de NiceToMeetYou ;
  // regard après des pas (F_STANDBASIC_LOOK) : boucle sur les images 2 à 3.
  {F_STANDBASIC_STAND, AC_NICETOMEETYOU, R_VCOLOR, 1, 1},
  {F_STANDBASIC_EXTEND, AC_NICETOMEETYOU, R_VCOLOR, 1, 1},
  {F_STANDBASIC_LOOK, AC_NICETOMEETYOU, R_VCOLOR, 1, 2},
  // watchTV() normale (STAND1/STAND2) : images 1 à 2 de PokeBallTV.
  // F_WATCHTV_STAND1 est commune aux deux séquences : plage prise dans la séquence.
  {F_WATCHTV_STAND2, AC_POKEBALLTV, R_VCOLOR, 0, 1},
  // watchTV(true) après détection de pas (STAND1/JUMP) : images 1 à 6 de PokeBallTV.
  {F_WATCHTV_JUMP, AC_POKEBALLTV, R_VCOLOR, 0, 5},
  // computer() normale (STAND/LOOKUP) : images 1 à 2 d'ArtTime.
  // F_COMPUTER_STAND est commune aux deux séquences : plage prise dans la séquence.
  {F_COMPUTER_LOOKUP, AC_ARTTIME, R_VCOLOR, 0, 1},
  // computer(true) après détection de pas (STAND/TABTAB) : images 1 à 4 d'ArtTime.
  {F_COMPUTER_TABTAB, AC_ARTTIME, R_VCOLOR, 0, 3},
  // sandcastle(true) après détection de pas (SAND1/SAND2, mêmes images que la version
  // normale) : images 1 à 4 de DiggingDiglett (choisie par showF() de pet.cpp pendant
  // SAND_STEPS_MS). La version normale garde DiggingSand entière (pas d'entrée).
  {F_SANDCASTLE_SAND1, AC_DIGGINGDIGLETT, R_VCOLOR, 0, 3},
  {F_SANDCASTLE_SAND2, AC_DIGGINGDIGLETT, R_VCOLOR, 0, 3},
  // Juice (sucette LOLLYPOP1/2, seules images associées à AC_JUICE en VColor) : images 1 à 3.
  // L'entrée « après pas » n'est plus atteinte en VColor depuis que la voiture
  // télécommandée utilise SurfFirstTime / SurfSuccess (conservée telle quelle).
  // Chute de la sucette (lickingThrow(), F_LICKING_LOLLYPOPFALL) : images 4 à 5 de Juice.
  // Avant l'entrée ANY_F (première entrée correspondante retenue par frameRange()).
  {F_LICKING_LOLLYPOPFALL, AC_JUICE, R_VCOLOR, 3, 4},
  // Chute de la glace (lickingThrow(), F_LICKING_ICECREAMFALL) : images 4 à 5 d'IceCream.
  // ICECREAM1/2 n'ont pas de plage (IceCream entière) ; entrée placée avant les ANY_F.
  {F_LICKING_ICECREAMFALL, AC_ICECREAM, R_VCOLOR, 3, 4},
  {ANY_F, AC_JUICE, R_VCOLOR, 0, 2},
  {ANY_F, AC_JUICE, R_VCOLOR_STEPS, 0, 4},
  // Voiture télécommandée (playingRC()) : SurfFirstTime (images 1 à 3) sans pas ; après
  // détection de pas, SurfSuccess (images 1 à 5) pendant JUICE_STEPS_MS (playingRC(true),
  // choisie par showF(), voir rcAfterSteps() et vColorAnim() de pet.cpp).
  {ANY_F, AC_SURFFIRSTTIME, R_VCOLOR, 0, 2},
  {ANY_F, AC_SURFSUCCESS, R_VCOLOR_STEPS, 0, 4},
  // Waving (amitié « love » : standLove() et salut HELLOLEFT/HELLORIGHT) : images 1 à 3
  // sans pas ; images 1 à 4 après détection de pas pendant WAVING_STEPS_MS
  // (standLoveLook(), voir wavingAfterSteps() de pet.cpp). Amitié « like » (A_STANDLIKE) :
  // mêmes plages, mais images 1 à 4 jouées une seule fois à la fin de la boucle 1 à 3 en cours
  // après détection de pas (likeWaveAfterSteps() et colorLoop() de pet.cpp).
  {ANY_F, AC_WAVING, R_VCOLOR, 0, 2},
  {ANY_F, AC_WAVING, R_VCOLOR_STEPS, 0, 3},
  // Cubes (buildingBlocks()) : PullUpsLost sans pas ; après détection de pas, PullUpsSuccess
  // (images 1 à 6) pendant BLOCKS_STEPS_MS (choisie par showF(), voir blocksAfterSteps() de
  // pet.cpp). F_BUILDINGBLOCKS_FALL garde PullUpsLost (table FRAMES).
  {ANY_F, AC_PULLUPSSUCCESS, R_VCOLOR_STEPS, 0, 5},
  // Brossage des dents (brushTeeth(), BRUSH1/BRUSH2) : images 1 à 2 en boucle sans pas ;
  // après détection de pas, à la fin de la boucle en cours, images 1 à 5 une seule fois,
  // puis retour aux images 1 à 2 (brushAfterSteps() et colorLoop() de pet.cpp).
  {ANY_F, AC_BRUSHTEETH, R_VCOLOR, 0, 1},
  {ANY_F, AC_BRUSHTEETH, R_VCOLOR_STEPS, 0, 4},
  // Bain / douche (bathTime()) : BathTime images 1 à 2 en boucle sans pas ; après détection de
  // pas, à la fin de la boucle en cours, image 3 seule pendant BATH_HOLD_MS (1 s), puis retour
  // aux images 1 à 2 (bathAfterSteps() et colorLoop() de pet.cpp).
  {ANY_F, AC_BATHTIME, R_VCOLOR, 0, 1},
  {ANY_F, AC_BATHTIME, R_VCOLOR_STEPS, 2, 2},
  // Repas, toast (eating() : EATINGTOAST / NOMNOMTOAST / NOMNOMTOAST2) : EatApple images 1 à 2
  // en boucle sans pas ; après détection de pas, à la fin de la boucle en cours, images 1 à 4
  // une seule fois, puis retour au comportement normal (eatAfterSteps() et colorLoop() de pet.cpp).
  {ANY_F, AC_EATAPPLE, R_VCOLOR, 0, 1},
  {ANY_F, AC_EATAPPLE, R_VCOLOR_STEPS, 0, 3},
  // Cerf-volant (flyKite(), normal et rapide) : FishingPoke images 1 à 2 en boucle sans pas ;
  // après détection de pas, à la fin de la boucle en cours, FishingPoke, FishingCan ou
  // FishingLost (tirage) jouée une seule fois en entier (FishingCan / FishingLost : pas
  // d'entrée, animation entière), puis retour aux images 1 à 2 (kiteColorOn() de pet.cpp).
  {ANY_F, AC_FISHINGPOKE, R_VCOLOR, 0, 1},
  {ANY_F, AC_FISHINGPOKE, R_VCOLOR_STEPS, 0, 4},
  // A_HAPPY1 (yawnAnim(), St::YawnHappy) : Rolling images 2 à 4 en boucle sans pas ; après
  // ROLL_STEPS pas, à la fin de la boucle en cours, image 1 seule pendant ROLL_HOLD_MS (sans
  // rebouclage) : pas -> comportement normal, sinon retour aux images 2 à 4 (rollAfterSteps()
  // et colorLoop() de pet.cpp).
  {ANY_F, AC_ROLLING, R_VCOLOR, 1, 3},
  {ANY_F, AC_ROLLING, R_VCOLOR_STEPS, 0, 0},
  // Thème VTest (Juice seule, toute image d'origine), sans détection de pas : images 1 à 3.
  {ANY_F, AC_JUICE, R_VTEST_NORMAL, 0, 2},
  // Thème VTest, après détection de pas : images 1 à 5 pendant VTEST_STEPS_MS (pet.cpp).
  {ANY_F, AC_JUICE, R_VTEST_STEPS, 0, 4},
  // Thème VTest, Waving (affichée pour toute image d'origine, vTestAnim() de pet.cpp) :
  // images 1 à 3 sans pas ; images 1 à 4 après détection de pas pendant WAVING_STEPS_MS
  // (wavingAfterSteps() de pet.cpp).
  {ANY_F, AC_WAVING, R_VTEST_NORMAL, 0, 2},
  {ANY_F, AC_WAVING, R_VTEST_STEPS, 0, 3},
  // AC_WalkWakeScreen (images de Wave, voir VIRTUALS ; VTest, et Color au rallumage après des
  // pas) : images 1 à 2 en boucle pendant le déplacement vers le centre, puis images 3 à 5 une
  // fois au centre (pet.cpp). Plages communes aux deux thèmes (kinds R_VTEST_*).
  {ANY_F, AC_WalkWakeScreen, R_VTEST_WALK, 0, 1},
  {ANY_F, AC_WalkWakeScreen, R_VTEST_ARRIVED, 2, 4},
};

// Animations virtuelles (hors table générée ANIMS_COLOR) -> animation couleur dont elles
// utilisent les images.
struct VirtualMap { uint8_t ac; uint8_t src; };
const VirtualMap VIRTUALS[] = {
  {AC_WalkWakeScreen, AC_WAVE},   // Wave : 5 images (Wave_color_001 à 005)
};
static_assert(AC_WalkWakeScreen >= ANIMC_COUNT && AC_WalkWakeScreen != NONE,
              "AC_WalkWakeScreen doit rester hors de la table ANIMS_COLOR");

bool inAnim(uint16_t a, uint16_t f) {
  if (a >= ANIM_COUNT) return false;
  for (uint16_t i = 0; i < ANIMS[a].count; ++i)
    if (ANIMS[a].frames[i] == f) return true;
  return false;
}
}  // namespace

uint8_t animFor(uint16_t f, bool still) {
  if (f >= ANIM_FRAME_COUNT) return NONE;   // écran vide (BLANK) : comme le thème Color
  // Arrêt de la marche (walkingStop() : image fixe) : debout, plus de marche.
  // debug VColor (image d'origine) : if (still && f == F_WALK_STAND) return AC_GREETINGS;
  // Cerf-volant rapide (flyKite(true)) : même correspondance que la version normale
  // (A_FLYINGKITE -> FishingPoke) ; FishingCan / FishingLost tirées après pas (pet.cpp).
  for (const FrameMap& m : FRAMES)
    if (m.f == f) return m.ac;
  for (const AnimMap& m : ANIMS_MAP)
    if (inAnim(m.a, f)) return m.ac;
  return NONE;
}

// Plage d'images [first, last] de l'animation couleur ac pour l'image d'origine f ;
// false si f n'a pas de plage propre. vtest : thème VTest ; afterSteps : après des pas.
bool frameRange(uint16_t f, uint8_t ac, uint8_t& first, uint8_t& last, bool vtest,
                bool afterSteps) {
  const uint8_t kind = !vtest ? (afterSteps ? R_VCOLOR_STEPS : R_VCOLOR)
                               : (afterSteps ? R_VTEST_STEPS : R_VTEST_NORMAL);
  for (const FrameRangeMap& m : RANGES)
    if (m.kind == kind && m.ac == ac && (m.f == f || m.f == ANY_F)) {
      first = m.first; last = m.last; return true;
    }
  return false;
}

uint8_t sourceOf(uint8_t ac) {
  for (const VirtualMap& m : VIRTUALS)
    if (m.ac == ac) return m.src;
  return ac;
}

bool walWakeRange(bool arrived, uint8_t& first, uint8_t& last) {
  const uint8_t kind = arrived ? R_VTEST_ARRIVED : R_VTEST_WALK;
  for (const FrameRangeMap& m : RANGES)
    if (m.kind == kind && m.ac == AC_WalkWakeScreen) {
      first = m.first; last = m.last; return true;
    }
  return false;
}
}  // namespace vcolor
