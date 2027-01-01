// Portage de la logique de Pocket Pikachu (script.js) sous forme de machine à états.
//
// Principe : l'original enchaîne setInterval/setTimeout. Ici :
//  - un "Player" joue une suite (image, durée) en boucle ou non, puis appelle une
//    fonction de fin (équivalent de clearInterval + appel suivant) ;
//  - 4 minuteurs logiciels (équivalents de actionTimeOut / auxiliarTimeout*) ;
//  - tout est piloté par millis() depuis pet::loop(), sans delay().
#include "pet.h"
#include <Arduino.h>
#include <time.h>
#include "board_waveshare.h"
#include "anims.h"
#include "anims_color.h"   // thème VColor : animations couleur
#include "vcolor.h"        // thème VColor : correspondances image d'origine -> animation couleur
// Plage d'images [first, last] (vcolor.cpp, déclarée ici : vcolor.h inchangé).
namespace vcolor { bool frameRange(uint16_t f, uint8_t ac, uint8_t& first, uint8_t& last,
                                   bool vtest = false, bool afterSteps = false); }
#include "config.h"
#include "display.h"
#include "power.h"
#include "rtc_clock.h"
#include "storage.h"
#include "wifi_config.h"   // timezoneChanged() (page TIMEZONE) ; apActive(), staIp(), staSsid() (page WIFI)
#include "alarm_sound.h"   // sonnerie de l'alarme (PCM généré par tools/gen_alarm_sound.py)

namespace pet {
namespace {
using Fn = void (*)();
constexpr uint16_t BLANK = lcd::NONE;
PetData& D = storage::d;

// ------------------------------------------------------------------ état global
enum class Mode : uint8_t { OFF, RESTART, POKEBALL, PET, CLOCK, CLOCK_SET, STATE, GIFT,
                            SETTINGS, SETTINGS_REL, SETTINGS_DIFF, END, GAME,
                            ALARM, ALARM_SET,     // page ALARM du menu horloge + son réglage
                            TIMER, TIMER_SET,     // page TIMER (minuteur, après ALARM) + son réglage
                            TZONE, TZONE_SET };   // page TIMEZONE (après TIMER) + son sous-menu
enum class St : uint8_t {   // animStatus de l'original quand Mode == PET
  None, Stand, StandMad, StandLike, StandLove, Left, BackFromLeft, Sleeping, Eating, BrushTeeth,
  BathTime, Licking, Sandcastle, Reading, WatchTV, Computer, BuildingBlocks, Studying,
  SleepStudying, FlyKite, FlyKiteFast, PlayingRC, PlayingYoyo, Walking, YawnHappy, Tongue,
  HappySteps, HeartSmiles, WriteLetter, BackFlip, Piano, Flying, Diving, RollingBall, Horn, Busy,
  NightView,  // thème Color (hors VTest), reach300, 20 h, bain et brossage faits : nightView()
  GiftColor   // thème Color (hors VTest) : réaction au cadeau, animation couleur une fois (giftColorAnim())
};

Mode mode = Mode::OFF;
St st = St::None;
int8_t menuSel = 0;            // 0 horloge, 1 cadeau, 2 jeu, 3 réglages
constexpr int8_t MENU_LAST = 3; // index de la dernière icône du menu
uint32_t offAt = 0;            // extinction programmée (0 = désactivée)

// Variables de l'original
int randomAnim = 1, randomActivity = 1, randomAnimEat = 1;
bool isLateAwake = false, isWalking = false, avoidEatAfterWalk = false, justRestarted = false;
bool stopPlaying = false, isStudySleeping = false, throwTableOk = false;
int consecutiveSteps = 0;
uint32_t lastStepMs = 0;
int sleepWakeBase = 0;         // pas au moment du réveil (sleeping)

// Pas détectés écran éteint (Mode::OFF) : horodatages millis() dans un tampon circulaire
// de taille fixe (OFF_STEP_BUF). Vidé à l'extinction et au rallumage : il ne contient que les
// pas de la période écran éteint en cours. RAM seulement (perdu à une coupure d'alimentation).
uint32_t offStepMs[OFF_STEP_BUF];
uint8_t offStepHead = 0;       // prochaine case à écrire
uint8_t offStepCount = 0;      // entrées valides (<= OFF_STEP_BUF)

void offStepsClear() { offStepHead = 0; offStepCount = 0; }
void offStepRecord(uint32_t now) {
  offStepMs[offStepHead] = now;                    // écrase le plus ancien si plein
  offStepHead = (offStepHead + 1) % OFF_STEP_BUF;
  if (offStepCount < OFF_STEP_BUF) offStepCount++;
}
// Pas enregistrés dans les windowMs précédant now (du plus récent au plus ancien, arrêt au
// premier trop vieux : horodatages croissants). Soustraction non signée : sûre au
// débordement de millis().
uint8_t offStepsWithin(uint32_t now, uint32_t windowMs) {
  uint8_t n = 0;
  for (uint8_t i = 0; i < offStepCount; i++) {
    const uint8_t idx = (offStepHead + OFF_STEP_BUF - 1 - i) % OFF_STEP_BUF;
    if (now - offStepMs[idx] > windowMs) break;
    n++;
  }
  return n;
}
bool bathLookIsShower = true;

// Cadeau
int8_t gCent = 0, gDec = 0, gUnit = 0;
uint8_t gSel = 0;              // 0 cent, 1 dec, 2 unit, 3 give
bool gBlink = false;
uint32_t gNotEnoughAt = 0;

// Machine à sous : pas comptés depuis le démarrage (roulete.hackSteps, non persisté)
uint32_t hackSteps = 0;

// Réglages
constexpr uint8_t SET_DIFF = 0;        // niveau de difficulté (page d'ouverture des réglages)
constexpr uint8_t SET_REL = 1;         // relDrop
constexpr uint8_t SET_SOUND = 2;
constexpr uint8_t SET_ALARM_VOL = 3;   // volume de la sonnerie de l'alarme (D.alarmVol)
constexpr uint8_t SET_BRIGHT = 4;
constexpr uint8_t SET_LIMIT = 5;
constexpr uint8_t SET_ECO = 6;         // économie d'énergie ON / OFF
constexpr uint8_t SET_THEME = 7;       // thème de couleurs Color / Dark / VColor
constexpr uint8_t SET_WIFI_FORCE = 8;  // mode Wi-Fi AUTO / OFF / ON (D.wifiMode), juste avant WIFI
constexpr uint8_t SET_WIFI = 9;        // informations Wi-Fi (lecture seule), juste avant RESET
constexpr uint8_t SET_RESET = 10;      // RESET : STEP (compteur de pas) ou ALL (partie), dernière page
constexpr uint8_t SET_LAST = SET_RESET;
uint8_t setSel = SET_DIFF;             // page courante des réglages (SET_*)
// Ordre des pages (A précédente, C suivante, sans boucle) : DIFF LEVEL, REL DROP, SOUND,
// ALARM VOL, BRIGHT, LIMITLESS, ECO, THEME, WIFI MODE, WIFI, RESET.
static_assert(SET_THEME + 1 == SET_WIFI_FORCE && SET_WIFI_FORCE + 1 == SET_WIFI &&
              SET_WIFI + 1 == SET_RESET && SET_LAST == SET_RESET, "ordre des pages des réglages");
// Page WIFI : état affiché (mode + adresse IP), pour ne la redessiner que s'il change.
uint64_t wifiShownSig = 0;
// Page RESET : deux choix, curseur « > » devant le choix sélectionné (resetSel).
//   STEP : remise à zéro du compteur de pas (D.steps = 0, sauvegarde, 1 seul B, comme l'ancienne
//          1re page RESET supprimée) ;
//   ALL  : même remise à zéro que l'écran de fin de partie (restartTamagotchi()).
// Pour ALL, RESET_ALL_CONFIRM = true : un 1er B affiche « SURE? », un 2e B confirme (A / C annule) ;
// false : 1 seul B.
constexpr uint8_t RESET_SEL_STEP = 0, RESET_SEL_ALL = 1;
uint8_t resetSel = RESET_SEL_STEP;
constexpr bool RESET_ALL_CONFIRM = true;
bool resetAllPending = false;          // « SURE? » affiché, en attente du 2e B
// Luminosité : niveaux D.bright 0..3 = 25 / 50 / 75 / 100 % -> lcd::setBrightness() (commande 0x51 de l'AMOLED)
// (pas de 0 % : l'écran reste toujours visible)
constexpr uint8_t BRIGHT_LEVELS[4] = {64, 128, 191, 255};
constexpr uint8_t BRIGHT_PCT[4] = {25, 50, 75, 100};
// Volume des bips : niveaux D.vol 0..4 = 0 / 25 / 50 / 75 / 100 % -> board::audioSetVolume()
constexpr uint8_t VOL_LEVELS[5] = {0, 64, 128, 191, 255};
constexpr uint8_t VOL_PCT[5] = {0, 25, 50, 75, 100};
void applyVolume() { board::audioSetVolume(VOL_LEVELS[D.vol]); }
// Volume de l'alarme (D.alarmVol, mêmes niveaux) : appliqué au lancement de l'extrait sonore
// de la sonnerie (il multiplie l'amplitude des échantillons) ; le volume général est restauré
// par stopRinging() et avant chaque bip de bouton (beep()).
void applyAlarmVolume() { board::audioSetVolume(VOL_LEVELS[D.alarmVol]); }
uint8_t diffSel = 1;

// Réglage de l'heure
// Champs : 0 heures, 1 minutes, 2 jour, 3 mois, 4 année (2 chiffres, 24..99 = 2024..2099,
// plage acceptée par rtc::readRtc()). B passe au champ suivant, le dernier valide le tout.
uint8_t csField = 0, csH = 12, csM = 0;
uint8_t csD = 1, csMo = 1, csY = 26;
constexpr uint8_t CS_LAST = 4;
constexpr uint8_t CS_YEAR_MIN = 24, CS_YEAR_MAX = 99;
uint8_t csDim() { return rtc::daysInMonth(2000 + csY, csMo); }
void csClampDay() { if (csD > csDim()) csD = csDim(); }   // ex. 31/03 -> février : 28 ou 29
// A (dir = -1) / C (dir = +1) sur le champ sélectionné, avec bouclage comme l'heure.
void csAdjust(int dir) {
  switch (csField) {
    case 0: csH = (csH + (dir > 0 ? 1 : 23)) % 24; break;
    case 1: csM = (csM + (dir > 0 ? 1 : 59)) % 60; break;
    case 2: csD = dir > 0 ? (csD >= csDim() ? 1 : csD + 1) : (csD <= 1 ? csDim() : csD - 1); break;
    case 3: csMo = dir > 0 ? (csMo >= 12 ? 1 : csMo + 1) : (csMo <= 1 ? 12 : csMo - 1); csClampDay(); break;
    default:
      csY = dir > 0 ? (csY >= CS_YEAR_MAX ? CS_YEAR_MIN : csY + 1)
                    : (csY <= CS_YEAR_MIN ? CS_YEAR_MAX : csY - 1);
      csClampDay();   // 29/02 d'une année bissextile -> 28/02
      break;
  }
}
// Réglage de l'alarme (valeurs provisoires, enregistrées dans D.alarmH/M à la validation)
uint8_t asField = 0, asH = 7, asM = 0;

int rnd(int lo, int hi) { return lo + (int)(esp_random() % (uint32_t)(hi - lo + 1)); }
uint32_t nowS() { return rtc::epoch(); }
bool cookie(uint32_t until) { return until > nowS(); }
void setCookie(uint32_t& until, uint32_t dur) { until = nowS() + dur; storage::markDirty(); }

// Seuils selon la difficulté (settings.dificultyLevels[..].unlockAnims), ligne = D.difficulty
// (0 easy, 1 medium, 2 hard) : colonnes 0..2 = paliers reach150 / reach300 / reach450,
// colonne 3 = fin de partie (10k / 100k / 1M pas).
const int32_t UNLOCK[3][4] = {{1500, 3000, 4500, 10000},
                              {15000, 30000, 45000, 100000},
                              {150000, 300000, 450000, 1000000}};
// Ligne de UNLOCK pour les paliers (colonnes 0..2 seulement) : en mode limitless, seuils du
// mode difficile (ligne 2 : 150k / 300k / 450k) quelle que soit la difficulté choisie. La fin
// de partie (colonne 3) reste lue avec D.difficulty.
uint8_t unlockRow(uint8_t df) { return D.limitless ? 2 : df; }
// Fin de partie effective : jamais en mode limitless (un reachEnd déjà enregistré est ignoré).
bool endReached() { return D.reachEnd && !D.limitless; }

// Horaires (dépendent de hasReach300)
bool inList(int h, std::initializer_list<int> l) { for (int x : l) if (x == h) return true; return false; }
int sleepHour() { return D.reach300 ? 21 : 20; }
bool isEatHour(int h) { return D.reach300 ? inList(h, {12, 18}) : inList(h, {10, 12, 18}); }
bool isLickHour(int h) { return h == 15; }
bool isPlayHour(int h) { return inList(h, {9, 10, 11, 13, 14, 16, 17}); }
bool isYoyoKiteHour(int h) { return h == 16 || h == 17; }
bool isTvHour(int h) { return D.reach300 ? inList(h, {18, 19, 20}) : inList(h, {18, 19}); }
bool isGreetHour(int h) { return D.reach300 ? inList(h, {8, 12, 18, 19}) : inList(h, {8, 12, 18}); }
bool isBathHour(int h) { return h == (D.reach300 ? 20 : 19); }
bool isSleepTime(int h) { return (h >= sleepHour() && h <= 23) || h < 8; }

// ------------------------------------------------------------------ sortie
// Vibreur non bloquant : démarré uniquement sur front montant (moteur à l'arrêt),
// arrêté par vibLoop() quand millis() - vibStart >= vibDur (sûr au débordement de millis()).
constexpr uint32_t VIB_MAX_MS = 1000;   // borne de sécurité sur la durée
bool vibOn = false;
uint32_t vibStart = 0, vibDur = 0;
void vibrate(uint32_t ms) {
  if (vibOn) return;                    // déjà en cours : pas de relance tant que ça vibre
  vibStart = millis();
  vibDur = ms > VIB_MAX_MS ? VIB_MAX_MS : ms;
  vibOn = true;
  board::setVibration(160);   // pas de vibreur sur la carte Waveshare : sans effet
}
// Bip court non bloquant : board::audioTone() rend la main immédiatement (lecture gérée
// par la tâche audio de board_waveshare) ; un nouveau bip remplace le précédent.
// Passe par power::tone(), qui rallume l'ampli s'il a été coupé entre deux bips.
// Volume réglé par la page SOUND (D.vol, appliqué par applyVolume()) ; à 0 % aucun bip n'est
// joué (silence total). Le vibreur n'est pas concerné.
void beep(uint16_t freq = BEEP_FREQ_HZ) {
  if (D.vol == 0) return;
  applyVolume();   // au cas où la sonnerie de l'alarme aurait laissé son propre volume
  power::tone(freq, BEEP_MS);
}
void vibLoop() {
  if (vibOn && millis() - vibStart >= vibDur) {
    bool ok = board::setVibration(0);
    if (ok) vibOn = false;
    else { vibStart = millis(); vibDur = 50; }      // échec I2C : nouvel essai dans 50 ms
  }
}

// ------------------------------------------------------------------ Player
struct Step { uint16_t f; uint16_t ms; };
struct Player {
  Step buf[64];
  uint8_t n = 0, i = 0;
  bool loop = false, active = false;
  uint32_t t0 = 0, limitAt = 0;
  Fn then = nullptr;
} P;

// Thème VColor : animation couleur affichée à la place des images de Pikachu. Le Player
// ci-dessus continue de dérouler la séquence d'origine (durées, fin, bips, minuteurs
// inchangés) ; chaque image d'origine affichée choisit l'animation couleur équivalente
// (vcolor::animFor()), jouée en boucle avec ses propres durées par colorLoop(). Une image
// d'origine qui correspond à l'animation couleur déjà jouée la laisse continuer.
struct ColorPlayer {
  uint8_t anim = vcolor::NONE;   // AC_* en cours (NONE : rien)
  uint16_t i = 0;                // image courante
  uint32_t t0 = 0;               // début de l'image courante
  uint16_t first = 0, last = 0;  // plage d'images jouée en boucle (indices inclusifs)
} CP;
// Thème VColor (hors VTest), image d'origine F_SLEEP_GOINGTOSLEEP : séquence « une fois puis
// boucle » (showF() la démarre, colorLoop() l'avance) : Yawn entière une fois, puis
// WakingPikachu images 4 à 1 une fois (en descendant), puis images 3 à 1 en boucle tant que
// l'image d'origine reste affichée. Tout autre showF() y met fin.
enum : uint8_t { GTS_NONE, GTS_YAWN, GTS_WAKE_DOWN, GTS_WAKE_LOOP };
uint8_t gtsPhase = GTS_NONE;
// Réveil tardif (sleepLateWake(), Color hors VTest) : même séquence sans Yawn (directement
// WakingPikachu 4 -> 1 puis 3 -> 1 en boucle). Positionné juste avant still() par sleepLateWake().
bool gtsNoYawn = false;
// Thème de test VTest (VColor + D.vTestTheme) : l'écran de Pikachu n'affiche que A_HAPPY1
// (séquence d'origine F_HAPPY1 en boucle, voir VTEST_SEQ). L'état « après pas » ci-dessous
// (vtestAfterSteps()) est conservé mais n'a plus d'effet visible en VTest.
bool vTestOn() { return D.vColorTheme && D.vTestTheme; }
constexpr uint32_t VTEST_STEPS_MS = 3000;   // = JUICE_STEPS_MS
bool vtestSteps = false;      // état « après pas » en cours
uint32_t vtestStepsAt = 0;    // début de l'état « après pas »
bool vtestAfterSteps() {
  if (vtestSteps && millis() - vtestStepsAt >= VTEST_STEPS_MS) vtestSteps = false;
  return vtestSteps;
}
// Thème VColor : château de sable après une réaction aux pas (sandcastle(true)) ->
// DiggingDiglett (images 1 à 4) pendant SAND_STEPS_MS, puis DiggingSand. Le Pikachu
// d'origine reste en mode rapide 6000 ms (stepReaction()), comme dans le thème Color.
constexpr uint32_t SAND_STEPS_MS = 3000;
bool sandSteps = false;       // état « après pas » du château de sable en cours
uint32_t sandStepsAt = 0;     // début de l'état « après pas »
bool sandAfterSteps() {
  if (sandSteps && (st != St::Sandcastle || millis() - sandStepsAt >= SAND_STEPS_MS))
    sandSteps = false;
  return sandSteps;
}
// Thème VColor : voiture télécommandée après une réaction aux pas (playingRC(true)) ->
// SurfSuccess (images 1 à 5) pendant JUICE_STEPS_MS au lieu de SurfFirstTime (images 1
// à 3), puis SurfFirstTime (même mécanisme que les cubes). Le Pikachu d'origine
// garde le rythme rapide de playingRC(true), comme dans le thème Color.
constexpr uint32_t JUICE_STEPS_MS = 3000;
bool rcSteps = false;         // état « après pas » de la voiture télécommandée en cours
uint32_t rcStepsAt = 0;       // début de l'état « après pas »
bool rcAfterSteps() {
  if (rcSteps && (st != St::PlayingRC || millis() - rcStepsAt >= JUICE_STEPS_MS))
    rcSteps = false;
  return rcSteps;
}
// Thème VColor : salut après une réaction aux pas (standLoveLook()) -> Waving images 1 à 4
// pendant WAVING_STEPS_MS, puis images 1 à 3 (même mécanisme que la voiture télécommandée).
constexpr uint32_t WAVING_STEPS_MS = 3000;   // = JUICE_STEPS_MS
bool wavingSteps = false;     // état « après pas » du salut en cours
uint32_t wavingStepsAt = 0;   // début de l'état « après pas »
bool wavingAfterSteps() {
  if (wavingSteps && (st != St::StandLove || millis() - wavingStepsAt >= WAVING_STEPS_MS))
    wavingSteps = false;
  return wavingSteps;
}
// Thème Color (hors VTest), Pikachu fâché (St::StandMad, A_STANDMAD -> PikachuBack) : image 2
// fixe ; regard après pas (F_STANDMAD_LOOK, stepReaction()) -> image 1 pendant MAD_LOOK_MS,
// puis retour à l'image 2 (colorRangeFor(), colorLoop()). Limité à St::StandMad : la dernière
// image de backFromLeft() (F_STANDMAD_STAND) garde PikachuBack entière en boucle.
constexpr uint32_t MAD_LOOK_MS = 2000;
bool madLook = false;         // image 1 de PikachuBack en cours
uint32_t madLookAt = 0;       // début de l'image 1
bool madLookOn() {
  if (madLook && (st != St::StandMad || millis() - madLookAt >= MAD_LOOK_MS)) madLook = false;
  return madLook;
}
// Thème VColor : cubes après une réaction aux pas (buildingBlocksThrow()) -> succès en
// attente (blocksPending) ; à la fin du cycle de PullUpsLost en cours (colorLoop()),
// PullUpsSuccess joue une fois en entier depuis sa première image, puis PullUpsLost.
// Plus de fenêtre de durée fixe : l'état ne dure que tant qu'on reste sur les cubes
// (lancer St::Busy ou boucle St::BuildingBlocks).
bool blocksPending = false;   // succès demandé, en attente de la fin du cycle de PullUpsLost
bool blocksSteps = false;     // PullUpsSuccess en cours
bool blocksAfterSteps() {
  if (st != St::Busy && st != St::BuildingBlocks) blocksPending = blocksSteps = false;
  return blocksSteps;
}
// Thème Color (hors VTest), palier reach300, de 20 h à 21 h, bain et brossage faits
// (cookies D.bathUntil et D.brushUntil, voir basicAnim()) : vue de nuit (St::NightView,
// nightView()), NighttimeView (AC_NIGHTTIMEVIEW, 2 images) en boucle. Détection de pas
// (stepReaction()) -> feu d'artifice en attente (nightFwPending) ; à la fin du cycle de
// NighttimeView en cours (colorLoop()), Fireworks (AC_FIREWORKS, 4 images) joue une seule
// fois, puis retour au comportement normal (nightFireworksDone() -> basicAnim()).
bool nightFwPending = false;  // feu d'artifice demandé, en attente de la fin du cycle
bool nightFw = false;         // Fireworks en cours
void nightFireworksDone();    // défini après nightView()
// Vue de nuit, variante Sparkler (AC_SPARKLER, 4 images) : tirée au sort avec NighttimeView à
// chaque démarrage (nightView()). Images 1 à 3 en boucle (colorRangeFor()) ; détection de pas
// -> à la fin de la boucle en cours, image 4 pendant NIGHT_SPK_HOLD_MS (colorFrameMs()), puis
// reprise des images 1 à 3 (colorLoop()).
constexpr uint16_t NIGHT_SPK_HOLD_MS = 2000;
constexpr uint16_t NIGHT_SPK_LOOP_LAST = 2;   // image 3 (indice 0-based)
constexpr uint16_t NIGHT_SPK_HOLD_IDX = 3;    // image 4 (indice 0-based)
bool nightSparkler = false;   // variante tirée : Sparkler (sinon NighttimeView)
bool nightSpkPending = false; // image 4 demandée, en attente de la fin de la boucle 1 à 3
bool nightSpkHold = false;    // image 4 affichée (NIGHT_SPK_HOLD_MS)
// Thème Color (hors VTest), sommeil (St::Sleeping, sleepLoop()) : PikachuSleeps
// (AC_PIKACHUSLEEPS, 4 images) en boucle sur les images 1 à 3 (colorRangeFor()). Après
// SLEEP_HOLD_STEPS pas (onStep()) : image 4 demandée (SLP_PENDING), affichée à la fin de la
// boucle 1 à 3 en cours (colorLoop()), seule pendant SLEEP_HOLD_MS (colorFrameMs()) ; à sa fin,
// si au moins SLEEP_WAKE_STEPS pas de plus ont été comptés pendant l'image 4 (pas qui
// continuent), image 4 seule de WakingPikachu (AC_WAKINGPIKACHU, durée du GIF : 500 ms) puis
// réveil direct (sleepColorWake()) ; sinon reprise de la boucle 1 à 3. Les pas qui
// s'arrêtent (stepReaction()) remettent le compteur à zéro. Tout showF() hors sommeil y met fin.
constexpr uint16_t SLEEP_HOLD_MS = 5000;   // fenêtre « si cela continue » (SLEEP_WAKE_STEPS pas)
constexpr uint16_t SLEEP_LOOP_LAST = 2;   // image 3 (indice 0-based)
constexpr uint16_t SLEEP_HOLD_IDX = 3;    // image 4 (indice 0-based)
constexpr uint8_t SLEEP_HOLD_STEPS = 3;   // pas pendant la boucle 1 à 3 -> image 4 (fin de boucle)
constexpr uint8_t SLEEP_WAKE_STEPS = 3;   // pas pendant l'image 4 -> WakingPikachu
constexpr uint16_t SLEEP_WAKE_IDX = 3;    // WakingPikachu : image 4 (indice 0-based) seule
enum : uint8_t { SLP_NONE, SLP_PENDING, SLP_HOLD, SLP_WAKE };
uint8_t slpPhase = SLP_NONE;
uint8_t slpSteps = 0;         // pas comptés pendant le sommeil (depuis le dernier changement)
void sleepLateWake();         // défini avec stepReaction()
void sleepColorWake();        // idem (réveil direct, thème Color)
// Thème Color (hors VTest) : brossage des dents (brushTeeth()) -> BrushTeeth images 1 à 2 en
// boucle (vcolor::RANGES). Détection de pas (stepReaction()) -> lecture complète en attente
// (brushPending) ; à la fin de la boucle 1 à 2 en cours (colorLoop()), images 1 à 5 une seule
// fois (brushFull), puis retour à la boucle 1 à 2. Remis à zéro par clearAll() et dès qu'on
// quitte St::BrushTeeth.
bool brushPending = false;    // lecture 1 à 5 demandée, en attente de la fin de la boucle 1 à 2
bool brushFull = false;       // lecture 1 à 5 en cours
bool brushAfterSteps() {
  if (st != St::BrushTeeth) brushPending = brushFull = false;
  return brushFull;
}
// Thème Color (hors VTest) : bain / douche (bathTime()) -> BathTime images 1 à 2 en boucle
// (vcolor::RANGES). Détection de pas (stepReaction()) -> image 3 en attente (bathPending) ; à la
// fin de la boucle 1 à 2 en cours (colorLoop()), image 3 seule tenue BATH_HOLD_MS (bathHold,
// colorFrameMs()), puis retour à la boucle 1 à 2. Même mécanisme que le brossage des dents ;
// remis à zéro par clearAll() et dès qu'on quitte St::BathTime.
constexpr uint16_t BATH_HOLD_MS = 1000;   // durée de l'image 3 après détection de pas
constexpr uint16_t BATH_HOLD_IDX = 2;     // image 3 (indice 0-based)
bool bathPending = false;     // image 3 demandée, en attente de la fin de la boucle 1 à 2
bool bathHold = false;        // image 3 en cours (BATH_HOLD_MS)
bool bathAfterSteps() {
  if (st != St::BathTime) bathPending = bathHold = false;
  return bathHold;
}
// Thème Color (hors VTest) : repas, toast (eating()) -> EatApple images 1 à 2 en boucle
// (vcolor::RANGES). Détection de pas (stepReaction()) -> lecture complète en attente
// (eatPending) ; à la fin de la boucle 1 à 2 en cours (colorLoop()), images 1 à 4 une seule
// fois (eatFull), puis retour au comportement normal (eatAppleDone()). Même mécanisme que le
// brossage des dents ; remis à zéro par clearAll() et dès qu'on quitte St::Eating.
bool eatPending = false;      // lecture 1 à 4 demandée, en attente de la fin de la boucle 1 à 2
bool eatFull = false;         // lecture 1 à 4 en cours
bool eatAfterSteps() {
  if (st != St::Eating) eatPending = eatFull = false;
  return eatFull;
}
void eatAppleDone();          // défini après eating()
// Thème Color (hors VTest) : A_HAPPY1 (yawnAnim(), St::YawnHappy) -> Rolling images 2 à 4 en
// boucle (vcolor::RANGES). ROLL_STEPS pas comptés (onStep()) -> image 1 en attente
// (rollPending) ; à la fin de la boucle 2 à 4 en cours (colorLoop()), image 1 seule tenue
// ROLL_HOLD_MS (rollFinal, colorFrameMs()), sans rebouclage. Un pas pendant l'image 1
// (rollHoldStep) -> retour immédiat au comportement normal (rollingDone()) ; aucun pas -> reprise
// de la boucle 2 à 4 et compteur remis à zéro (ROLL_STEPS nouveaux pas nécessaires). Pas pendant
// l'attente : ignorés. Remis à zéro par clearAll(), par yawnAnim() et dès qu'on quitte
// St::YawnHappy.
constexpr uint8_t ROLL_STEPS = 3;
constexpr uint16_t ROLL_HOLD_MS = 2000;   // durée de l'image 1 après ROLL_STEPS pas
constexpr uint16_t ROLL_HOLD_IDX = 0;     // image 1 (indice 0-based)
bool rollPending = false;     // image 1 demandée, en attente de la fin de la boucle 2 à 4
bool rollFinal = false;       // image 1 en cours (ROLL_HOLD_MS)
bool rollHoldStep = false;    // pas détecté pendant l'image 1 -> sortie vers le comportement normal
uint8_t rollSteps = 0;        // pas comptés pendant la boucle 2 à 4
bool rollAfterSteps() {
  if (st != St::YawnHappy) { rollPending = rollFinal = rollHoldStep = false; rollSteps = 0; }
  return rollFinal;
}
void rollingDone();           // défini après yawnAnim()
// Thème Color (hors VTest) : amitié « like » (St::StandLike, A_STANDLIKE -> Waving) -> images 1
// à 3 en boucle (vcolor::RANGES). Détection de pas (stepReaction()) -> lecture 1 à 4 en attente
// (likeWavePending) ; à la fin de la boucle 1 à 3 en cours (colorLoop()), images 1 à 4 une seule
// fois (likeWaveFull), puis retour à la boucle 1 à 3. Même mécanisme que le brossage des dents ;
// pas pendant la lecture 1 à 4 : ignorés. Remis à zéro par clearAll() et dès qu'on quitte
// St::StandLike.
bool likeWavePending = false; // lecture 1 à 4 demandée, en attente de la fin de la boucle 1 à 3
bool likeWaveFull = false;    // lecture 1 à 4 en cours
bool likeWaveAfterSteps() {
  if (st != St::StandLike) likeWavePending = likeWaveFull = false;
  return likeWaveFull;
}
// Thème Color (hors VTest) : cerf-volant (flyKite(), normal et rapide) -> FishingPoke images
// 1 à 2 en boucle pour toute image d'origine (écran vide compris, vcolor::RANGES). Détection
// de pas (onStep()) -> tirage en attente (kitePending) ; à la fin de la boucle 1 à 2 en cours
// (colorLoop()), FishingPoke, FishingCan ou FishingLost au hasard (kiteAc), jouée une seule
// fois en entier, dernière image allongée de KITE_TAIL_MS (colorFrameMs()), puis retour à la
// boucle 1 à 2 sans attendre d'autre pas. Pas pendant la lecture tirée : ignorés. Remis à zéro
// par clearAll() et dès qu'on quitte le cerf-volant.
constexpr uint16_t KITE_TAIL_MS = 1000;   // ajouté à la durée du GIF de la dernière image
bool kitePending = false;     // tirage demandé, en attente de la fin de la boucle 1 à 2
uint8_t kiteAc = 0xFF;        // animation tirée en cours (vcolor::NONE : boucle 1 à 2)
bool kiteColorOn() {
  const bool on = (st == St::FlyKite || st == St::FlyKiteFast) && D.vColorTheme && !vTestOn();
  if (!on) { kitePending = false; kiteAc = vcolor::NONE; }
  return on;
}
bool kiteAfterSteps() { return kiteColorOn() && kiteAc != vcolor::NONE; }
// Thème Color (hors VTest), A_HAPPY2 (happySteps()) : Dance ou DanceTwo tirée au lancement
// (danceAc), jouée en boucle à la place de Dance. Détection de pas (onStep()) -> changement en
// attente (dancePending), sans interrompre l'animation : à la fin du cycle en cours (dernière
// image affichée pendant toute sa durée, colorLoop()), l'autre danse depuis sa première image.
// Fin de la séquence d'origine (danceFinish()) alors qu'un changement est en attente ou que la
// danse lancée par un pas n'a pas terminé son premier cycle : retour au comportement normal
// différé à la fin de ce cycle (danceEndWait) ; pas suivants ignorés. Remis à zéro par
// clearAll() et par happySteps().
// Mêmes variables pour A_READING (reading(), St::Reading) : HulaHoop ou Skipping tirée une
// seule fois au lancement (readingDraw()), jouée en boucle entière. Réaction aux pas
// (stepReaction(), nextPage) : même animation, sans nouveau tirage ni changement, jouée plus
// vite pendant READING_STEPS_MS (readingFast, colorFrameMs()). dancePending / danceEndWait n'y
// sont jamais utilisés.
uint8_t danceAc = 0xFF;       // danse en cours (vcolor::NONE hors happySteps() Color)
bool dancePending = false;    // pas détecté : changement de danse à la fin du cycle en cours
bool danceSwitched = false;   // danse lancée par un pas, premier cycle en cours
bool danceEndWait = false;    // séquence terminée : afterGreeting() à la fin du cycle en cours
bool danceColorOn() {
  return (st == St::HappySteps || st == St::Reading) && D.vColorTheme && !vTestOn() &&
         danceAc != vcolor::NONE;
}
// Autre animation de la paire en cours (Dance <-> DanceTwo, Skipping <-> HulaHoop).
uint8_t danceOther(uint8_t a) {
  switch (a) {
    case AC_DANCE: return (uint8_t)AC_DANCETWO;
    case AC_DANCETWO: return (uint8_t)AC_DANCE;
    case AC_SKIPPING: return (uint8_t)AC_HULAHOOP;
    default: return (uint8_t)AC_SKIPPING;   // AC_HULAHOOP
  }
}
// A_READING (Color hors VTest) : HulaHoop ou Skipping au hasard (danceAc), changement en
// attente annulé ; vcolor::NONE dans les autres thèmes.
void readingDraw() {
  dancePending = danceSwitched = danceEndWait = false;
  danceAc = (D.vColorTheme && !vTestOn()) ? (rnd(1, 2) == 1 ? (uint8_t)AC_HULAHOOP : (uint8_t)AC_SKIPPING)
                                          : vcolor::NONE;
}
// A_READING (Color hors VTest) : après une réaction aux pas, animation tirée (danceAc) jouée
// plus vite pendant READING_STEPS_MS (durées du GIF divisées par deux, au moins
// READING_FAST_MIN_MS), puis durées d'origine.
constexpr uint32_t READING_STEPS_MS = 3000;
constexpr uint16_t READING_FAST_MIN_MS = 100;
bool readingFast = false;     // fenêtre « après pas » de la lecture en cours
uint32_t readingFastAt = 0;   // début de la fenêtre
bool readingFastOn() {
  if (readingFast && (st != St::Reading || millis() - readingFastAt >= READING_STEPS_MS))
    readingFast = false;
  return readingFast;
}
void afterGreeting();   // défini plus bas
// Durée de l'image i de l'animation couleur a : celle du GIF (animColorDurationOf()), sauf
// les cas particuliers ci-dessous (lecture : plus rapide après pas, readingFastOn()).
uint16_t colorFrameMs(uint8_t a, uint16_t i) {
  const uint16_t d = animColorDurationOf(a, i);
  // Vue de nuit, Sparkler : image 4 tenue NIGHT_SPK_HOLD_MS après une détection de pas.
  if (a == AC_SPARKLER && st == St::NightView && nightSpkHold && i == NIGHT_SPK_HOLD_IDX)
    return NIGHT_SPK_HOLD_MS;
  // Sommeil (Color) : image 4 de PikachuSleeps tenue SLEEP_HOLD_MS après SLEEP_HOLD_STEPS pas.
  if (a == AC_PIKACHUSLEEPS && st == St::Sleeping && slpPhase == SLP_HOLD && i == SLEEP_HOLD_IDX)
    return SLEEP_HOLD_MS;
  // Cerf-volant (Color) : dernière image de l'animation tirée après pas allongée de KITE_TAIL_MS.
  if (kiteAfterSteps() && a == kiteAc && i + 1u == ANIMS_COLOR[a].count) return d + KITE_TAIL_MS;
  // Bain (Color) : image 3 de BathTime tenue BATH_HOLD_MS après détection de pas.
  if (a == AC_BATHTIME && bathAfterSteps() && i == BATH_HOLD_IDX) return BATH_HOLD_MS;
  // A_HAPPY1, Rolling (Color) : image 1 tenue ROLL_HOLD_MS après ROLL_STEPS pas.
  if (a == AC_ROLLING && st == St::YawnHappy && rollFinal && i == ROLL_HOLD_IDX) return ROLL_HOLD_MS;
  // Lecture (Color) : animation tirée accélérée pendant la fenêtre de pas (readingFastOn()).
  if (st == St::Reading && danceColorOn() && a == danceAc && readingFastOn())
    return d / 2 > READING_FAST_MIN_MS ? d / 2 : (d < READING_FAST_MIN_MS ? d : READING_FAST_MIN_MS);
  return d;
}
// Animation couleur VColor de l'image d'origine f : PullUpsSuccess à la place de
// PullUpsLost tant que le succès des cubes est en cours (F_BUILDINGBLOCKS_FALL comprise,
// pour qu'il joue en entier) ; SurfSuccess à la place de SurfFirstTime pendant la fenêtre
// de pas de la voiture télécommandée. Réaction au cadeau heartSmiles(true) (giftReaction()) :
// VeryHappy (AC_VERYHAPPY, 6 images) à la place de VeryHappyPikachu ; heartSmiles() lancée par
// randomGreeting() garde VeryHappyPikachu.
bool giftHeartSmiles = false;   // heartSmiles() lancée par giftReaction()
// Réaction au cadeau, thème Color hors VTest (giftColorAnim()) : animation couleur jouée une
// seule fois (toutes ses images, pas de rebouclage), quelle que soit l'image d'origine.
uint8_t giftColorAc = 0xFF;   // = vcolor::NONE hors réaction au cadeau Color
bool giftColorOn() { return st == St::GiftColor && D.vColorTheme && !vTestOn() && giftColorAc != vcolor::NONE; }
uint8_t vColorAnim(uint16_t f, bool still) {
  // Vue de nuit (St::NightView, nightView()) : NighttimeView en boucle (Fireworks une fois
  // après une détection de pas) ou Sparkler selon le tirage, quelle que soit l'image
  // d'origine affichée.
  if (st == St::NightView)
    return (uint8_t)(nightFw ? AC_FIREWORKS : (nightSparkler ? AC_SPARKLER : AC_NIGHTTIMEVIEW));
  // Cerf-volant (Color hors VTest) : FishingPoke (ou l'animation tirée après pas) pour toute
  // image d'origine, écran vide (BLANK) compris.
  if (kiteColorOn()) return kiteAc != vcolor::NONE ? kiteAc : (uint8_t)AC_FISHINGPOKE;
  const uint8_t a = vcolor::animFor(f, still);
  // A_HAPPY2 (Color hors VTest) : danse tirée ou lancée par un pas (danceAc) au lieu de Dance ;
  // A_READING : HulaHoop ou Skipping (danceAc) au lieu de HulaHoop, nextPage comprise.
  if ((a == AC_DANCE || a == AC_HULAHOOP) && danceColorOn()) return danceAc;
  if (a == AC_PULLUPSLOST && blocksAfterSteps())
    return (uint8_t)AC_PULLUPSSUCCESS;
  if (a == AC_SURFFIRSTTIME && rcAfterSteps()) return (uint8_t)AC_SURFSUCCESS;
  if (a == AC_VERYHAPPYPIKACHU && st == St::HeartSmiles && giftHeartSmiles) return (uint8_t)AC_VERYHAPPY;
  return a;
}
// VTest : seule l'animation A_HAPPY1 est jouée, quelle que soit l'image d'origine demandée.
// anims_color n'en a pas de version couleur : séquence d'origine F_HAPPY1 (mêmes images et
// durées que yawnAnim()), en boucle, avancée par colorLoop() et dessinée par showF().
const Step VTEST_SEQ[] = {
  {F_HAPPY1_HAPPYSTAND, 1500}, {F_HAPPY1_HAPPYSTARTSCREAM, 500}, {F_HAPPY1_SCREAM1, 1000},
  {F_HAPPY1_SCREAM2, 1500}, {F_HAPPY1_SCREAM1, 1000}, {F_HAPPY1_SCREAM2, 1500},
  {F_HAPPY1_SCREAM1, 1000}, {F_HAPPY1_HAPPYSTARTSCREAM, 500}, {F_HAPPY1_HAPPYSTAND, 500}};
constexpr uint8_t VTEST_SEQ_N = sizeof(VTEST_SEQ) / sizeof(VTEST_SEQ[0]);
struct { bool on = false; uint8_t i = 0; uint32_t t0 = 0; } VT;   // lecture VTest en cours
void vTestShowCurrent() { lcd::showFrame(VTEST_SEQ[VT.i].f); }
// VTest, AC_WalkWakeScreen (vcolor.h) : au rallumage (wake() -> wwsPending), avant la séquence
// VTEST_SEQ. Pikachu part hors de l'écran à droite et se déplace vers la gauche de WWS_STEP_PX
// px toutes les WWS_STEP_MS ms jusqu'au centre (x = (largeur écran - largeur image) / 2), en
// jouant Wave images 1 à 2 en boucle (durées de Wave) ; au centre, images 3 à 5 une fois, puis
// VTEST_SEQ depuis le début (état normal de VTest). Avancé par colorLoop(), redessiné par
// showF() (retour d'un menu) ; arrêté si le thème change.
// Thème Color (hors VTest), même lecteur (WWS.color) : au rallumage après des pas, wake() tire
// au hasard AC_WalkWakeScreen (même déplacement, vitesse, centre et rendu qu'en VTest) ou
// ComeHere (AC_COMEHERE, centrée, images 1 à 7 une fois, WWS.fixed) ; à la fin,
// wakeColorDone() (comportement normal) au lieu de VTEST_SEQ. Arrêté par clearAll() (menu,
// extinction) ou si le thème change.
constexpr int WWS_STEP_PX = 6;          // déplacement par étape (px écran)
constexpr uint32_t WWS_STEP_MS = 40;    // intervalle entre deux étapes (≈ 150 px/s)
bool wwsPending = false;   // AC_WalkWakeScreen à jouer à la prochaine image VTest (rallumage)
struct {
  bool on = false, arrived = false;
  bool color = false;       // thème Color (hors VTest) : fin -> wakeColorDone()
  bool fixed = false;       // Color, ComeHere : image centrée (showColorFrame()), sans déplacement
  uint8_t src = 0;          // animation couleur des images (vcolor::sourceOf())
  uint16_t i = 0, first = 0, last = 0;
  uint32_t t0 = 0, tm = 0;  // début de l'image en cours / de l'étape de déplacement en cours
  int x = 0, xEnd = 0;      // bord gauche actuel / au centre (px écran)
} WWS;
void wwsShowCurrent() {
  const AnimColorInfo& a = ANIMS_COLOR[WWS.src];
  if (WWS.fixed) { lcd::showColorFrame(animColorFrameIdOf(WWS.src, WWS.i), a.w, a.h); return; }
  lcd::showColorFrameAt(animColorFrameIdOf(WWS.src, WWS.i), a.w, a.h, WWS.x);
}
void wwsRange(bool arrived) {
  uint8_t f = 0, l = 0;
  if (!vcolor::walWakeRange(arrived, f, l)) { f = 0; l = ANIMS_COLOR[WWS.src].count - 1; }
  const uint16_t cnt = ANIMS_COLOR[WWS.src].count;
  WWS.first = f < cnt ? f : cnt - 1;
  WWS.last = l < cnt ? l : cnt - 1;
  if (WWS.first > WWS.last) WWS.first = WWS.last;
  WWS.i = WWS.first;
}
void wwsStart() {
  WWS.on = true; WWS.arrived = false;
  WWS.color = false; WWS.fixed = false;
  WWS.src = vcolor::sourceOf(vcolor::AC_WalkWakeScreen);
  const AnimColorInfo& a = ANIMS_COLOR[WWS.src];
  WWS.x = lcd::screenWidth();   // hors de l'écran, à droite
  WWS.xEnd = (lcd::screenWidth() - lcd::colorFrameWidth(a.w, a.h)) / 2;
  wwsRange(false);
  WWS.t0 = WWS.tm = millis();
  wwsShowCurrent();
}
// Thème Color (hors VTest), rallumage après des pas (wake()) : ac = vcolor::AC_WalkWakeScreen
// (déplacement puis Wave 3 à 5, comme wwsStart()) ou AC_COMEHERE (centrée, toutes ses images
// une fois). Pas de VTEST_SEQ à la fin : wakeColorDone().
void wakeColorDone();   // défini avec wake()
void wwsStartColor(uint8_t ac) {
  VT.on = false;
  CP.anim = vcolor::NONE;
  if (ac == vcolor::AC_WalkWakeScreen) {
    wwsStart();
    WWS.color = true;
    return;
  }
  WWS.on = true; WWS.arrived = true;   // pas de déplacement : lecture unique des images
  WWS.color = true; WWS.fixed = true;
  WWS.src = vcolor::sourceOf(ac);
  WWS.first = 0; WWS.last = ANIMS_COLOR[WWS.src].count - 1; WWS.i = 0;
  WWS.x = WWS.xEnd = 0;
  WWS.t0 = WWS.tm = millis();
  wwsShowCurrent();
}
// Fin de AC_WalkWakeScreen : état normal de VTest (séquence VTEST_SEQ depuis le début) ;
// thème Color : comportement normal (wakeColorDone()).
void wwsDone() {
  WWS.on = false;
  if (WWS.color) { WWS.color = WWS.fixed = false; wakeColorDone(); return; }
  VT.on = true; VT.i = 0; VT.t0 = millis();
  vTestShowCurrent();
}
void wwsLoop() {
  // Thème changé (VTest quitté ; Color : Color quitté ou VTest choisi).
  if (WWS.color ? (!D.vColorTheme || vTestOn()) : !vTestOn()) { WWS.on = false; return; }
  if (mode != Mode::PET) return;                // écran quitté : image figée
  const uint32_t now = millis();
  bool redraw = false;
  if (!WWS.arrived && now - WWS.tm >= WWS_STEP_MS) {   // étape de déplacement
    WWS.tm = now;
    WWS.x = WWS.x - WWS_STEP_PX > WWS.xEnd ? WWS.x - WWS_STEP_PX : WWS.xEnd;
    redraw = true;
    if (WWS.x == WWS.xEnd) {   // centre atteint : images 3 à 5 une fois
      WWS.arrived = true;
      wwsRange(true);
      WWS.t0 = now;
    }
  }
  if (now - WWS.t0 >= animColorDurationOf(WWS.src, WWS.i)) {   // image suivante
    WWS.t0 = now;
    if (WWS.i < WWS.last) ++WWS.i;
    else if (WWS.arrived) { wwsDone(); return; }   // image 5 jouée : fin
    else WWS.i = WWS.first;                        // boucle 1 à 2 pendant le déplacement
    redraw = true;
  }
  if (redraw) wwsShowCurrent();
}
// Plage d'images [first, last] de l'animation couleur a pour l'image d'origine f.
void colorRangeFor(uint16_t f, uint8_t a, bool still, uint16_t& first, uint16_t& last);
void showF(uint16_t f, bool still);   // défini plus bas (argument par défaut : voir ci-dessous)
void colorShowCurrent() {
  const AnimColorInfo& a = ANIMS_COLOR[CP.anim];
  lcd::showColorFrame(animColorFrameIdOf(CP.anim, CP.i), a.w, a.h);
}
void colorLoop() {
  if (WWS.on) { wwsLoop(); return; }   // AC_WalkWakeScreen (VTest, Color) ou ComeHere (Color) en cours
  if (VT.on) {   // VTest : séquence A_HAPPY1 d'origine en boucle (voir VTEST_SEQ)
    if (!vTestOn()) { VT.on = false; return; }   // thème changé
    if (mode != Mode::PET) return;               // écran quitté : image figée
    const uint32_t vnow = millis();
    if (vnow - VT.t0 < VTEST_SEQ[VT.i].ms) return;
    VT.t0 = vnow;
    if (++VT.i >= VTEST_SEQ_N) VT.i = 0;
    vTestShowCurrent();
    return;
  }
  if (CP.anim == vcolor::NONE) return;
  if (!D.vColorTheme || !lcd::colorActive()) { CP.anim = vcolor::NONE; return; }   // remplacée
  if (mode != Mode::PET) return;   // écran quitté (menu en cours d'affichage) : image figée
  const uint32_t now = millis();
  // Château de sable : fin de l'état « après pas » -> retour à DiggingSand sans attendre
  // le prochain changement d'image d'origine (VTest : géré ci-dessus).
  if (!vTestOn() && CP.anim == AC_DIGGINGDIGLETT && !sandAfterSteps() && P.active && P.i < P.n) {
    showF(P.buf[P.i].f, false);
    return;
  }
  // Juice / Waving (VColor) : fin de l'état « après pas » -> retour aux images 1 à 3 sans
  // attendre le prochain changement d'image d'origine.
  if (!vTestOn() && (CP.anim == AC_JUICE || CP.anim == AC_WAVING) && P.active && P.i < P.n) {
    uint16_t first, last;
    colorRangeFor(P.buf[P.i].f, CP.anim, false, first, last);
    if (first != CP.first || last != CP.last) { showF(P.buf[P.i].f, false); return; }
  }
  // Cubes (VColor) : fin de l'état « après pas » -> retour à PullUpsLost sans attendre le
  // prochain changement d'image d'origine.
  if (!vTestOn() && CP.anim == AC_PULLUPSSUCCESS && !blocksAfterSteps() && P.active && P.i < P.n) {
    showF(P.buf[P.i].f, false);
    return;
  }
  // Voiture télécommandée (VColor) : fin de l'état « après pas » -> retour à SurfFirstTime
  // sans attendre le prochain changement d'image d'origine.
  if (!vTestOn() && CP.anim == AC_SURFSUCCESS && !rcAfterSteps() && P.active && P.i < P.n) {
    showF(P.buf[P.i].f, false);
    return;
  }
  // Pikachu fâché (Color) : fin de l'image 1 de PikachuBack (MAD_LOOK_MS) -> image 2 sans
  // attendre le prochain changement d'image d'origine (le Player est arrêté par still()).
  if (!vTestOn() && CP.anim == AC_PIKACHUBACK && st == St::StandMad) {
    uint16_t first, last;
    colorRangeFor(F_STANDMAD_STAND, CP.anim, true, first, last);
    if (first != CP.first || last != CP.last) {
      CP.first = first; CP.last = last; CP.i = first; CP.t0 = now;
      colorShowCurrent();
      return;
    }
  }
  // A_HAPPY1, Rolling (Color) : pas détecté pendant l'image 1 -> retour immédiat au comportement
  // normal, sans attendre la fin de ROLL_HOLD_MS ni ajouter de délai.
  if (!vTestOn() && st == St::YawnHappy && CP.anim == AC_ROLLING && rollAfterSteps() &&
      rollHoldStep) {
    rollingDone();
    return;
  }
  if (now - CP.t0 < colorFrameMs(CP.anim, CP.i)) return;
  CP.t0 = now;
  // Coucher (VColor, F_SLEEP_GOINGTOSLEEP) : Yawn 1 -> 3 une fois, WakingPikachu 4 -> 1 une
  // fois, puis WakingPikachu 3 -> 1 en boucle (voir gtsPhase).
  if (gtsPhase != GTS_NONE && !vTestOn() && (CP.anim == AC_YAWN || CP.anim == AC_WAKINGPIKACHU)) {
    const uint16_t wl = ANIMS_COLOR[AC_WAKINGPIKACHU].count - 1;   // dernière image (4 -> 3)
    if (gtsPhase == GTS_YAWN) {
      if (CP.i < CP.last) ++CP.i;
      else { gtsPhase = GTS_WAKE_DOWN; CP.anim = AC_WAKINGPIKACHU; CP.first = 0;
             CP.last = wl < 3 ? wl : 3; CP.i = CP.last; }
    } else if (gtsPhase == GTS_WAKE_DOWN) {
      if (CP.i > CP.first) --CP.i;
      else { gtsPhase = GTS_WAKE_LOOP; CP.first = 0; CP.last = wl < 2 ? wl : 2; CP.i = CP.last; }
    } else {   // GTS_WAKE_LOOP
      if (CP.i > CP.first) --CP.i; else CP.i = CP.last;
    }
    colorShowCurrent();
    return;
  }
  // Sommeil (Color, St::Sleeping) : fin de l'image 4 de PikachuSleeps -> WakingPikachu si les
  // pas ont continué, sinon reprise de la boucle 1 à 3 ; WakingPikachu jouée une seule fois,
  // puis réveil normal (sleepLateWake()). Voir slpPhase.
  if (slpPhase != SLP_NONE && !vTestOn() && st == St::Sleeping) {
    // image 4 demandée : affichée à la fin de la boucle 1 à 3 en cours (sinon avance normale)
    if (slpPhase == SLP_PENDING && CP.anim == AC_PIKACHUSLEEPS && CP.i >= CP.last) {
      slpPhase = SLP_HOLD;
      slpSteps = 0;   // la fenêtre « si cela continue » commence avec l'image 4
      CP.first = CP.last = CP.i = SLEEP_HOLD_IDX;
      colorShowCurrent();
      return;
    }
    if (slpPhase == SLP_HOLD && CP.anim == AC_PIKACHUSLEEPS) {
      const uint16_t wl = ANIMS_COLOR[AC_WAKINGPIKACHU].count - 1;
      if (slpSteps >= SLEEP_WAKE_STEPS) {   // image 4 seule de WakingPikachu
        slpPhase = SLP_WAKE;
        CP.anim = AC_WAKINGPIKACHU; CP.first = CP.last = SLEEP_WAKE_IDX < wl ? SLEEP_WAKE_IDX : wl;
        slpSteps = 0;
        CP.i = CP.first;
        colorShowCurrent();
        return;
      } else {
        slpPhase = SLP_NONE;
        const uint16_t sl = ANIMS_COLOR[AC_PIKACHUSLEEPS].count - 1;
        CP.first = 0; CP.last = SLEEP_LOOP_LAST < sl ? SLEEP_LOOP_LAST : sl;
      }
      slpSteps = 0;
      CP.i = 0;
      colorShowCurrent();
      return;
    }
    if (slpPhase == SLP_WAKE && CP.anim == AC_WAKINGPIKACHU) {   // image 4 affichée 500 ms
      slpPhase = SLP_NONE;
      slpSteps = 0;
      sleepColorWake();
      return;
    }
  }
  // Cubes (VColor) : succès en attente -> à la fin du cycle de PullUpsLost en cours,
  // PullUpsSuccess démarre depuis sa première image (showF() -> vColorAnim()).
  if (!vTestOn() && CP.anim == AC_PULLUPSLOST && CP.i >= CP.last && blocksPending &&
      (st == St::Busy || st == St::BuildingBlocks) && P.active && P.i < P.n) {
    blocksPending = false;
    blocksSteps = true;
    showF(P.buf[P.i].f, false);
    return;
  }
  // Vue de nuit (Color, St::NightView) : feu d'artifice en attente -> à la fin du cycle de
  // NighttimeView en cours (dernière image affichée pendant toute sa durée), Fireworks
  // démarre depuis sa première image.
  if (!vTestOn() && st == St::NightView && CP.anim == AC_NIGHTTIMEVIEW && nightFwPending &&
      CP.i >= CP.last) {
    nightFwPending = false;
    nightFw = true;
    CP.anim = AC_FIREWORKS; CP.first = 0; CP.last = ANIMS_COLOR[AC_FIREWORKS].count - 1;
    CP.i = 0;
    colorShowCurrent();
    return;
  }
  // Vue de nuit : Fireworks jouée une seule fois (pas de rebouclage) ; à la fin de sa
  // dernière image, retour au comportement normal.
  if (!vTestOn() && st == St::NightView && CP.anim == AC_FIREWORKS && nightFw && CP.i >= CP.last) {
    nightFireworksDone();
    return;
  }
  // Vue de nuit, Sparkler : image 4 demandée -> à la fin de la boucle 1 à 3 en cours
  // (image 3 affichée pendant toute sa durée), image 4 seule, tenue NIGHT_SPK_HOLD_MS.
  if (!vTestOn() && st == St::NightView && CP.anim == AC_SPARKLER && nightSpkPending &&
      !nightSpkHold && CP.i >= CP.last && NIGHT_SPK_HOLD_IDX < ANIMS_COLOR[AC_SPARKLER].count) {
    nightSpkPending = false;
    nightSpkHold = true;
    CP.first = CP.last = CP.i = NIGHT_SPK_HOLD_IDX;
    colorShowCurrent();
    return;
  }
  // Vue de nuit, Sparkler : fin de l'image 4 -> reprise de la boucle sur les images 1 à 3.
  // Placé avant le test « plage d'une seule image » (l'image 4 est une plage d'une image).
  if (!vTestOn() && st == St::NightView && CP.anim == AC_SPARKLER && nightSpkHold) {
    nightSpkHold = false;
    uint16_t first, last;
    colorRangeFor(F_STANDBASIC_STAND, AC_SPARKLER, true, first, last);
    CP.first = first; CP.last = last; CP.i = first;
    colorShowCurrent();
    return;
  }
  // Brossage des dents (Color) : lecture 1 à 5 demandée -> à la fin de la boucle 1 à 2 en
  // cours (image 2 affichée pendant toute sa durée), images 1 à 5 depuis la première.
  if (!vTestOn() && CP.anim == AC_BRUSHTEETH && !brushAfterSteps() && brushPending &&
      CP.i >= CP.last) {
    brushPending = false;
    brushFull = true;
    uint16_t first, last;
    colorRangeFor(F_BRUSHTEETH_BRUSH1, AC_BRUSHTEETH, true, first, last);   // 1 à 5
    CP.first = first; CP.last = last; CP.i = first;
    colorShowCurrent();
    return;
  }
  // Brossage des dents : images 1 à 5 jouées une seule fois (pas de rebouclage) ; à la fin
  // de l'image 5, retour à la boucle sur les images 1 à 2.
  if (!vTestOn() && CP.anim == AC_BRUSHTEETH && brushAfterSteps() && CP.i >= CP.last) {
    brushFull = false;
    uint16_t first, last;
    colorRangeFor(F_BRUSHTEETH_BRUSH1, AC_BRUSHTEETH, true, first, last);   // 1 à 2
    CP.first = first; CP.last = last; CP.i = first;
    colorShowCurrent();
    return;
  }
  // Bain, BathTime (Color) : image 3 demandée -> à la fin de la boucle 1 à 2 en cours (image 2
  // affichée pendant toute sa durée), image 3 seule, tenue BATH_HOLD_MS (colorFrameMs()).
  if (!vTestOn() && CP.anim == AC_BATHTIME && !bathAfterSteps() && bathPending &&
      CP.i >= CP.last) {
    bathPending = false;
    bathHold = true;
    uint16_t first, last;
    colorRangeFor(F_BATH_BATH1, AC_BATHTIME, true, first, last);   // image 3 seule
    CP.first = first; CP.last = last; CP.i = first;
    colorShowCurrent();
    return;
  }
  // Bain, BathTime : fin des BATH_HOLD_MS de l'image 3 -> reprise de la boucle 1 à 2.
  // Placé avant le test « plage d'une seule image » (l'image 3 est une plage d'une image).
  if (!vTestOn() && CP.anim == AC_BATHTIME && bathAfterSteps()) {
    bathHold = false;
    uint16_t first, last;
    colorRangeFor(F_BATH_BATH1, AC_BATHTIME, true, first, last);   // 1 à 2
    CP.first = first; CP.last = last; CP.i = first;
    colorShowCurrent();
    return;
  }
  // Amitié « like », Waving (Color) : lecture 1 à 4 demandée -> à la fin de la boucle 1 à 3 en
  // cours (image 3 affichée pendant toute sa durée), images 1 à 4 depuis la première.
  if (!vTestOn() && CP.anim == AC_WAVING && !likeWaveAfterSteps() && likeWavePending &&
      CP.i >= CP.last) {
    likeWavePending = false;
    likeWaveFull = true;
    uint16_t first, last;
    colorRangeFor(F_STANDLIKE_LEFT, AC_WAVING, true, first, last);   // 1 à 4
    CP.first = first; CP.last = last; CP.i = first;
    colorShowCurrent();
    return;
  }
  // Amitié « like », Waving : images 1 à 4 jouées une seule fois (pas de rebouclage) ; à la fin
  // de l'image 4, retour à la boucle sur les images 1 à 3.
  if (!vTestOn() && CP.anim == AC_WAVING && likeWaveAfterSteps() && CP.i >= CP.last) {
    likeWaveFull = false;
    uint16_t first, last;
    colorRangeFor(F_STANDLIKE_LEFT, AC_WAVING, true, first, last);   // 1 à 3
    CP.first = first; CP.last = last; CP.i = first;
    colorShowCurrent();
    return;
  }
  // Repas, EatApple (Color) : lecture 1 à 4 demandée -> à la fin de la boucle 1 à 2 en cours
  // (image 2 affichée pendant toute sa durée), images 1 à 4 depuis la première.
  if (!vTestOn() && CP.anim == AC_EATAPPLE && !eatAfterSteps() && eatPending && CP.i >= CP.last) {
    eatPending = false;
    eatFull = true;
    uint16_t first, last;
    colorRangeFor(F_EATING_EATINGTOAST, AC_EATAPPLE, true, first, last);   // 1 à 4
    CP.first = first; CP.last = last; CP.i = first;
    colorShowCurrent();
    return;
  }
  // Repas, EatApple : images 1 à 4 jouées une seule fois (pas de rebouclage) ; à la fin de
  // l'image 4, retour au comportement normal (sans EatApple).
  if (!vTestOn() && CP.anim == AC_EATAPPLE && eatAfterSteps() && CP.i >= CP.last) {
    eatAppleDone();
    return;
  }
  // A_HAPPY1, Rolling (Color) : image 1 demandée -> à la fin de la boucle 2 à 4 en cours
  // (image 4 affichée pendant toute sa durée), image 1 seule, tenue ROLL_HOLD_MS (colorFrameMs()).
  if (!vTestOn() && st == St::YawnHappy && CP.anim == AC_ROLLING && !rollAfterSteps() &&
      rollPending && CP.i >= CP.last) {
    rollPending = false;
    rollFinal = true;
    rollHoldStep = false;   // la fenêtre de pas commence avec l'image 1
    uint16_t first, last;
    colorRangeFor(F_HAPPY1_HAPPYSTAND, AC_ROLLING, true, first, last);   // image 1 seule
    CP.first = first; CP.last = last; CP.i = first;
    colorShowCurrent();
    return;
  }
  // A_HAPPY1, Rolling : fin des ROLL_HOLD_MS de l'image 1 sans pas (sinon sortie plus haut) ->
  // reprise de la boucle 2 à 4 ; compteur remis à zéro (ROLL_STEPS nouveaux pas nécessaires).
  // Placé avant le test « plage d'une seule image » (l'image 1 est une plage d'une image).
  if (!vTestOn() && st == St::YawnHappy && CP.anim == AC_ROLLING && rollAfterSteps()) {
    rollFinal = false;
    rollSteps = 0;
    uint16_t first, last;
    colorRangeFor(F_HAPPY1_HAPPYSTAND, AC_ROLLING, true, first, last);   // 2 à 4
    CP.first = first; CP.last = last; CP.i = first;
    colorShowCurrent();
    return;
  }
  // Cerf-volant (Color) : tirage demandé -> à la fin de la boucle 1 à 2 de FishingPoke en
  // cours (image 2 affichée pendant toute sa durée), animation tirée depuis sa première image.
  if (kiteColorOn() && kitePending && kiteAc == vcolor::NONE && CP.anim == AC_FISHINGPOKE &&
      CP.i >= CP.last) {
    static const uint8_t KITE_ACS[] = {AC_FISHINGPOKE, AC_FISHINGCAN, AC_FISHINGLOST};
    kitePending = false;
    kiteAc = KITE_ACS[rnd(0, 2)];
    CP.anim = kiteAc; CP.first = 0; CP.last = ANIMS_COLOR[kiteAc].count - 1; CP.i = 0;
    colorShowCurrent();
    return;
  }
  // Cerf-volant : animation tirée jouée une seule fois (pas de rebouclage) ; à la fin de sa
  // dernière image (allongée, colorFrameMs()), retour à la boucle FishingPoke 1 à 2.
  if (kiteAfterSteps() && CP.anim == kiteAc && CP.i >= CP.last) {
    kiteAc = vcolor::NONE;
    CP.anim = AC_FISHINGPOKE;
    uint16_t first, last;
    colorRangeFor(BLANK, AC_FISHINGPOKE, true, first, last);   // 1 à 2
    CP.first = first; CP.last = last; CP.i = first;
    colorShowCurrent();
    return;
  }
  // A_HAPPY2 (Color hors VTest) : fin du cycle de la danse en cours (dernière image affichée
  // pendant toute sa durée). Pas détecté -> l'autre danse depuis sa première image ; fin de
  // séquence en attente -> retour au comportement normal ; sinon rebouclage (plus bas).
  // A_READING : jamais de changement (dancePending n'y est pas utilisé) : simple rebouclage.
  if (danceColorOn() && CP.anim == danceAc && CP.i >= CP.last) {
    if (dancePending) {
      dancePending = false;
      danceSwitched = true;
      danceAc = danceOther(danceAc);
      CP.anim = danceAc; CP.first = 0; CP.last = ANIMS_COLOR[danceAc].count - 1; CP.i = 0;
      colorShowCurrent();
      return;
    }
    danceSwitched = false;
    if (danceEndWait) { danceEndWait = false; afterGreeting(); return; }
  }
  // Cadeau (Color hors VTest, giftColorAnim()) : animation jouée une seule fois ; dernière
  // image figée jusqu'à la fin de la séquence (rappel afterGreeting()).
  if (giftColorOn() && CP.anim == giftColorAc && CP.i >= CP.last) return;
  if (CP.first == CP.last) return;   // plage d'une seule image : rien à changer
  // Cubes (VColor) : PullUpsSuccess jouée une seule fois ; à la fin de sa dernière image,
  // fin de l'état « après pas » et retour à la boucle PullUpsLost (pas de rebouclage).
  if (!vTestOn() && CP.anim == AC_PULLUPSSUCCESS && CP.i >= CP.last && P.active && P.i < P.n) {
    blocksSteps = false;
    showF(P.buf[P.i].f, false);
    return;
  }
  // Regard après pas (VColor, F_STANDBASIC_LOOK : NiceToMeetYou images 2 à 3) : un seul
  // passage, puis image 3 figée (plage réduite à l'image en cours, déjà affichée : le test
  // « plage d'une seule image » ci-dessus bloque ensuite tout changement). Elle reste jusqu'au
  // prochain showF() (basicAnim() -> standBasic() : plage 1,1, donc retour à l'image 2).
  if (!vTestOn() && CP.anim == AC_NICETOMEETYOU && CP.first == 1 && CP.i >= CP.last) {
    CP.first = CP.last = CP.i;
    return;
  }
  // Chute de la sucette / de la glace (VColor, lickingThrow() : Juice / IceCream images 4 à
  // 5) : un seul passage, puis image 5 figée jusqu'à la fin de la séquence (rappel de
  // lickingThrow()). Plage CP.first..CP.last conservée (pas réduite comme pour NiceToMeetYou) :
  // le test Juice « fin de l'état après pas » ci-dessus ne voit ainsi aucun changement de plage
  // et ne relance pas showF() (qui reviendrait à l'image 4).
  if (!vTestOn() && CP.i >= CP.last && P.active && P.i < P.n &&
      ((CP.anim == AC_JUICE && P.buf[P.i].f == F_LICKING_LOLLYPOPFALL) ||
       (CP.anim == AC_ICECREAM && P.buf[P.i].f == F_LICKING_ICECREAMFALL)))
    return;
  if (++CP.i > CP.last) CP.i = CP.first;
  colorShowCurrent();
}
// Image d'origine f (ou BLANK) ; still : image fixe (still()). Thème VColor, écran de
// Pikachu : animation couleur équivalente s'il y en a une, sinon rendu d'origine.
void showF(uint16_t f, bool still = false);
void stopPlayer() { P.active = false; P.then = nullptr; P.limitAt = 0; }
void seqClear() { stopPlayer(); P.n = 0; }
void seqAdd(uint16_t f, uint16_t ms) { if (P.n < 64) P.buf[P.n++] = {f, ms}; }
void seqAddRange(uint16_t first, uint8_t count, uint16_t ms) { for (uint8_t k = 0; k < count; ++k) seqAdd(first + k, ms); }
void seqStart(bool loop, Fn then = nullptr, uint32_t limitMs = 0) {
  if (P.n == 0) return;
  P.loop = loop; P.then = then; P.i = 0; P.active = true; P.t0 = millis();
  P.limitAt = limitMs ? millis() + limitMs : 0;
  showF(P.buf[0].f);
}
void play(std::initializer_list<Step> s, bool loop, Fn then = nullptr, uint32_t limitMs = 0) {
  seqClear();
  for (const Step& x : s) seqAdd(x.f, x.ms);
  seqStart(loop, then, limitMs);
}
void still(uint16_t f) { stopPlayer(); showF(f, true); }

void playerLoop() {
  if (!P.active) return;
  uint32_t now = millis();
  if (P.limitAt && (int32_t)(now - P.limitAt) >= 0) {
    Fn t = P.then; stopPlayer(); if (t) t(); return;
  }
  if (now - P.t0 < P.buf[P.i].ms) return;
  P.t0 = now;
  if (++P.i >= P.n) {
    if (P.loop) P.i = 0;
    else { Fn t = P.then; stopPlayer(); if (t) t(); return; }
  }
  uint16_t f = P.buf[P.i].f;
  showF(f);
  // Marche : un bip court au moment où une image de pas (walking1/walking2) apparaît.
  // Exécuté uniquement au changement d'image -> un seul bip par pas, non bloquant.
  if (st == St::Walking && (f == F_WALK_WALKING1 || f == F_WALK_WALKING2)) beep(WALK_BEEP_HZ);
}

void showF(uint16_t f, bool still) {
  const uint8_t gts = gtsPhase;   // séquence de coucher en cours (VColor) ; arrêtée par défaut
  gtsPhase = GTS_NONE;
  const uint8_t slp = slpPhase;   // image 4 / WakingPikachu du sommeil (Color) ; arrêtée par défaut
  slpPhase = SLP_NONE;
  if (vTestOn() && mode == Mode::PET && st == St::StandLike) {
    // VTest, A_STANDLIKE (standLike() / standLikeLook()) : images d'origine, sans animation
    // couleur ni séquence A_HAPPY1 (VTEST_SEQ arrêtée, reprise du début en quittant l'état).
    VT.on = false;
    WWS.on = false;   // AC_WalkWakeScreen interrompue (wwsPending non consommé : gardé)
    CP.anim = vcolor::NONE;
    if (f == BLANK) lcd::clear(); else lcd::showFrame(f);
    return;
  }
  if (vTestOn() && mode == Mode::PET) {
    // VTest : image courante de la séquence A_HAPPY1 (VTEST_SEQ) pour toute image d'origine
    // (y compris BLANK) ; démarrée à la première demande, puis avancée par colorLoop().
    // Au rallumage (wwsPending) : AC_WalkWakeScreen d'abord, puis VTEST_SEQ (wwsDone()).
    CP.anim = vcolor::NONE;
    if (WWS.on) { wwsShowCurrent(); return; }
    if (wwsPending) { wwsPending = false; VT.on = false; wwsStart(); return; }
    if (!VT.on) { VT.on = true; VT.i = 0; VT.t0 = millis(); }
    CP.anim = vcolor::NONE;
    vTestShowCurrent();
    return;
  }
  if (!vTestOn()) VT.on = false;   // VTest hors écran de Pikachu : la séquence reprend au retour
  // Thème Color, animation du rallumage (wwsStartColor()) en cours : elle reste affichée
  // jusqu'à sa fin (wakeColorDone()).
  if (WWS.on && WWS.color && D.vColorTheme && !vTestOn() && mode == Mode::PET) {
    CP.anim = vcolor::NONE;
    wwsShowCurrent();
    return;
  }
  if (D.vColorTheme && mode == Mode::PET) {
    // VColor, château de sable après pas : DiggingDiglett pendant SAND_STEPS_MS ; cubes après
    // pas : PullUpsSuccess une fois (fin de cycle de PullUpsLost) ; voiture télécommandée après
    // pas : SurfSuccess pendant JUICE_STEPS_MS (vColorAnim()).
    // Cadeau (Color hors VTest) : animation de giftColorAnim(), prioritaire.
    const uint8_t a = giftColorOn()     ? giftColorAc
                      : sandAfterSteps() ? (uint8_t)AC_DIGGINGDIGLETT
                                         : vColorAnim(f, still);
    if (a != vcolor::NONE) {
      // Sommeil (Color, hors VTest) : image 4 ou WakingPikachu en cours (slpPhase) ; les images
      // de sleepLoop() qui défilent (PikachuSleeps) la laissent continuer.
      if (!vTestOn() && slp != SLP_NONE && st == St::Sleeping && a == AC_PIKACHUSLEEPS &&
          CP.anim != vcolor::NONE && lcd::colorActive()) { slpPhase = slp; return; }
      // Coucher (VColor, hors VTest) : séquence Yawn puis WakingPikachu (gtsPhase,
      // colorLoop()) ; déjà en cours : elle continue.
      if (!vTestOn() && f == F_SLEEP_GOINGTOSLEEP && a == AC_YAWN) {
        if (gts != GTS_NONE && CP.anim != vcolor::NONE && lcd::colorActive()) { gtsPhase = gts; return; }
        if (gtsNoYawn) {   // réveil tardif : pas de Yawn, WakingPikachu 4 -> 1 directement
          gtsNoYawn = false;
          const uint16_t wl = ANIMS_COLOR[AC_WAKINGPIKACHU].count - 1;
          gtsPhase = GTS_WAKE_DOWN;
          CP.anim = AC_WAKINGPIKACHU; CP.first = 0; CP.last = wl < 3 ? wl : 3; CP.i = CP.last; CP.t0 = millis();
          colorShowCurrent();
          return;
        }
        gtsPhase = GTS_YAWN;
        CP.anim = a; CP.first = 0; CP.last = ANIMS_COLOR[a].count - 1; CP.i = 0; CP.t0 = millis();
        colorShowCurrent();
        return;
      }
      uint16_t first, last;
      colorRangeFor(f, a, still, first, last);
      // même animation et même plage : elle continue (sauf en sortie de la séquence de
      // coucher : redémarrage, comme avant, p. ex. WakingPikachu de F_SLEEP_ENTERINGBED)
      if (gts == GTS_NONE && a == CP.anim && first == CP.first && last == CP.last && lcd::colorActive()) return;
      CP.anim = a;
      CP.first = first;
      CP.last = last;
      CP.i = first;
      CP.t0 = millis();
      colorShowCurrent();
      return;
    }
  }
  CP.anim = vcolor::NONE;
  if (f == BLANK) lcd::clear(); else lcd::showFrame(f);
}
void colorRangeFor(uint16_t f, uint8_t a, bool still, uint16_t& first, uint16_t& last) {
  // Plage d'images : celle de f, sinon celle d'une autre image de la séquence en cours
  // (même animation couleur), sinon toute l'animation. Juice : images 1 à 3 (VColor), 1 à 3
  // sans pas et 1 à 5 après pas (vtestAfterSteps(), VTest). SurfFirstTime / SurfSuccess
  // (voiture télécommandée) : images 1 à 3 sans pas, 1 à 5 après pas (rcAfterSteps()).
  // Waving : images 1 à 3 sans pas, 1 à 4 après pas (wavingAfterSteps() en VColor,
  // vtestAfterSteps() en VTest). PullUpsSuccess (cubes) : images 1 à 6 après pas
  // (blocksAfterSteps()). BrushTeeth : images 1 à 2, 1 à 5 pendant la lecture après pas
  // (brushAfterSteps()). EatApple (repas, toast) : images 1 à 2, 1 à 4 pendant la lecture après
  // pas (eatAfterSteps()). FishingPoke (cerf-volant) : images 1 à 2, animation tirée entière
  // après pas (kiteAfterSteps()).
  const bool vt = vTestOn();
  const bool steps = vt ? vtestAfterSteps()
                        : ((a == AC_SURFSUCCESS && rcAfterSteps()) || (a == AC_WAVING && (wavingAfterSteps() || likeWaveAfterSteps())) ||
                           (a == AC_PULLUPSSUCCESS && blocksAfterSteps()) ||
                           (a == AC_BRUSHTEETH && brushAfterSteps()) ||
                           (a == AC_BATHTIME && bathAfterSteps()) ||
                           (a == AC_EATAPPLE && eatAfterSteps()) ||
                           (a == AC_ROLLING && rollAfterSteps()) ||
                           (kiteAfterSteps() && a == kiteAc));
  const uint16_t cnt = ANIMS_COLOR[a].count;
  uint8_t rf = 0, rl = 0;
  bool ranged = vcolor::frameRange(f, a, rf, rl, vt, steps);
  for (uint8_t k = 0; !ranged && !still && k < P.n; ++k)
    if (vcolor::animFor(P.buf[k].f, false) == a) ranged = vcolor::frameRange(P.buf[k].f, a, rf, rl);
  first = ranged ? rf : 0; last = ranged ? rl : cnt - 1;
  // Vue de nuit, Sparkler (Color hors VTest) : boucle sur les images 1 à 3 (l'image 4 n'est
  // jouée qu'après une détection de pas, voir colorLoop()).
  if (!vt && st == St::NightView && a == AC_SPARKLER) { first = 0; last = NIGHT_SPK_LOOP_LAST; }
  // Sommeil, PikachuSleeps (Color hors VTest) : boucle sur les images 1 à 3 (l'image 4 n'est
  // jouée qu'après SLEEP_HOLD_STEPS pas, voir slpPhase et colorLoop()).
  if (!vt && st == St::Sleeping && a == AC_PIKACHUSLEEPS) { first = 0; last = SLEEP_LOOP_LAST; }
  // Pikachu fâché, PikachuBack (Color hors VTest) : image 2 fixe, image 1 pendant MAD_LOOK_MS
  // après pas (madLookOn()).
  if (!vt && st == St::StandMad && a == AC_PIKACHUBACK) first = last = madLookOn() ? 0 : 1;
  // Cadeau (Color hors VTest) : toute l'animation, aucune entrée RANGES ne s'applique.
  if (giftColorOn() && a == giftColorAc) { first = 0; last = cnt - 1; }
  if (last >= cnt) last = cnt - 1;
  if (first > last) first = last;
}

// ------------------------------------------------------------------ minuteurs
enum { T_ACTION, T_AUX1, T_AUX2, T_AUX3, T_COUNT };
struct Timer { uint32_t at; Fn fn; bool on; } T[T_COUNT];
void setTimer(int k, uint32_t ms, Fn fn) { T[k] = {millis() + ms, fn, true}; }
void clearTimer(int k) { T[k].on = false; }
void clearAllTimers() { for (auto& t : T) t.on = false; }
void timersLoop() {
  uint32_t now = millis();
  for (auto& t : T)
    if (t.on && (int32_t)(now - t.at) >= 0) { t.on = false; if (t.fn) t.fn(); }
}
void clearAll() {
  stopPlayer(); clearAllTimers(); brushPending = brushFull = false;
  if (WWS.color) WWS.on = WWS.color = WWS.fixed = false;   // Color : animation du rallumage arrêtée (VTest : inchangé)
  bathPending = bathHold = false;
  eatPending = eatFull = false;
  rollPending = rollFinal = rollHoldStep = false; rollSteps = 0;
  likeWavePending = likeWaveFull = false;
  kitePending = false; kiteAc = vcolor::NONE;
  danceAc = vcolor::NONE; dancePending = danceSwitched = danceEndWait = false;
}

// ------------------------------------------------------------------ affichages composés
void orDigit(uint16_t animId, int digit) { lcd::orFrame(animFrameIdOf(animId, digit)); }
void blitRect(uint16_t src, int sx, int sy, int w, int h, int dx, int dy);
void drawText(const char* t, int x, int y);

// Cloche + état de l'alarme sous l'heure : image d'origine « OFF », ou la même cloche
// suivie de « ON » (même police que le OFF d'origine).
void drawAlarmIcon(bool on) {
  if (!on) { lcd::orFrame(F_CLOCK_ALARMOFF); return; }
  blitRect(F_CLOCK_ALARMOFF, 9, 14, 7, 7, 9, 14);   // cloche seule
  drawText("ON", 18, 15);
}

// Écran horloge : heure (chiffres, deux-points, AM/PM) descendue de CLOCK_TIME_DY pixels de
// la grille (lignes 5-9 -> 7-11) pour la séparer de la date (lignes 0-4). Cloche inchangée.
constexpr int CLOCK_TIME_DY = 2;
// Superpose une image décalée de dy lignes de la grille (pixels hors grille ignorés).
void orFrameShifted(uint16_t id, int dy) {
  if (dy == 0) { lcd::orFrame(id); return; }
  const uint8_t* f = animFrame(id);
  if (!f) return;
  for (int i = 0; i < ANIM_W * ANIM_H; ++i)
    if (f[i >> 3] & (0x80 >> (i & 7))) lcd::setPixel(i % ANIM_W, i / ANIM_W + dy, true);
}

void drawClock(uint8_t h24, uint8_t m, bool dots, int blankField = -1, int dy = 0) {
  // Original : hours = h % 12, pm = h > 12 (bug à midi corrigé : pm = h >= 12)
  lcd::clear();
  if (dots) orFrameShifted(F_CLOCK_DOTS, dy);
  if (blankField != 0) {
    orFrameShifted(animFrameIdOf(A_CLOCK_HOURS, h24 % 12), dy);
    orFrameShifted(animFrameIdOf(A_CLOCK_AMPM, h24 >= 12 ? 1 : 0), dy);
  }
  if (blankField != 1) {
    orFrameShifted(animFrameIdOf(A_CLOCK_MINUTESDECEN, m / 10), dy);
    orFrameShifted(animFrameIdOf(A_CLOCK_MINUTESUNIT, m % 10), dy);
  }
  drawAlarmIcon(D.alarmOn);
}

int friendState() {   // 0 left, 1 mad, 2 ok, 3 likes, 4 loves
  int f = D.friendship;
  if (f <= -1500) return 0;
  if (f <= -500) return 1;
  if (f <= 1500) return 2;
  if (f <= 3000) return 3;
  return 4;
}

void displayState() {
  static const uint16_t S[] = {F_STATUS_LEFT, F_STATUS_MAD, F_STATUS_OK, F_STATUS_LIKES, F_STATUS_LOVES};
  lcd::showFrame(S[friendState()]);
  static const uint16_t POS[] = {A_TOTALSTEPS_UNIT, A_TOTALSTEPS_DEC, A_TOTALSTEPS_CENT,
                                 A_TOTALSTEPS_MIL, A_TOTALSTEPS_MILDEC, A_TOTALSTEPS_MILCENT};
  int32_t v = D.totalSteps;
  for (int k = 0; k < 6; ++k) {
    orDigit(POS[k], v % 10);
    v /= 10;
    if (v == 0) break;
  }
}

void displayWatts() {
  static const uint16_t POS[] = {A_WATTS_UNIT, A_WATTS_DEC, A_WATTS_CENT, A_WATTS_MIL};
  int32_t v = D.watts < 0 ? 0 : (D.watts > 9999 ? 9999 : D.watts);
  for (int k = 0; k < 4; ++k) {
    orDigit(POS[k], v % 10);
    v /= 10;
    if (v == 0) break;
  }
}

int givenAmount() { return gCent * 100 + gDec * 10 + gUnit; }
void resetGiven() { gCent = gDec = gUnit = 0; gSel = 0; }

void drawGift() {
  lcd::clear();
  displayWatts();
  lcd::orFrame(F_GIFT_BASE);
  if (gBlink || gSel != 2) orDigit(A_GIVENWATTS_UNIT, gUnit);
  if (gBlink || gSel != 1) orDigit(A_GIVENWATTS_DEC, gDec);
  if (gBlink || gSel != 0) orDigit(A_GIVENWATTS_CENT, gCent);
  if (gBlink && gSel == 3) {
    if (givenAmount() <= D.watts) lcd::orFrame(F_GIFT_GIVE);
    else { lcd::orFrame(F_GIFT_NOTENOUFF); if (!gNotEnoughAt) gNotEnoughAt = millis() + 500; }
  }
}

void showStepsCounter() { lcd::setSteps(D.steps); }
// Délai propre au mode ÉCO (ECO_SCREEN_OFF_MS), SCREEN_OFF_MS sinon.
void armScreenOff() { offAt = millis() + (D.eco ? ECO_SCREEN_OFF_MS : SCREEN_OFF_MS); }

// ------------------------------------------------------------------ déclarations
void basicAnim(bool avoidActivity = false, bool avoidSleep = false, bool avoidGreeting = false,
               bool avoidEat = false, bool justRestart = false);
void afterGreeting() { basicAnim(true, false, true, true); }
void afterGreetingDelayed1() { setTimer(T_AUX2, 1000, afterGreeting); }
void afterGreetingDelayed15() { setTimer(T_AUX1, 1500, afterGreeting); }
void afterGreetingDelayed2() { setTimer(T_AUX2, 2000, afterGreeting); }

void addFriendship(int amount) {
  D.friendship += amount;
  storage::markDirty();
}

// ------------------------------------------------------------------ animations de base
void standBasic() {
  st = St::Stand;
  play({{F_STANDBASIC_STAND, 3000}, {F_STANDBASIC_EXTEND, 1000}}, true);
}
void standMad() {
  st = St::StandMad;
  madLook = false;              // thème Color : PikachuBack image 2 fixe
  play({{F_STANDMAD_STAND, 3000}, {F_STANDMAD_EXTEND, 1000}}, true);
}
void standLike() {
  st = St::StandLike;
  seqClear();
  for (int k = 0; k < 6; ++k) seqAdd(F_STANDLIKE_LEFT, 500);
  seqAdd(F_STANDLIKE_BACKRIGHT, 500);
  seqAdd(F_STANDLIKE_BACKLEFT, 500);
  for (int k = 0; k < 7; ++k) seqAdd(F_STANDLIKE_RIGHT, 500);
  seqAdd(F_STANDLIKE_BACKLEFT, 500);
  seqAdd(F_STANDLIKE_BACKRIGHT, 500);
  seqStart(true);
}
void standLikeLook() {
  st = St::StandLike;
  seqClear();
  seqAdd(F_STANDLIKE_LOOKLEFT, 600);
  seqAdd(F_STANDLIKE_LOOKRIGHT, 600);
  seqAdd(F_STANDLIKE_HAPPYSTAND1, 2000);
  seqAdd(F_STANDLIKE_HAPPYSTAND2, 2000);
  seqStart(false, [] {  // puis boucle happyStand1/2 toutes les 2 s
    play({{F_STANDLIKE_HAPPYSTAND1, 2000}, {F_STANDLIKE_HAPPYSTAND2, 2000}}, true);
  });
}
void standLove() {
  st = St::StandLove;
  seqClear();
  for (int k = 0; k < 7; ++k) seqAdd(F_STANDLOVE_TAILRIGHTUP, 333);
  seqAdd(F_STANDLOVE_TAILRIGHTDOWN, 333);
  seqAdd(F_STANDLOVE_TAILLEFTDOWN, 333);
  for (int k = 0; k < 9; ++k) seqAdd(F_STANDLOVE_TAILLEFTUP, 333);
  seqAdd(F_STANDLOVE_TAILLEFTDOWN, 333);
  seqAdd(F_STANDLOVE_TAILRIGHTDOWN, 333);
  seqStart(true);
}
void standLoveLook() {
  st = St::StandLove;
  wavingSteps = true;           // thème VColor : Waving images 1 à 4 après pas (WAVING_STEPS_MS)
  wavingStepsAt = millis();
  play({{F_STANDLOVE_HELLOLEFT, 500}, {F_STANDLOVE_HELLORIGHT, 500},
        {F_STANDLOVE_HELLOLEFT, 500}, {F_STANDLOVE_HELLORIGHT, 500}}, false, standLove);
}
void leftAnim() {
  st = St::Left;
  play({{F_STANDLEFT, 500}, {BLANK, 500}}, true);
}
void backFromLeft() {
  st = St::BackFromLeft;
  play({{F_BACKFROMLEFT_FALL, 500}, {F_BACKFROMLEFT_HIT, 500}, {F_BACKFROMLEFT_FALL, 500},
        {F_BACKFROMLEFT_HIT, 500}, {F_BACKFROMLEFT_DIZZYRIGHT, 500}, {F_BACKFROMLEFT_DIZZYLEFT, 500},
        {F_BACKFROMLEFT_DIZZYRIGHT, 500}, {F_BACKFROMLEFT_DIZZYLEFT, 500}, {F_STANDMAD_STAND, 1000}},
       false, [] {
         D.friendship = -1400;
         storage::markDirty();
         basicAnim(true, true, true, true);
       });
}

// ------------------------------------------------------------------ sommeil
uint16_t slp1 = F_SLEEP_FRONTSLEEP, slp2 = F_SLEEP_FRONTSLEEP2;
void sleepLoop() { play({{slp1, 1200}, {slp2, 1200}}, true); }
void sleeping() {
  st = St::Sleeping;
  slpSteps = 0;   // thème Color : compteur de pas du sommeil (image 4, voir slpPhase)
  int h = rtc::hour();
  bool goneSleep = cookie(D.sleepUntil);
  if ((!goneSleep && h == sleepHour()) || randomAnim <= 3) { slp1 = F_SLEEP_FRONTSLEEP; slp2 = F_SLEEP_FRONTSLEEP2; }
  else if (randomAnim <= 6) { slp1 = F_SLEEP_SIDESLEEP; slp2 = F_SLEEP_SIDESLEEP2; }
  else { slp1 = F_SLEEP_BACKSLEEP; slp2 = F_SLEEP_BACKSLEEP2; }
  if (h == sleepHour() && !goneSleep) {
    play({{F_SLEEP_GOINGTOSLEEP, 2000}, {F_SLEEP_ENTERINGBED, 1000}}, false, [] {
      setCookie(D.sleepUntil, COOKIE_1H);
      sleepLoop();
    });
  } else {
    sleepLoop();
  }
}

// ------------------------------------------------------------------ repas / hygiène
uint16_t eatStart, eatNom, eatNom2, eatAngry;
void eating() {
  st = St::Eating;
  int limit = D.reach300 ? 5 : 7;
  bool today300 = cookie(D.today300Until);
  if (randomAnimEat <= limit && !today300) {
    eatStart = F_EATING_EATINGTOAST; eatNom = F_EATING_NOMNOMTOAST; eatNom2 = F_EATING_NOMNOMTOAST2;
    eatAngry = F_EATING_ANGRYTOAST; throwTableOk = true;
  } else if (randomAnimEat >= limit + 1 && (!D.reach300 || randomAnimEat <= 10) && !today300) {
    eatStart = F_EATING_EATINGONIGIRI; eatNom = F_EATING_NONOMONIGIRI; eatNom2 = F_EATING_NONOMONIGIRI2;
    eatAngry = F_EATING_ANGRYONIGIRI; throwTableOk = true;
  } else {
    eatStart = F_EATING_EATINGCHOPSTICKS; eatNom = F_EATING_NOMNOMCHOPSTICKS;
    eatNom2 = F_EATING_NOMNOMCHOPSTICKS2; throwTableOk = false;
  }
  setCookie(D.eatUntil, COOKIE_1H);
  // L'original affiche la 1re image au 1er tick (écran vide 500 ms avant)
  play({{BLANK, 500}, {eatStart, 500}, {eatNom, 500}, {eatNom2, 500}, {eatNom, 500}}, false, [] {
    play({{eatStart, 500}, {eatNom, 500}, {eatNom2, 500}, {eatNom, 500}}, true);
  });
}
// Fin de la lecture 1 à 4 d'EatApple après pas (colorLoop(), thème Color hors VTest) : fin du
// repas et retour au comportement normal, sans relancer le repas (comme après la table
// renversée).
void eatAppleDone() {
  clearAll();
  basicAnim(true, false, true, true);
}
void eatingThrowTable() {
  st = St::Busy;
  play({{eatAngry, 2000}, {F_EATING_ANGRY2, 750}, {F_EATING_ANGRY3, 2500}}, false, [] {
    setCookie(D.throwUntil, COOKIE_1H);
    addFriendship(-200);
    basicAnim(true, true, true, true);
  });
}
void brushTeeth(bool fast = false) {
  st = St::BrushTeeth;
  uint16_t ms = fast ? 500 : 1500;
  setCookie(D.brushUntil, COOKIE_1H);
  play({{F_BRUSHTEETH_BRUSH1, ms}, {F_BRUSHTEETH_BRUSH2, ms}}, true);
}
void bathTime() {
  st = St::BathTime;
  bool shower = !D.reach300 || (randomAnim <= 5 && !cookie(D.today300Until));
  bathLookIsShower = shower;
  if (shower) play({{F_BATH_SHOWER1, 700}, {F_BATH_SHOWER2, 700}}, true);
  else play({{F_BATH_BATH1, 700}, {F_BATH_BATH2, 700}}, true);
  setCookie(D.bathUntil, COOKIE_1H);
}
// Vue de nuit (thème Color hors VTest, reach300, 20 h, bain et brossage faits : appelée par
// basicAnim() seulement). Image d'origine fixe F_STANDBASIC_STAND (rendu de secours si
// l'animation couleur n'est pas affichée) ; vColorAnim() la remplace par NighttimeView en
// boucle (toute l'animation : pas d'entrée RANGES pour AC_NIGHTTIMEVIEW) ou par Sparkler
// (images 1 à 3, colorRangeFor()), tirée au sort à chaque démarrage (une chance sur deux).
void nightView() {
  st = St::NightView;
  nightFwPending = false;
  nightFw = false;
  nightSparkler = rnd(1, 2) == 2;
  nightSpkPending = false;
  nightSpkHold = false;
  still(F_STANDBASIC_STAND);
}
// Fin de Fireworks (colorLoop()) : retour au comportement normal, comme après le regard
// de St::Stand (basicAnim() : NighttimeView de nouveau avant 21 h, sommeil à 21 h).
void nightFireworksDone() {
  nightFw = false;
  basicAnim(true, false, true);
}

// ------------------------------------------------------------------ activités
bool lickIsLolly = true;
void licking() {
  st = St::Licking;
  lickIsLolly = !D.reach300 || (randomAnim <= 5 && !cookie(D.today300Until));
  if (lickIsLolly) play({{F_LICKING_LOLLYPOP1, 1000}, {F_LICKING_LOLLYPOP2, 1000}}, true);
  else play({{F_LICKING_ICECREAM1, 1000}, {F_LICKING_ICECREAM2, 1000}}, true);
}
void lickingThrow() {
  st = St::Busy;
  // Chute : 3000 ms (Original, VTest) ; 2000 ms en thème VColor hors VTest (Juice / IceCream
  // images 4 à 5 une fois, puis image 5 figée : voir colorLoop()).
  const uint16_t fallMs = (D.vColorTheme && !vTestOn()) ? 2000 : 3000;
  play({{(uint16_t)(lickIsLolly ? F_LICKING_LOLLYPOPFALL : F_LICKING_ICECREAMFALL), fallMs}}, false, [] {
    addFriendship(-30);
    randomAnim = rnd(1, 10);
    basicAnim(true, false, true, true);
  });
}
void sandcastle(bool fast = false) {
  st = St::Sandcastle;
  sandSteps = fast;             // thème VColor : DiggingDiglett après pas (SAND_STEPS_MS)
  if (fast) sandStepsAt = millis();
  uint16_t ms = fast ? 500 : 2000;
  play({{F_SANDCASTLE_SAND1, ms}, {F_SANDCASTLE_SAND2, ms}}, true);
}
// nextPage : true quand appelée après la page tournée (pas de nouveau tirage : celui du lancement est gardé).
void reading(bool nextPage = false) {
  st = St::Reading;
  if (!nextPage) { readingDraw(); readingFast = false; }   // thème Color : tirage HulaHoop / Skipping (danceAc), au lancement seulement
  play({{F_READING_SAND1, 800}, {F_READING_SAND2, 800}}, true);
}
void watchTV(bool shake = false) {
  st = St::WatchTV;
  if (shake) play({{F_WATCHTV_STAND1, 800}, {F_WATCHTV_JUMP, 800}}, true);
  else play({{F_WATCHTV_STAND1, 1000}, {F_WATCHTV_STAND2, 1000}}, true);
}
void computer(bool shake = false) {
  st = St::Computer;
  if (shake) play({{F_COMPUTER_STAND, 500}, {F_COMPUTER_TABTAB, 500}}, true);
  else play({{F_COMPUTER_STAND, 1000}, {F_COMPUTER_LOOKUP, 1000}}, true);
}
void buildingBlocks() {
  st = St::BuildingBlocks;
  seqClear();
  seqAdd(F_BUILDINGBLOCKS_HOLD, 1200);
  seqAdd(F_BUILDINGBLOCKS_TRY, 1200);
  for (int k = 1; k < 9; ++k) seqAdd(k % 2 == 0 ? F_BUILDINGBLOCKS_SHAKE : F_BUILDINGBLOCKS_HOLDTRY, 125);
  seqAdd(F_BUILDINGBLOCKS_HOLDTRY, 1200);
  seqStart(true);
}
void buildingBlocksThrow() {
  st = St::Busy;
  blocksPending = true;         // thème VColor : PullUpsSuccess à la fin du cycle de PullUpsLost
  seqClear();
  for (int k = 1; k < 18; ++k) seqAdd(k % 2 == 0 ? F_BUILDINGBLOCKS_SHAKE : F_BUILDINGBLOCKS_HOLDTRY, 125);
  seqAdd(F_BUILDINGBLOCKS_HOLDTRY, 1000);
  seqAdd(F_BUILDINGBLOCKS_FALL, 3000);
  seqStart(false, [] {
    addFriendship(-30);
    randomAnim = rnd(1, 10);
    // Thème VColor (hors VTest) : retour à la boucle des cubes (PullUpsLost) au lieu de
    // basicAnim(), qui passerait en St::Stand (regard F_STANDBASIC_LOOK aux pas suivants).
    if (D.vColorTheme && !vTestOn()) { buildingBlocks(); return; }
    basicAnim(true, false, true, true);
  });
}
uint8_t studySubject = 0;  // 0 history, 1 maths, 2 english
void study(uint8_t subject) {
  studySubject = subject;
  if (isStudySleeping) {
    st = St::SleepStudying;
    play({{F_STUDY_STUDYSLEEP1, 2000}, {F_STUDY_STUDYSLEEP2, 2000}}, true);
    return;
  }
  st = St::Studying;
  still(F_STUDY_STUDYSTAND);
}
void studyAsk() {
  static const uint16_t ASK[] = {F_STUDY_STUDYASKHISTORY, F_STUDY_STUDYASKMATHS, F_STUDY_STUDYASKENGLISH};
  static const uint16_t ANS[] = {F_STUDY_STUDYANSWERHISTORY, F_STUDY_STUDYANSWERMATHS, F_STUDY_STUDYANSWERENGLISH};
  static const uint16_t DUR[] = {2000, 3500, 2500};
  seqClear();
  seqAdd(F_STUDY_STUDYSTAND, 1000);  // tick de l'intervalle d'origine
  seqAdd(ASK[studySubject], 2500);
  seqAdd(F_STUDY_STUDYSTAND, 1500);
  seqAdd(ANS[studySubject], DUR[studySubject]);
  seqStart(false, [] { study(studySubject); });
}
void flyKite(bool fast = false) {
  st = fast ? St::FlyKiteFast : St::FlyKite;
  seqClear();
  if (!fast) {
    seqAddRange(F_FLYINGKITE_KITELEFT1, 23, 600);
    seqAdd(BLANK, 8000);
    seqAddRange(F_FLYINGKITE_KITERIGHT1, 23, 600);
    seqAdd(BLANK, 8000);
  } else {
    seqAddRange(F_FLYINGKITE_KITELEFTFAST1, 8, 600);
    seqAdd(BLANK, 3000);
    seqAddRange(F_FLYINGKITE_KITERIGHTFAST1, 9, 600);
    seqAdd(BLANK, 3000);
  }
  seqStart(true);
}
void playingRC(bool fast = false) {
  st = St::PlayingRC;
  rcSteps = fast;               // thème VColor : SurfSuccess après pas (JUICE_STEPS_MS)
  if (fast) rcStepsAt = millis();
  uint16_t sp = fast ? 400 : 800, back = fast ? 1200 : 2400;
  seqClear();
  for (int k = 0; k < 10; ++k) seqAdd(F_RADIOCONTROL_RADIO1 + k, (k == 4 || k == 9) ? back + sp : sp);
  seqStart(true);
}
void playingYoyo(bool dog = false) {
  st = St::PlayingYoyo;
  seqClear();
  if (dog) {   // tour "promener le chien" une fois, puis retour au yoyo normal
    seqAdd(F_YOYO_YOYODOG1, 400); seqAdd(F_YOYO_YOYODOG2, 400); seqAdd(F_YOYO_YOYODOG3, 400);
    seqAdd(F_YOYO_YOYO2, 400); seqAdd(F_YOYO_YOYO1, 1400);
    seqStart(false, [] { playingYoyo(false); });
    return;
  }
  seqAdd(F_YOYO_YOYO1, 400); seqAdd(F_YOYO_YOYO2, 400); seqAdd(F_YOYO_YOYO3, 400);
  seqAdd(F_YOYO_YOYO2, 400); seqAdd(F_YOYO_YOYO1, 1400);
  seqStart(true);
}

// ------------------------------------------------------------------ salutations / récompenses
void yawnAnim() {
  st = St::YawnHappy;
  rollPending = rollFinal = rollHoldStep = false; rollSteps = 0;   // thème Color : pas comptés depuis ici
  play({{F_HAPPY1_HAPPYSTAND, 1500}, {F_HAPPY1_HAPPYSTARTSCREAM, 500}, {F_HAPPY1_SCREAM1, 1000},
        {F_HAPPY1_SCREAM2, 1500}, {F_HAPPY1_SCREAM1, 1000}, {F_HAPPY1_SCREAM2, 1500},
        {F_HAPPY1_SCREAM1, 1000}, {F_HAPPY1_HAPPYSTARTSCREAM, 500}, {F_HAPPY1_HAPPYSTAND, 500}},
       false, afterGreetingDelayed15);
}
// Pas pendant l'image 1 de Rolling après pas (colorLoop(), thème Color hors VTest) : fin de
// A_HAPPY1 et retour au comportement normal (comme à la fin de la séquence, sans le délai).
void rollingDone() {
  clearAll();
  afterGreeting();
}
void tongueAnim() {
  st = St::Tongue;
  play({{F_TONGUEMAD_START, 2000}, {F_TONGUEMAD_TONGUE1, 500}, {F_TONGUEMAD_TONGUE2, 500},
        {F_TONGUEMAD_TONGUE3, 1000}, {F_TONGUEMAD_TONGUE2, 500}, {F_TONGUEMAD_TONGUE3, 1000},
        {F_TONGUEMAD_TONGUE2, 500}, {F_TONGUEMAD_TONGUE3, 1000}, {F_TONGUEMAD_TONGUE2, 500},
        {F_TONGUEMAD_START, 2000}}, false, afterGreeting);
}
// A_HAPPY2, thème Color (hors VTest) : même délai de 2 s que afterGreetingDelayed2(), puis
// retour au comportement normal, différé à la fin du cycle de danse en cours si un pas a
// demandé l'autre danse et qu'elle n'a pas encore été jouée en entier (voir danceAc).
void danceFinish() {
  if (danceColorOn() && (dancePending || danceSwitched)) danceEndWait = true;
  else afterGreeting();
}
void danceFinishDelayed2() { setTimer(T_AUX2, 2000, danceFinish); }
void happySteps() {
  st = St::HappySteps;
  // Thème Color (hors VTest) : Dance ou DanceTwo au hasard (vColorAnim(), colorLoop()).
  dancePending = danceSwitched = danceEndWait = false;
  danceAc = (D.vColorTheme && !vTestOn()) ? (rnd(1, 2) == 1 ? (uint8_t)AC_DANCE : (uint8_t)AC_DANCETWO)
                                          : vcolor::NONE;
  play({{BLANK, 1000}, {F_HAPPY2_START, 1000}, {F_HAPPY2_RIGHTSTEP, 1000}, {F_HAPPY2_START, 1000},
        {F_HAPPY2_LEFTSTEP, 1000}, {F_HAPPY2_START, 1000}, {F_HAPPY2_RIGHTSTEP, 1000},
        {F_HAPPY2_START, 1000}, {F_HAPPY2_LEFTSTEP, 1000}, {F_HAPPY2_START, 1}}, false,
       danceAc != vcolor::NONE ? danceFinishDelayed2 : afterGreetingDelayed2);
}
void heartSmiles(bool fromGift = false) {
  st = St::HeartSmiles;
  giftHeartSmiles = fromGift;   // thème Color : VeryHappy pour le cadeau (vColorAnim())
  play({{F_HEARTSMILES_STAND, 1000}, {F_HEARTSMILES_LOVERIGHT, 1000}, {F_HEARTSMILES_STAND, 1000},
        {F_HEARTSMILES_LOVELEFT, 1000}, {F_HEARTSMILES_STAND, 1000}, {F_HEARTSMILES_LOVERIGHT, 1000},
        {F_HEARTSMILES_STAND, 1000}}, false, afterGreetingDelayed1);
}
void writingLetter() {
  st = St::WriteLetter;
  play({{F_LETTER_WRITE1, 600}, {F_LETTER_WRITE2, 600}}, true, [] {
    play({{F_LETTER_LETTER, 4000}}, false, afterGreeting);
  }, 16000);
}
void backFlip() {
  st = St::BackFlip;
  play({{BLANK, 500}, {F_BACKFLIP_STAND, 1500}, {F_BACKFLIP_CHARGE, 500}, {F_BACKFLIP_JUMP1, 500},
        {F_BACKFLIP_JUMP2, 500}, {F_BACKFLIP_JUMP3, 500}, {F_BACKFLIP_CHARGE, 500},
        {F_BACKFLIP_STAND, 2000}}, false, afterGreeting);
}
void playPiano() {
  st = St::Piano;
  play({{BLANK, 600}, {F_PIANO_RIGHT, 600}, {F_PIANO_LEFT, 600}}, false, [] {
    play({{F_PIANO_RIGHT, 600}, {F_PIANO_LEFT, 600}}, true, afterGreeting, 18000 - 1800);
  });
}
void flying() {
  st = St::Flying;
  seqClear();
  seqAddRange(F_FLYING_ENTER1, 9, 500);
  seqAdd(BLANK, 9000);
  seqAddRange(F_FLYING_FLYAWAY1, 18, 500);
  seqAdd(BLANK, 1000);
  seqStart(false, afterGreeting);
}
void diving() {   // approximation : l'original superpose des sous-images à 100/200 ms
  st = St::Diving;
  play({{F_DIVING_DIVING1, 1000}, {F_DIVING_DIVING2, 100}, {F_DIVING_DIVING3, 1000}}, true, [] {
    seqClear();
    seqAddRange(F_DIVING_DIVING1, 17, 550);
    seqAdd(BLANK, 500);
    seqStart(false, afterGreeting);
  }, 35000);
}
void rollingBall() {
  st = St::RollingBall;
  seqClear();
  seqAddRange(F_ROLLINGBALL_ROLLINGLEFT1, 18, 500);
  seqAdd(BLANK, 10000);
  seqAddRange(F_ROLLINGBALL_ROLLINGRIGHT1, 18, 500);
  seqAdd(BLANK, 6000);
  seqStart(false, afterGreeting);
}
void playingHorn() {
  st = St::Horn;
  seqClear();
  seqAddRange(F_HORN_HORNLEFT1, 23, 600);
  seqAdd(BLANK, 8000);
  seqAddRange(F_HORN_HORNRIGHT1, 23, 600);
  seqAdd(BLANK, 6000);
  seqStart(false, afterGreeting);
}

void randomGreeting() {
  int r = rnd(1, 10);
  if (!D.reach300) { if (r <= 8) yawnAnim(); else heartSmiles(); }
  else if (!D.reach450) {
    if (r <= 3) heartSmiles(); else if (r <= 6) happySteps(); else if (r <= 8) writingLetter(); else backFlip();
  } else {
    if (r <= 3) backFlip(); else if (r <= 6) playPiano(); else if (r <= 8) playingHorn(); else flying();
  }
}

// Thème Color (hors VTest) : réaction au cadeau = animation couleur ac jouée une seule fois
// (images 1 à n avec leurs durées du GIF), dernière image maintenue GIFT_COLOR_TAIL_MS de plus
// (figée par colorLoop()), puis retour au comportement normal (afterGreeting()).
constexpr uint16_t GIFT_COLOR_TAIL_MS = 1500;   // maintien supplémentaire de la dernière image
void giftColorAnim(uint8_t ac) {
  st = St::GiftColor;
  giftColorAc = ac;
  CP.anim = vcolor::NONE;   // redémarrage depuis l'image 1 même si ac était déjà affichée
  uint32_t total = 0;
  for (uint16_t i = 0; i < ANIMS_COLOR[ac].count; ++i) total += animColorDurationOf(ac, i);
  total += GIFT_COLOR_TAIL_MS;   // dernière image : durée normale + maintien
  if (total > 0xFFFF) total = 0xFFFF;   // durée d'une étape de séquence : uint16_t
  seqClear();
  seqAdd(F_HEARTSMILES_STAND, (uint16_t)total);   // image d'origine : repli seulement
  seqStart(false, [] { giftColorAc = vcolor::NONE; afterGreeting(); });
}

// Réaction au cadeau (updateFriendshipLevel avec isAnim)
void giftReaction(int amount, int originalState) {
  // Thème Color (hors VTest ; Original, Dark et VTest inchangés) : une animation, une fois.
  if (D.vColorTheme && !vTestOn() && amount >= 0 && amount <= 999) {
    if (amount == 0) giftColorAnim(AC_PRESENTTHANKS);
    else if (amount < 100) giftColorAnim(AC_YAWN);
    else if (amount < 300) giftColorAnim(AC_PRESENTTHANKYOU);
    else if (amount < 500) giftColorAnim(AC_PRESENTHAPPY);
    else if (amount < 700) giftColorAnim(AC_PRESENTVERYHAPPY);
    else giftColorAnim(rnd(1, 2) == 1 ? AC_PRESENTWINK : AC_VERYHAPPY);
    return;
  }
  int r = rnd(1, 10);
  if (amount == 0) tongueAnim();
  else if (amount < 100) yawnAnim();
  else if (amount < 300) happySteps();
  else if (amount < 400) { if (r >= 5) heartSmiles(true); else backFlip(); }
  else if (amount < 500) { if (r <= 4 || originalState == 1) heartSmiles(true); else if (r <= 8) backFlip(); else writingLetter(); }
  else if (amount < 700) { if (r <= 3) heartSmiles(true); else if (r <= 6) backFlip(); else writingLetter(); }
  else if (amount < 800) { if (r <= 4) rollingBall(); else if (r <= 8) diving(); else flying(); }
  else if (amount < 899) { if (r <= 3) playPiano(); else if (r <= 6) flying(); else if (r <= 8) diving(); else rollingBall(); }
  else { if (r <= 2) playPiano(); else if (r <= 4) flying(); else if (r <= 6) diving(); else if (r <= 8) rollingBall(); else playingHorn(); }
}

// ------------------------------------------------------------------ basicAnim (cœur)
void basicAnim(bool avoidActivity, bool avoidSleep, bool avoidGreeting, bool avoidEat, bool justRestart) {
  clearAll();
  mode = Mode::PET;
  justRestarted = justRestarted || justRestart;
  avoidActivity = avoidActivity || stopPlaying;
  st = St::Stand;
  int h = rtc::hour(), m = rtc::minute();

  if (D.friendship <= -1500) { leftAnim(); return; }

  if (!avoidSleep && !justRestarted && !isLateAwake && isSleepTime(h)) { sleeping(); return; }

  bool hadEat = cookie(D.eatUntil), brushed = cookie(D.brushUntil), bathed = cookie(D.bathUntil);
  if (!cookie(D.throwUntil) && !justRestarted && !avoidEat && isEatHour(h) && !brushed && m <= 30) {
    if (!hadEat) eating(); else brushTeeth();
    return;
  }
  if (!avoidActivity && !justRestarted && isLickHour(h)) { licking(); return; }
  if (D.friendship <= -500) { standMad(); return; }

  bool t150 = cookie(D.today150Until), t300 = cookie(D.today300Until), t450 = cookie(D.today450Until);
  if (!justRestarted && isBathHour(h) && (!bathed || !brushed)) {
    if (!bathed) bathTime(); else brushTeeth();
    return;
  }
  // Thème Color (hors VTest), palier reach300, de 20 h à 21 h (isBathHour()), bain ET
  // brossage faits : vue de nuit (NighttimeView en boucle) au lieu de la télévision / voiture
  // télécommandée / pose debout. Les cookies d'une heure posés à 20 h ne peuvent dater que de
  // la journée en cours. Tant que l'un des deux manque, le bloc ci-dessus garde la main.
  if (!justRestarted && D.vColorTheme && !vTestOn() && D.reach300 && isBathHour(h) &&
      bathed && brushed) {
    nightView();
    return;
  }
  if (!avoidActivity && isYoyoKiteHour(h) && randomAnim >= 4 &&
      ((D.reach150 && randomAnim > 5) || D.reach300 || t150)) {
    if (randomActivity <= 10 || !D.reach300) flyKite(); else playingYoyo();
    return;
  }
  if (!avoidActivity && isPlayHour(h) && randomAnim >= 4) {
    if (randomActivity <= 7) { if (!D.reach300) sandcastle(); else study(1); }
    else if (randomActivity <= 14) { if (!D.reach300) buildingBlocks(); else study(0); }
    else { if (!D.reach300) reading(); else if (!D.reach450) sandcastle(); else study(2); }
    return;
  }
  if (!avoidActivity && isTvHour(h) && randomAnim <= 4) {
    if (!D.reach300) watchTV();
    else if (!D.reach450) { if (randomActivity <= 10 || t300) playingRC(); else watchTV(); }
    else { if (randomActivity <= 2 || t450) computer(); else if (randomActivity <= 10) watchTV(); else playingRC(); }
    return;
  }
  if (!avoidGreeting && isGreetHour(h)) { randomGreeting(); return; }
  int fs = friendState();
  if (fs == 2) standBasic();
  else if (fs == 3) standLike();
  else standLove();
}

// ------------------------------------------------------------------ marche / pas
void walkingStart() {
  st = St::Walking;
  randomAnim = 3;   // pour éviter de jouer après la marche
  play({{F_WALK_STAND, 750}, {F_WALK_WALKING1, 750}, {F_WALK_STAND, 750}, {F_WALK_WALKING2, 750}}, true);
}
void walkingStop() {
  st = St::Walking;
  still(F_WALK_STAND);
  setTimer(T_AUX1, 2000, [] { basicAnim(true, false, true, true); });
}

// Marche lancée au rallumage (wake()) : elle ne s'arrête pas avant wakeWalkUntil, soit
// WAKE_WALK_MIN_LOOPS boucles complètes de la séquence de walkingStart(). 0 = pas de minimum
// (marche normale : comportement d'origine).
uint32_t wakeWalkUntil = 0;
// Durée d'une boucle de la séquence en cours : somme des durées de ses P.n images.
uint32_t playerLoopMs() {
  uint32_t ms = 0;
  for (uint8_t k = 0; k < P.n; k++) ms += P.buf[k].ms;
  return ms;
}
// Délai avant walkingStop() : 1 s après le dernier pas (d'origine), ou plus si le minimum de la
// marche du rallumage n'est pas encore atteint.
uint32_t walkStopDelay() {
  if (wakeWalkUntil) {
    const int32_t left = (int32_t)(wakeWalkUntil - millis());
    if (left > 1000) return (uint32_t)left;
  }
  return 1000;
}

// walk() de l'original : compteurs, watts, paliers
void countStep() {
  uint8_t df = D.difficulty;
  int32_t limitMil = UNLOCK[df][3];   // fin de partie : propre à la difficulté
  uint8_t ur = unlockRow(df);          // paliers : ligne du mode difficile en limitless
  if (!D.limitless && D.totalSteps >= limitMil) { D.reachEnd = true; return; }
  // Compteur affiché : plus de plafond à 99999 (paliers jusqu'à 1 000 000 pas) ; int32_t en
  // mémoire et en NVS (putInt/getInt), affiché en entier par lcd::setSteps(). Seul garde-fou :
  // pas de débordement de l'int32_t.
  if (D.steps < INT32_MAX) D.steps++;
  D.totalSteps++;
  hackSteps++;
  if (++D.stepsToConvert >= 20) { D.stepsToConvert = 0; D.watts++; }
  if (D.totalSteps > UNLOCK[ur][0] && !D.reach150) { D.reach150 = true; D.today150Until = nowS() + COOKIE_1D; }
  if (D.totalSteps > UNLOCK[ur][1] && !D.reach300) { D.reach300 = true; D.today300Until = nowS() + COOKIE_1D; }
  if (D.totalSteps > UNLOCK[ur][2] && !D.reach450) { D.reach450 = true; D.today450Until = nowS() + COOKIE_1D; }
  if (!D.limitless && D.totalSteps == limitMil) { D.reachEnd = true; storage::saveNow(); }
  storage::markDirty();
}

void showEnd() {
  mode = Mode::END;
  clearAll();
  static const uint16_t E[] = {F_FINALSCREEN_TENKSTEPS, F_FINALSCREEN_HUNDREDKSTEPS, F_FINALSCREEN_MILLIOMSTEPS};
  still(E[D.difficulty]);
  lcd::setMenu(-1);
  showStepsCounter();
  armScreenOff();   // l'écran de fin s'éteint comme les autres (sinon allumé indéfiniment)
}

// Réveil par des pas (St::Sleeping) : Pikachu reste éveillé (isLateAwake), image du coucher
// 2000 ms, puis amitié -200 et retour au comportement normal. Appelé par stepReaction() et,
// thème Color, à la fin de WakingPikachu (colorLoop(), voir slpPhase).
void sleepLateWake() {
  isLateAwake = true;
  clearAll();
  gtsNoYawn = D.vColorTheme && !vTestOn();   // Color : réveil sans Yawn (voir showF())
  still(F_SLEEP_GOINGTOSLEEP);
  gtsNoYawn = false;
  setTimer(T_AUX2, 2000, [] {
    addFriendship(-200);   // réveiller Pikachu fait baisser l'amitié
    basicAnim(true, true, true, true);
  });
}
// Thème Color (hors VTest), fin de l'image 4 de WakingPikachu (colorLoop(), voir slpPhase) :
// réveil direct, sans image du coucher ni Yawn : Pikachu éveillé (isLateAwake), amitié -200
// (comme sleepLateWake()), puis comportement normal.
void sleepColorWake() {
  isLateAwake = true;
  clearAll();
  addFriendship(-200);   // réveiller Pikachu fait baisser l'amitié
  basicAnim(true, true, true, true);
  consecutiveSteps = 0;   // comme après le réveil de stepReaction()
}

// Action différée après une série de pas (ShakingSteps : actionTimeOut)
void stepReaction() {
  vtestSteps = true;            // thème VTest : Juice images 1 à 5 (VTEST_STEPS_MS)
  vtestStepsAt = millis();
  switch (st) {
    case St::Left:
      if (consecutiveSteps >= 20) backFromLeft();
      break;
    case St::Stand:
      clearAll();
      setTimer(T_AUX1, 500, [] { still(F_STANDBASIC_LOOK); });
      setTimer(T_AUX2, 3000, [] { basicAnim(true, false, true); });
      break;
    case St::StandMad:
      clearAll();
      setTimer(T_AUX1, 1000, [] {
        madLook = true;         // thème Color : PikachuBack image 1 pendant MAD_LOOK_MS
        madLookAt = millis();
        still(F_STANDMAD_LOOK);
      });
      setTimer(T_AUX2, 4000, [] { basicAnim(); });
      break;
    case St::Sandcastle:
      sandcastle(true);
      setTimer(T_AUX1, 6000, [] { sandcastle(false); });
      break;
    case St::Reading:
      readingFast = true;       // thème Color : même animation (danceAc), plus rapide
      readingFastAt = millis();
      still(F_READING_NEXTPAGE);
      setTimer(T_AUX1, 1100, [] { reading(true); });
      break;
    case St::WatchTV:
      watchTV(true);
      setTimer(T_AUX1, 3000, [] { watchTV(false); });
      break;
    case St::Computer:
      computer(true);
      setTimer(T_AUX1, 3000, [] { computer(false); });
      break;
    case St::BrushTeeth:
      brushTeeth(true);
      setTimer(T_AUX1, 4000, [] { brushTeeth(false); });
      // Thème Color (hors VTest) : BrushTeeth images 1 à 5 une fois à la fin de la boucle 1 à 2
      // en cours (colorLoop()) ; pas pendant la lecture 1 à 5 : ignorés (pas de rebouclage).
      if (D.vColorTheme && !vTestOn() && !brushFull) brushPending = true;
      break;
    case St::BuildingBlocks: stopPlaying = true; buildingBlocksThrow(); break;
    case St::Licking: stopPlaying = true; lickingThrow(); break;
    case St::StandLike:
      standLikeLook();
      // Thème Color (hors VTest) : Waving images 1 à 4 une fois à la fin de la boucle 1 à 3 en
      // cours (colorLoop()) ; pas pendant la lecture 1 à 4 : ignorés (pas de rebouclage).
      if (D.vColorTheme && !vTestOn() && !likeWaveFull) likeWavePending = true;
      break;
    case St::StandLove: standLoveLook(); break;
    case St::Studying: studyAsk(); break;
    case St::SleepStudying:
      still(F_STUDY_STUDYAWAKE);
      setTimer(T_AUX1, 500, [] { isStudySleeping = false; study(rnd(0, 2)); });
      break;
    case St::PlayingYoyo: playingYoyo(true); break;
    case St::PlayingRC: playingRC(true); break;
    case St::FlyKite:
      // Thème Color (hors VTest) : pas d'écran vide ni de coupure de l'animation couleur
      // (tirage géré par onStep() et colorLoop()) ; passage au cerf-volant rapide conservé.
      if (kiteColorOn()) { setTimer(T_AUX1, 500, [] { flyKite(true); }); break; }
      clearAll();
      lcd::clear();
      setTimer(T_AUX1, 500, [] { flyKite(true); });
      break;
    case St::NightView:
      // Vue de nuit : Fireworks une fois à la fin du cycle de NighttimeView en cours
      // (colorLoop()) ; pas pendant Fireworks : ignorés (pas de rebouclage). Sparkler :
      // image 4 à la fin de la boucle 1 à 3 en cours ; pas pendant l'image 4 : ignorés.
      if (nightSparkler) { if (!nightSpkHold) nightSpkPending = true; }
      else if (!nightFw) nightFwPending = true;
      break;
    case St::BathTime:
      // Thème Color (hors VTest) : BathTime image 3 pendant BATH_HOLD_MS à la fin de la boucle
      // 1 à 2 en cours (colorLoop()), sans regard ni relance ; pas pendant l'image 3 : ignorés.
      if (D.vColorTheme && !vTestOn() && CP.anim == AC_BATHTIME && lcd::colorActive()) {
        if (!bathHold) bathPending = true;
        break;
      }
      clearAll();
      still(bathLookIsShower ? F_BATH_SHOWERLOOK : F_BATH_BATHLOOK);
      setTimer(T_AUX2, 2000, [] { bathTime(); });
      break;
    case St::Eating:
      if (consecutiveSteps >= 15 && throwTableOk) { clearAll(); eatingThrowTable(); }
      // Thème Color (hors VTest), toast (EatApple) : images 1 à 4 une fois à la fin de la boucle
      // 1 à 2 en cours (colorLoop()) ; pas pendant la lecture 1 à 4 : ignorés.
      else if (D.vColorTheme && !vTestOn() && CP.anim == AC_EATAPPLE && !eatFull) eatPending = true;
      break;
    case St::Sleeping:
      // Thème Color (hors VTest) : les pas se sont arrêtés -> compteur de l'image 4 remis à
      // zéro ; image 4 ou WakingPikachu en cours (slpPhase) : colorLoop() décide de la suite.
      if (D.vColorTheme && !vTestOn()) {
        slpSteps = 0;
        if (slpPhase != SLP_NONE) break;
      }
      if (consecutiveSteps >= 15) {
        sleepWakeBase = consecutiveSteps;
        clearAll();
        still(F_SLEEP_ENTERINGBED);
        setTimer(T_AUX1, 4000, [] {
          if (consecutiveSteps - sleepWakeBase < 10) {
            randomAnim = rnd(1, 10);   // change la position de sommeil
            basicAnim(true);
          } else {
            sleepLateWake();
          }
          consecutiveSteps = 0;
        });
        return;   // ne pas remettre consecutiveSteps à 0 tout de suite
      }
      break;
    default: break;
  }
  consecutiveSteps = 0;
}

uint32_t actionDelayFor(St s) {
  switch (s) {
    case St::Studying: case St::SleepStudying: return 2000;
    case St::PlayingYoyo: case St::PlayingRC: return 500;
    case St::FlyKite: return 3000;
    case St::BathTime: return 2500;
    default: return 1000;
  }
}

// ------------------------------------------------------------------ menus
void goBackToPet() {
  setSel = SET_DIFF;
  clearAll();
  resetGiven();
  menuSel = 0;
  armScreenOff();
  basicAnim(false, false, true, avoidEatAfterWalk);
}

void openClock() { clearAll(); mode = Mode::CLOCK; }
void openGift() {
  clearAll();
  mode = Mode::GIFT;
  offAt = 0;   // pas d'extinction pendant le cadeau
  resetGiven();
  gNotEnoughAt = 0;
  if (D.friendship <= -1500) still(F_GIFT_WHEREISPIKACHU);
  else if (!isLateAwake && isSleepTime(rtc::hour())) still(F_GIFT_SLEEPING);
  else drawGift();
}
bool giftInteractive() { return D.friendship > -1500 && (isLateAwake || !isSleepTime(rtc::hour())); }

void giftGive() {
  int amount = givenAmount();
  int orig = friendState();
  if (amount == 0) D.friendship -= 100; else D.friendship += amount;
  D.watts -= amount;
  storage::saveNow();
  clearAll();
  resetGiven();
  mode = Mode::PET;
  menuSel = 0;
  armScreenOff();
  giftReaction(amount, orig);
}

// Copie un rectangle d'une image source vers la grille (pixels allumés seulement).
void blitRect(uint16_t src, int sx, int sy, int w, int h, int dx, int dy) {
  const uint8_t* f = animFrame(src);
  if (!f) return;
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      const int i = (sy + y) * ANIM_W + (sx + x);
      if (f[i >> 3] & (0x80 >> (i & 7))) lcd::setPixel(dx + x, dy + y, true);
    }
}
// Petite police 3x5 (même style que les textes des images d'origine) pour les pages
// luminosité, son et alarme. Chaque ligne : w bits, bit (w-1) = colonne de gauche.
struct Glyph { char c; uint8_t w; uint8_t r[5]; };
const Glyph GLYPHS[] = {
  {'B', 3, {6, 5, 6, 5, 6}}, {'R', 3, {7, 5, 6, 5, 5}}, {'I', 1, {1, 1, 1, 1, 1}},
  {'G', 3, {7, 4, 5, 5, 7}}, {'H', 3, {5, 5, 7, 5, 5}}, {'T', 3, {7, 2, 2, 2, 2}},
  {'0', 3, {7, 5, 5, 5, 7}}, {'1', 3, {2, 6, 2, 2, 7}}, {'2', 3, {7, 1, 7, 4, 7}},
  {'5', 3, {7, 4, 7, 1, 7}}, {'7', 3, {7, 1, 1, 1, 1}}, {'%', 3, {5, 1, 2, 4, 5}},
  {'A', 3, {7, 5, 7, 5, 5}}, {'L', 3, {4, 4, 4, 4, 7}}, {'M', 5, {17, 27, 21, 17, 17}},
  {'O', 4, {6, 9, 9, 9, 6}}, {'N', 4, {9, 13, 11, 9, 9}},
  {'E', 3, {7, 4, 6, 4, 7}}, {'S', 3, {7, 4, 7, 1, 7}}, {'F', 3, {7, 4, 6, 4, 4}},
  {'U', 3, {5, 5, 5, 5, 7}}, {'?', 3, {7, 1, 2, 0, 2}}, {'C', 3, {7, 4, 4, 4, 7}},
  {'D', 3, {6, 5, 5, 5, 6}}, {'V', 3, {5, 5, 5, 5, 2}},
  // Minuscules (page THEME : « Color », « Dark ») : hauteur d'x sur les 3 lignes du bas
  {'o', 3, {0, 0, 7, 5, 7}}, {'l', 1, {1, 1, 1, 1, 1}}, {'r', 3, {0, 0, 7, 4, 4}},
  {'a', 3, {0, 0, 3, 5, 7}}, {'k', 3, {4, 4, 5, 6, 5}},
  // Page TIMER : chiffres manquants, deux-points, tiret (aucune durée) et P (PAUSE)
  {'3', 3, {7, 1, 7, 1, 7}}, {'4', 3, {5, 5, 7, 1, 1}}, {'6', 3, {7, 4, 7, 5, 7}},
  {'8', 3, {7, 5, 7, 5, 7}}, {'9', 3, {7, 5, 7, 1, 7}}, {':', 1, {0, 1, 0, 1, 0}},
  {'-', 3, {0, 0, 7, 0, 0}}, {'P', 3, {7, 5, 7, 4, 4}},
  // Page TIMEZONE : signe du décalage (« UTC+1 », « +1H ») et Z du titre
  {'+', 3, {0, 2, 7, 2, 0}}, {'Z', 3, {7, 1, 2, 4, 7}},
  // Page WIFI : W, point (adresse IP), espace, minuscules du SSID / mot de passe du point d'accès
  {'W', 5, {17, 17, 21, 21, 10}}, {'.', 1, {0, 0, 0, 0, 1}}, {' ', 1, {0, 0, 0, 0, 0}},
  {'p', 3, {0, 6, 5, 6, 4}}, {'c', 3, {0, 0, 3, 4, 3}}, {'e', 3, {0, 2, 5, 6, 3}},
  {'t', 3, {2, 7, 2, 2, 1}}, {'i', 1, {1, 0, 1, 1, 1}}, {'h', 3, {4, 4, 6, 5, 5}},
  {'u', 3, {0, 0, 5, 5, 7}},
  // Page WIFI (point d'accès) : barre oblique de l'étiquette « AP ID/PASS »
  {'/', 3, {1, 1, 2, 4, 4}},
  // Page WIFI (station) : SSID quelconque, reste de l'ASCII imprimable (0x20..0x7E). Minuscules
  // à jambage (g, j, q, y) sur les lignes 1-4 comme « p » ; autres minuscules comme « o ».
  {'J', 3, {1, 1, 1, 5, 7}}, {'K', 3, {5, 5, 6, 5, 5}}, {'Q', 4, {6, 9, 9, 10, 5}},
  {'X', 3, {5, 5, 2, 5, 5}}, {'Y', 3, {5, 5, 2, 2, 2}},
  {'b', 3, {4, 4, 6, 5, 6}}, {'d', 3, {1, 1, 3, 5, 3}}, {'f', 3, {3, 4, 6, 4, 4}},
  {'g', 3, {0, 3, 5, 3, 6}}, {'j', 2, {1, 0, 1, 1, 2}}, {'m', 5, {0, 0, 26, 21, 21}},
  {'n', 3, {0, 0, 6, 5, 5}}, {'q', 3, {0, 3, 5, 3, 1}}, {'s', 3, {0, 0, 3, 2, 6}},
  {'v', 3, {0, 0, 5, 5, 2}}, {'w', 5, {0, 0, 17, 21, 10}}, {'x', 3, {0, 0, 5, 2, 5}},
  {'y', 3, {0, 5, 5, 2, 4}}, {'z', 3, {0, 0, 7, 2, 7}},
  {'!', 1, {1, 1, 1, 0, 1}}, {'"', 3, {5, 5, 0, 0, 0}}, {'#', 5, {10, 31, 10, 31, 10}},
  {'$', 3, {3, 6, 2, 3, 6}}, {'&', 4, {4, 10, 4, 10, 5}}, {'\'', 1, {1, 1, 0, 0, 0}},
  {'(', 2, {1, 2, 2, 2, 1}}, {')', 2, {2, 1, 1, 1, 2}}, {'*', 3, {0, 5, 2, 5, 0}},
  {',', 2, {0, 0, 0, 1, 2}}, {';', 2, {0, 1, 0, 1, 2}}, {'<', 3, {1, 2, 4, 2, 1}},
  {'=', 3, {0, 7, 0, 7, 0}}, {'>', 3, {4, 2, 1, 2, 4}}, {'@', 4, {6, 9, 11, 8, 7}},
  {'[', 2, {3, 2, 2, 2, 3}}, {'\\', 3, {4, 4, 2, 1, 1}}, {']', 2, {3, 1, 1, 1, 3}},
  {'^', 3, {2, 5, 0, 0, 0}}, {'_', 3, {0, 0, 0, 0, 7}}, {'`', 2, {2, 1, 0, 0, 0}},
  {'{', 3, {3, 2, 4, 2, 3}}, {'|', 1, {1, 1, 1, 1, 1}}, {'}', 3, {6, 2, 1, 2, 6}},
  {'~', 4, {0, 5, 10, 0, 0}},
};
void drawText(const char* t, int x, int y) {
  for (; *t; ++t)
    for (const Glyph& g : GLYPHS) {
      if (g.c != *t) continue;
      for (int row = 0; row < 5; ++row)
        for (int col = 0; col < g.w; ++col)
          if (g.r[row] & (1 << (g.w - 1 - col))) lcd::setPixel(x + col, y + row, true);
      x += g.w + 1;
      break;
    }
}
// Largeur en pixels de la grille d'un texte en police 3x5 (pour le centrer).
int textWidth(const char* t) {
  int w = 0;
  for (; *t; ++t)
    for (const Glyph& g : GLYPHS)
      if (g.c == *t) { w += g.w + 1; break; }
  return w > 0 ? w - 1 : 0;
}
void drawTextCentered(const char* t, int y) { drawText(t, (ANIM_W - textWidth(t)) / 2, y); }
// Pointillée de l'en-tête OPTIONS (ligne 6) : les images d'origine ont les points x = 0..30 pairs
// puis 33 et 35 (décalés d'un pixel, 32 absent). On la redessine au pas régulier de 2 :
// x = 0, 2, ..., 34 allumés, impairs éteints (18 points, tous dans la grille 36 x 30).
void fixSettingsDots() {
  for (int x = 0; x < ANIM_W; ++x) lcd::setPixel(x, 6, (x % 2) == 0);
}
// Flèche des images d'origine des réglages (F_SETTINGS_*, F_SETTINGSREL_*, F_SETTINGSBACKUP_*) :
// trait coudé qui part de la 1re ligne de menu et monte vers le coin haut droit. Pixels
// (grille 36 x 30) : pointe et tige lignes 0-5 x = 31..35, raccord sur la pointillée ligne 6
// (x = 29 et x = 31 ; les points x = 0..30 pairs, 33 et 35 restent, comme sur F_SETTINGSDIFF_*),
// trait vertical x = 28 lignes 7-10 et trait horizontal ligne 10 x = 25..27.
// À appeler juste après l'image ou l'en-tête, AVANT les textes (LIMITLESS occupe x = 3..35 ligne 8-12).
void eraseSettingsArrow() {
  for (int y = 0; y <= 5; ++y)
    for (int x = 31; x < ANIM_W; ++x) lcd::setPixel(x, y, false);
  lcd::setPixel(29, 6, false);
  lcd::setPixel(31, 6, false);
  for (int y = 7; y <= 10; ++y) lcd::setPixel(28, y, false);
  for (int x = 25; x <= 27; ++x) lcd::setPixel(x, 10, false);
  fixSettingsDots();
}
// En-tête commun des pages de réglages (OPTIONS + pointillée, lignes 0-7), sans la flèche.
// Les images d'origine (F_SETTINGS_*, F_SETTINGSBACKUP_*, F_SETTINGSREL_*) ne tracent que
// « OPTION » en pixels (lignes 0-4 : O 1..3, P 5..7, T 9..11, I 13, O 15..17, N 19..21) ;
// le « S » final est ajouté ici avec la police 3 x 5 (x = 23..25, lignes 0-4), sans toucher
// aux images. Grille 36 x 30 : « OPTIONS » x = 1..25 ; x = 26..35 restent libres lignes 0-5
// (la flèche x = 31..35 est effacée avant), ligne 5 vide, pointillée ligne 6 inchangée.
constexpr int SET_HEADER_S_X = 23;
void drawSettingsHeader() {
  blitRect(F_SETTINGS_RELDROP, 0, 0, ANIM_W, 8, 0, 0);
  eraseSettingsArrow();
  drawText("S", SET_HEADER_S_X, 0);                         // OPTION -> OPTIONS
}
// Pages DIFF LEVEL et REL DROP : les images d'origine (F_SETTINGS_DIFFLEVEL / F_SETTINGS_RELDROP)
// sont une liste de 3 lignes « RESET » (8-12), « DIFF-LEVEL » (16-20), « REL-DROP » (24-28) avec
// le curseur sur la ligne choisie. La 1re ligne « RESET » (ancienne page de remise à zéro du compteur
// de pas) n'est plus affichée : même mise en page que les autres pages, en-tête OPTIONS puis
// « > DIFF-LEVEL » ou « > REL-DROP » ligne 8, texte copié de l'image d'origine.
// Grille 36 x 30 : « DIFF-LEVEL » x = 5..32, « REL-DROP » x = 5..33, lignes 8-12.
constexpr int SET_DIFF_TEXT_Y = 16, SET_REL_TEXT_Y = 24;   // lignes du texte dans les images d'origine
void drawSettingsTitle(uint16_t f, int srcY) {
  blitRect(f, 5, srcY, ANIM_W - 5, 5, 5, 8);
}
void showDiffLevelSetting() {
  still(BLANK);
  drawSettingsHeader();                                     // en-tête (sans curseur ni flèche)
  blitRect(F_SETTINGSBACKUP_SOUND, 0, 17, 3, 3, 0, 9);       // curseur « > »
  drawSettingsTitle(F_SETTINGS_DIFFLEVEL, SET_DIFF_TEXT_Y);
}
void showRelDropSetting() {
  still(BLANK);
  drawSettingsHeader();                                     // en-tête (sans curseur ni flèche)
  blitRect(F_SETTINGSBACKUP_SOUND, 0, 17, 3, 3, 0, 9);       // curseur « > »
  drawSettingsTitle(F_SETTINGS_RELDROP, SET_REL_TEXT_Y);
}
// Sous-page REL DROP (B sur REL DROP) : images F_SETTINGSREL_ON / OFF sans leur 1re ligne « RESET »
// ni leur ligne « REL-DROP » du bas : en-tête OPTIONS, titre « REL-DROP » ligne 8 (sans curseur),
// puis l'interrupteur ON / OFF d'origine avec son curseur « > », lignes 15-20 (x = 3..29), inchangé.
void showRelToggle() {
  const uint16_t f = D.relOn ? F_SETTINGSREL_ON : F_SETTINGSREL_OFF;
  still(BLANK);
  drawSettingsHeader();                                     // en-tête (sans curseur ni flèche)
  drawSettingsTitle(f, SET_REL_TEXT_Y);
  blitRect(f, 0, 13, ANIM_W, 9, 0, 13);                     // interrupteur + curseur, lignes 13-21
}
// Page luminosité (après ALARM VOL), même mise en page : en-tête OPTIONS, « > BRIGHT » puis le
// niveau en % en dessous. B fait défiler 25 -> 50 -> 75 -> 100 -> 25 %.
void showBrightSetting() {
  still(BLANK);
  drawSettingsHeader();                                     // en-tête (sans curseur ni flèche)
  blitRect(F_SETTINGSBACKUP_SOUND, 0, 17, 3, 3, 0, 9);       // curseur « > » de la ligne SOUND
  drawText("BRIGHT", 5, 8);
  char buf[5];
  snprintf(buf, sizeof(buf), "%u%%", (unsigned)BRIGHT_PCT[D.bright]);
  drawText(buf, 5, 16);
}
// Page SOUND : en-tête OPTIONS, ligne « > SOUND » (image d'origine du menu de sauvegarde) et,
// en dessous, le volume en %, comme la page BRIGHT. B : 0 -> 25 -> 50 -> 75 -> 100 -> 0 %.
void showSoundSetting() {
  still(BLANK);
  drawSettingsHeader();                                     // en-tête (sans curseur ni flèche)
  blitRect(F_SETTINGSBACKUP_SOUND, 0, 16, 24, 5, 0, 8);      // > SOUND, 1re ligne
  char buf[5];
  snprintf(buf, sizeof(buf), "%u%%", (unsigned)VOL_PCT[D.vol]);
  drawText(buf, 5, 16);
}
// Page ALARM VOL (après SOUND), même mise en page : en-tête OPTIONS, « > ALARM » puis
// « VOL » et le volume de la sonnerie en % en dessous. B : 0 -> 25 -> 50 -> 75 -> 100 -> 0 %.
// Grille 36 x 30 : « VOL » x = 5..16, valeur à x = 19 (« 100% » : x = 19..33), lignes 16-20.
void showAlarmVolSetting() {
  still(BLANK);
  drawSettingsHeader();                                     // en-tête (sans curseur ni flèche)
  blitRect(F_SETTINGSBACKUP_SOUND, 0, 17, 3, 3, 0, 9);       // curseur « > »
  drawText("ALARM", 5, 8);
  drawText("VOL", 5, 16);
  char buf[5];
  snprintf(buf, sizeof(buf), "%u%%", (unsigned)VOL_PCT[D.alarmVol]);
  drawText(buf, 19, 16);
}
// Page LIMITLESS (après BRIGHT), même mise en page : en-tête OPTIONS, « > LIMITLESS » puis
// ON / OFF en dessous. B active / désactive l'objectif de pas.
void showLimitSetting() {
  still(BLANK);
  drawSettingsHeader();                                     // en-tête (sans curseur ni flèche)
  blitRect(F_SETTINGSBACKUP_SOUND, 0, 17, 3, 3, 0, 9);       // curseur « > »
  drawText("LIMITLESS", 3, 8);
  drawText(D.limitless ? "ON" : "OFF", 5, 16);
}
// Page ECO (après LIMITLESS), même mise en page : en-tête OPTIONS, « > ECO » puis ON / OFF
// en dessous. B active / désactive l'économie d'énergie (assombrissement, light sleep...).
void showEcoSetting() {
  still(BLANK);
  drawSettingsHeader();                                     // en-tête (sans curseur ni flèche)
  blitRect(F_SETTINGSBACKUP_SOUND, 0, 17, 3, 3, 0, 9);       // curseur « > »
  drawText("ECO", 5, 8);
  drawText(D.eco ? "ON" : "OFF", 5, 16);
}
// Page THEME (après ECO), même mise en page : en-tête OPTIONS, « > THEME » puis « Original »,
// « Remaster », « Ultimate », « Color », « Dark » ou « VTest » en dessous. B fait défiler
// Original -> Remaster -> Ultimate -> Color -> Dark -> VTest -> Original ; Ultimate : mode
// Remaster ou Color tiré au démarrage (storage::drawUltimate()), gardé toute la session ;
// « Ultimate » (29 colonnes) écrit à x = 3 comme « Remaster ». La palette change aussitôt. Remaster
// (D.remasterTheme) : thème Original à l'identique, images colorisées (anims_remaster.*) là où
// elles existent ; « Remaster » (33 colonnes) écrit à x = 3 comme « LIMITLESS » pour tenir
// dans la grille. Color (D.vColorTheme) : palette Original + animations couleur de Pikachu.
// VTest : Color + D.vTestTheme (Juice seule).
void showThemeSetting() {
  still(BLANK);
  drawSettingsHeader();                                     // en-tête (sans curseur ni flèche)
  blitRect(F_SETTINGSBACKUP_SOUND, 0, 17, 3, 3, 0, 9);       // curseur « > »
  drawText("THEME", 5, 8);
  if (D.ultimateTheme) { drawText("Ultimate", 3, 16); return; }   // 29 colonnes, même x que Remaster
  if (storage::remasterOn()) { drawText("Remaster", 3, 16); return; }
  drawText(vTestOn() ? "VTest" : (D.vColorTheme ? "Color" : (D.darkTheme ? "Dark" : "Original")), 5, 16);
}
// Page WIFI MODE (après THEME, avant WIFI) : en-tête OPTIONS, « > WIFI » puis « MODE » et
// le libellé du mode en dessous (AUTO, FORCE OFF, FORCE ON). B fait défiler D.wifiMode
// AUTO -> OFF -> ON -> AUTO (voir wifi_config.h) :
//   AUTO : Wi-Fi sur USB seulement (défaut) ;
//   OFF  : Wi-Fi toujours coupé, même sur USB ;
//   ON   : Wi-Fi aussi sur batterie si > 20 % (coupé à 20 % ou moins, repart à 25 %).
// Pris en compte au tour suivant de wifi_config::loop() (OFF : radio coupée aussitôt).
// « WIFI MODE » sur une ligne ferait 34 px (x = 5..38) : déborde de la grille, d'où 2 lignes.
// Grille 36 x 30 (police 3 x 5, largeur variable : A, U, T, F, D, E 3 px, O, N 4 px, M 5 px,
// 1 px d'espace) :
//   lignes 0-7   en-tête OPTIONS + pointillée (ligne 6), curseur x = 0..2 lignes 9-11
//   lignes 8-12  « WIFI »  x = 5..17
//   lignes 16-20 « MODE »  x = 5..22 (M 5..9, O 11..14, D 16..18, E 20..22)
//   lignes 23-27 libellé du mode, pas de curseur sur cette ligne :
//     « AUTO »      16 px, x = 5..20 ;
//     « FORCE OFF » 35 px (F3 O4 R3 C3 E3 espace1 O4 F3 F3 + 8 px d'écart), x = 0..34
//                   (à x = 5 il irait jusqu'à 39 : hors grille) ;
//     « FORCE ON »  32 px (F3 O4 R3 C3 E3 espace1 O4 N4 + 7 px d'écart), x = 0..31
//                   (à x = 5 il irait jusqu'à 36 : hors grille) ;
//   lignes 28-29 libres
void showWifiForceSetting() {
  static const char* const LABEL[WIFI_SET_COUNT] = {"AUTO", "FORCE OFF", "FORCE ON"};   // index WIFI_SET_*
  static const int8_t LABEL_X[WIFI_SET_COUNT] = {5, 0, 0};   // FORCE OFF / ON trop larges à x = 5
  still(BLANK);
  drawSettingsHeader();                                     // en-tête (sans curseur ni flèche)
  blitRect(F_SETTINGSBACKUP_SOUND, 0, 17, 3, 3, 0, 9);       // curseur « > »
  drawText("WIFI", 5, 8);
  drawText("MODE", 5, 16);
  const uint8_t m = D.wifiMode < WIFI_SET_COUNT ? D.wifiMode : WIFI_SET_AUTO;
  drawText(LABEL[m], LABEL_X[m], 23);
}
// Page RESET (dernière page, après WIFI) : en-tête OPTIONS, titre « RESET » puis les deux choix
// « STEP » et « ALL » ; le curseur « > » est devant le choix sélectionné (pas devant le titre).
// Après un 1er B sur ALL, « SURE? » à la place de « ALL ».
// Grille 36 x 30 (police 3 x 5, 4 px par caractère) :
//   lignes 0-7   en-tête OPTIONS + pointillée (ligne 6)
//   lignes 8-12  « RESET » x = 5..23
//   lignes 16-20 « STEP »  x = 5..19, curseur x = 0..2 lignes 17-19 si sélectionné
//   lignes 23-27 « ALL »   x = 5..15 (« SURE? » x = 5..23), curseur x = 0..2 lignes 24-26
void showResetSetting() {
  static const int ITEM_Y[] = {16, 23};
  still(BLANK);
  drawSettingsHeader();                                     // en-tête (sans curseur ni flèche)
  drawText("RESET", 5, 8);
  drawText("STEP", 5, ITEM_Y[RESET_SEL_STEP]);
  drawText(resetAllPending ? "SURE?" : "ALL", 5, ITEM_Y[RESET_SEL_ALL]);
  blitRect(F_SETTINGSBACKUP_SOUND, 0, 17, 3, 3, 0, ITEM_Y[resetSel] + 1);   // curseur « > »
}
// Page WIFI (après WIFI MODE, avant RESET), lecture seule (B sans effet) :
//   point d'accès (wifi_config::apActive()) : SSID et mot de passe ensemble, sans curseur,
//     en-tête complet comme les autres pages. Grille 36 x 30 :
//       lignes 0-7   en-tête OPTIONS + pointillée (ligne 6), sans la flèche (eraseSettingsArrow())
//       ligne 8      libre
//       lignes 9-13  « AP ID/PASS » (x = 0..34)
//       lignes 16-20 WIFI_AP_SSID  (« Pikachu »  : x = 5..29)
//       lignes 23-27 WIFI_AP_PASS  (« pikapika » : x = 5..31) ; lignes 28-29 libres.
//     Constantes de config.h passées à WiFi.softAP() par startAp() ; une valeur de plus de
//     31 px (x > 35) serait tronquée.
//   station connectée (wifi_config::staIp() et staSsid()) : en-tête complet, puis
//       lignes 8-12   curseur « > » (x = 0..2, lignes 9-11) + SSID (zone x = 5..35, 31 px) ;
//       lignes 13-15  libres
//       lignes 16-20  adresse IP complète (zone x = 5..35, 31 px) ; lignes 21-29 libres.
//     Texte plus large que sa zone : défilement vers la gauche (WifiMarquee, wifiMarqueeTick()),
//     chaque ligne indépendamment ; sinon texte fixe.
//   sinon (radio coupée, scan, connexion en cours) : « > WIFI » ligne 8, « OFFLINE » ligne 16.
// dynamicScreens() la redessine quand le mode Wi-Fi, l'adresse IP ou le SSID change (wifiInfoSig()).
uint64_t wifiInfoSig() {
  uint8_t ip[4];
  if (wifi_config::apActive()) return 2ULL << 32;
  if (wifi_config::staIp(ip)) {
    char ssid[33];
    uint32_t h = 0;                                          // empreinte du SSID (bits 34..63)
    if (wifi_config::staSsid(ssid, sizeof(ssid)))
      for (const char* p = ssid; *p; ++p) h = h * 31 + (uint8_t)*p;
    return ((uint64_t)(h & 0x3FFFFFFFu) << 34) | (1ULL << 32) |
           ((uint32_t)ip[0] << 24) | ((uint32_t)ip[1] << 16) | ((uint32_t)ip[2] << 8) | ip[3];
  }
  return 0;
}
// SSID prêt à afficher (police 3x5) : caractère sans glyphe (contrôle, ou caractère UTF-8
// multi-octets, compté une seule fois) remplacé par « ? ». Pas de troncature (défilement).
void sanitizeSsid(const char* src, char* out, size_t n) {
  size_t k = 0;
  for (const char* p = src; *p && k + 1 < n; ++p) {
    const uint8_t c = (uint8_t)*p;
    if (c >= 0x80 && c <= 0xBF) continue;                    // suite d'un caractère UTF-8
    out[k++] = (c >= 0x20 && c <= 0x7E) ? (char)c : '?';
  }
  out[k] = 0;
}
// Page WIFI (station) : ligne de texte dans la zone x = WIFI_LINE_X..ANIM_W-1 (31 px), 5 lignes
// de haut. Plus large que la zone : défilement vers la gauche de 1 px toutes les
// WIFI_SCROLL_STEP_MS, arrêt WIFI_SCROLL_HOLD_START_MS au début, WIFI_SCROLL_HOLD_END_MS quand
// la fin du texte atteint le bord droit, puis retour au début. Pixels hors zone jamais allumés.
constexpr int WIFI_LINE_X = 5, WIFI_LINE_W = ANIM_W - WIFI_LINE_X;   // 31 px
constexpr uint32_t WIFI_SCROLL_STEP_MS = 200, WIFI_SCROLL_HOLD_START_MS = 1200,
                   WIFI_SCROLL_HOLD_END_MS = 800;
struct WifiMarquee {
  char text[33];
  int y;          // 1re ligne de la grille (8 : SSID, 16 : IP)
  int w;          // largeur du texte en px (textWidth())
  int off;        // décalage vers la gauche en px (0..w - WIFI_LINE_W)
  uint32_t at;    // millis() du dernier changement
};
WifiMarquee wifiLines[2];
bool wifiScrollOn = false;   // page WIFI en station connectée
// Texte décalé de off px vers la gauche, découpé à la zone [x0, ANIM_W - 1] ; zone effacée avant.
void drawWifiLine(const WifiMarquee& m) {
  for (int y = m.y; y < m.y + 5; ++y)
    for (int x = WIFI_LINE_X; x < ANIM_W; ++x) lcd::setPixel(x, y, false);
  int x = WIFI_LINE_X - m.off;
  for (const char* t = m.text; *t && x < ANIM_W; ++t)
    for (const Glyph& g : GLYPHS) {
      if (g.c != *t) continue;
      for (int row = 0; row < 5; ++row)
        for (int col = 0; col < g.w; ++col) {
          const int px = x + col;
          if (px >= WIFI_LINE_X && px < ANIM_W && (g.r[row] & (1 << (g.w - 1 - col))))
            lcd::setPixel(px, m.y + row, true);
        }
      x += g.w + 1;
      break;
    }
}
void wifiLineInit(WifiMarquee& m, const char* t, int y, uint32_t now) {
  snprintf(m.text, sizeof(m.text), "%s", t);
  m.y = y;
  m.w = textWidth(m.text);
  m.off = 0;
  m.at = now;
  drawWifiLine(m);
}
// Appelée par dynamicScreens() : avance chaque ligne trop large d'un pas si son délai est écoulé.
void wifiMarqueeTick(uint32_t now) {
  for (WifiMarquee& m : wifiLines) {
    const int maxOff = m.w - WIFI_LINE_W;
    if (maxOff <= 0) continue;                               // tient dans la zone : fixe
    const uint32_t wait = m.off == 0 ? WIFI_SCROLL_HOLD_START_MS
                        : m.off >= maxOff ? WIFI_SCROLL_HOLD_END_MS : WIFI_SCROLL_STEP_MS;
    if (now - m.at < wait) continue;
    m.at = now;
    m.off = m.off >= maxOff ? 0 : m.off + 1;
    drawWifiLine(m);
  }
}
void showWifiSetting() {
  still(BLANK);
  constexpr int X = 5;
  wifiShownSig = wifiInfoSig();
  wifiScrollOn = false;
  uint8_t ip[4];
  if (wifi_config::apActive()) {
    drawSettingsHeader();                                     // en-tête (avec pointillés, sans curseur ni flèche)
    drawText("AP ID/PASS", 0, 9);                             // sans curseur « > »
    drawText(WIFI_AP_SSID, X, 16);
    drawText(WIFI_AP_PASS, X, 23);
    return;
  }
  drawSettingsHeader();                                     // en-tête (sans curseur ni flèche)
  blitRect(F_SETTINGSBACKUP_SOUND, 0, 17, 3, 3, 0, 9);       // curseur « > »
  if (wifi_config::staIp(ip)) {
    char ssid[33], shown[33];
    if (!wifi_config::staSsid(ssid, sizeof(ssid))) ssid[0] = 0;
    sanitizeSsid(ssid, shown, sizeof(shown));
    char buf[16];
    snprintf(buf, sizeof(buf), "%u.%u.%u.%u", ip[0], ip[1], ip[2], ip[3]);
    const uint32_t now = millis();
    wifiLineInit(wifiLines[0], shown, 8, now);               // SSID, lignes 8-12
    wifiLineInit(wifiLines[1], buf, 16, now);                // adresse IP, lignes 16-20
    wifiScrollOn = true;
  } else {
    drawText("WIFI", X, 8);
    drawText("OFFLINE", X, 16);
  }
}
void showSettings() {
  resetAllPending = false;             // tout changement de page annule la confirmation
  resetSel = RESET_SEL_STEP;           // arrivée sur la page RESET : curseur sur STEP
  if (setSel == SET_RESET) showResetSetting();
  else if (setSel == SET_SOUND) showSoundSetting();
  else if (setSel == SET_ALARM_VOL) showAlarmVolSetting();
  else if (setSel == SET_BRIGHT) showBrightSetting();
  else if (setSel == SET_LIMIT) showLimitSetting();
  else if (setSel == SET_ECO) showEcoSetting();
  else if (setSel == SET_THEME) showThemeSetting();
  else if (setSel == SET_WIFI) showWifiSetting();
  else if (setSel == SET_WIFI_FORCE) showWifiForceSetting();
  else if (setSel == SET_REL) showRelDropSetting();
  else showDiffLevelSetting();                                 // SET_DIFF
}
// Ouverture des réglages (page DIFF LEVEL), commune à l'icône 3 + B et à C long.
void openSettings() {
  clearAll();
  mode = Mode::SETTINGS;
  setSel = SET_DIFF;
  showSettings();
}
void showDiff(bool selected) {
  static const uint16_t N[] = {F_SETTINGSDIFF_EASY, F_SETTINGSDIFF_MEDIUM, F_SETTINGSDIFF_HARD};
  static const uint16_t S[] = {F_SETTINGSDIFF_EASYSELECTED, F_SETTINGSDIFF_MEDIUMSELECTED, F_SETTINGSDIFF_HARDSELECTED};
  still(selected ? S[diffSel] : N[diffSel]);
  fixSettingsDots();                                       // pointillée au pas régulier
}

// ------------------------------------------------------------------ alarme
// Page ALARM (2e page du menu horloge, C depuis l'heure) : heure de l'alarme avec la même
// présentation que l'horloge, la cloche ON/OFF, et le texte ALARM en dessous.
void drawAlarmPage(uint8_t h24, uint8_t m, int blankField = -1) {
  drawClock(h24, m, true, blankField, CLOCK_TIME_DY);   // heure descendue comme sur l'écran horloge
  drawText("ALARM", 7, 23);
}
void openAlarmPage() { clearAll(); mode = Mode::ALARM; drawAlarmPage(D.alarmH, D.alarmM); }
void startAlarmSetting() {
  clearAll();
  mode = Mode::ALARM_SET;
  asField = 0;
  asH = D.alarmH;
  asM = D.alarmM;
  offAt = 0;   // pas d'extinction pendant le réglage (comme le réglage de l'heure)
}

// Sonnerie non bloquante, cadencée par millis() depuis alarmLoop().
bool ringing = false;
uint32_t ringStart = 0;
bool ringVibDone = false;         // vibration du motif courant déjà lancée
uint32_t ringPeriod = 0;          // index du motif courant
uint32_t lastAlarmMinute = 0;     // minute (epoch/60) du dernier déclenchement : 1 seul par minute

void stopRinging() {
  ringing = false;
  power::stopSound();   // sans relancer l'ampli s'il est déjà coupé
  applyVolume();        // fin de sonnerie : retour au volume général des bips
}
void wake();
void alarmLoop() {
  const uint32_t now = millis();
  // Déclenchement : alarme active et heure RTC == heure de l'alarme (une fois par minute).
  // Pas pendant le démarrage (RESTART / POKEBALL) ni pendant un réglage d'heure ou d'alarme.
  if (!ringing && D.alarmOn && mode != Mode::RESTART && mode != Mode::POKEBALL &&
      mode != Mode::CLOCK_SET && mode != Mode::ALARM_SET) {
    const uint32_t minuteNow = rtc::epoch() / 60;
    if (minuteNow != lastAlarmMinute && rtc::hour() == D.alarmH && rtc::minute() == D.alarmM) {
      lastAlarmMinute = minuteNow;
      if (mode == Mode::OFF) wake();   // écran en veille : on le rallume
      else if (offAt) armScreenOff();  // repousse l'extinction si elle est armée
      ringing = true;
      ringStart = now;
      ringVibDone = false;
      ringPeriod = 0;
    }
  }
  if (!ringing) return;
  const uint32_t el = now - ringStart;
  if (el >= ALARM_RING_MS || !D.alarmOn) { stopRinging(); return; }
  const uint32_t period = el / ALARM_PERIOD_MS;
  if (period != ringPeriod) { ringPeriod = period; ringVibDone = false; }
  if (!ringVibDone) { ringVibDone = true; vibrate(ALARM_VIB_MS); }   // début de chaque motif
  // Son : extrait ALARM_PCM lu en boucle par la tâche audio (non bloquant) jusqu'à stopRinging().
  // Volume dédié de la page ALARM VOL (D.alarmVol), rien à 0 % (la vibration reste).
  // Relancé si plus rien ne joue (1er passage, ou un bip a remplacé la lecture).
  // power::playPcm() rallume l'ampli (wake() a déjà remis le CPU à 240 MHz).
  if (D.alarmVol > 0 && !board::audioPlaying()) {
    applyAlarmVolume();
    power::playPcm(ALARM_PCM, ALARM_PCM_LEN, ALARM_PCM_RATE, true);
  }
}

// ------------------------------------------------------------------ minuteur
// Page TIMER (3e page du menu horloge, C depuis ALARM). Décompte basé sur millis() (qui
// continue pendant le light sleep), vérifié à chaque tour de pet::loop() : il continue écran
// éteint et dans les autres menus. Durée réglable de 1 min à 99 h 59 min (D.timerMin, clé NVS
// "timerMin", 0 = jamais réglée -> démarrage impossible).
//   Arrêté : B démarre (sans durée : ouvre le réglage), B long règle la durée.
//   En cours : B met en pause ; en pause : B reprend. B long annule (retour à la durée réglée).
//   Réglage : A / C -/+ sur le champ qui clignote, B heures -> minutes -> validation, A long annule.
// À zéro : même sonnerie que l'alarme (ALARM_PCM, volume D.alarmVol, ALARM_RING_MS au plus),
// arrêtée par n'importe quel bouton.
enum class TSt : uint8_t { IDLE, RUN, PAUSE };
TSt tst = TSt::IDLE;
uint32_t tEndMs = 0;              // RUN : millis() de fin
uint32_t tLeftMs = 0;             // PAUSE : temps restant
uint8_t tsField = 0, tsH = 0, tsM = 0;   // réglage (provisoire, enregistré à la validation)

bool timerRinging = false;
uint32_t tRingStart = 0;
bool tRingVibDone = false;
uint32_t tRingPeriod = 0;

uint32_t timerRemainingMs() {
  if (tst == TSt::PAUSE) return tLeftMs;
  if (tst != TSt::RUN) return (uint32_t)D.timerMin * 60000UL;
  const int32_t left = (int32_t)(tEndMs - millis());
  return left > 0 ? (uint32_t)left : 0;
}
// Grille 36 x 30 : « TIMER » ligne 4, temps H:MM:SS centré ligne 12, état ligne 21.
void drawTimerPage() {
  lcd::clear();
  drawTextCentered("TIMER", 4);
  char buf[12];
  if (mode == Mode::TIMER_SET) {
    // Réglage : HH:MM, le champ sélectionné clignote (éteint 200 ms toutes les 600 ms)
    const bool blinkOff = (millis() % 600) < 200;
    char hh[4], mm[4];
    snprintf(hh, sizeof(hh), "%02u", (unsigned)tsH);
    snprintf(mm, sizeof(mm), "%02u", (unsigned)tsM);
    if (blinkOff && tsField == 0) hh[0] = 0;
    if (blinkOff && tsField == 1) mm[0] = 0;
    // Position fixe (largeur de « 00:00 ») pour que rien ne bouge pendant le clignotement
    const int x0 = (ANIM_W - textWidth("00:00")) / 2;
    drawText(hh, x0, 12);
    drawText(":", x0 + 8, 12);
    drawText(mm, x0 + 10, 12);
    drawTextCentered("SET", 21);
    return;
  }
  if (tst == TSt::IDLE && D.timerMin == 0) {
    drawTextCentered("-:--:--", 12);   // aucune durée réglée
  } else {
    const uint32_t s = (timerRemainingMs() + 999) / 1000;   // arrondi à la seconde supérieure
    snprintf(buf, sizeof(buf), "%lu:%02lu:%02lu", (unsigned long)(s / 3600),
             (unsigned long)(s / 60 % 60), (unsigned long)(s % 60));
    drawTextCentered(buf, 12);
  }
  if (tst == TSt::PAUSE && (millis() % 1000) < 500) drawTextCentered("PAUSE", 21);
}
void openTimerPage() { clearAll(); mode = Mode::TIMER; drawTimerPage(); }
void startTimerSetting() {
  clearAll();
  mode = Mode::TIMER_SET;
  tsField = 0;
  tsH = D.timerMin / 60;   // dernière durée réglée (00:00 au premier usage)
  tsM = D.timerMin % 60;
  offAt = 0;   // pas d'extinction pendant le réglage (comme l'alarme)
  drawTimerPage();
}
void timerStart() {
  if (D.timerMin == 0) return;   // jamais réglé : démarrage impossible
  tEndMs = millis() + (uint32_t)D.timerMin * 60000UL;
  tst = TSt::RUN;
}
void timerPause() { tLeftMs = timerRemainingMs(); tst = TSt::PAUSE; }
void timerResume() { tEndMs = millis() + tLeftMs; tst = TSt::RUN; }
void timerCancel() { tst = TSt::IDLE; }

void stopTimerRinging() {
  timerRinging = false;
  power::stopSound();
  applyVolume();        // retour au volume général des bips
}
void timerLoop() {
  const uint32_t now = millis();
  // Fin du décompte. Reportée (le décompte reste à 0) pendant le démarrage et les réglages
  // d'heure / d'alarme, comme le déclenchement de l'alarme.
  if (tst == TSt::RUN && (int32_t)(now - tEndMs) >= 0 && mode != Mode::RESTART &&
      mode != Mode::POKEBALL && mode != Mode::CLOCK_SET && mode != Mode::ALARM_SET) {
    tst = TSt::IDLE;                 // la durée réglée reste prête pour le prochain départ
    if (mode == Mode::OFF) wake();   // écran en veille : on le rallume
    else if (offAt) armScreenOff();  // repousse l'extinction si elle est armée
    timerRinging = true;
    tRingStart = now;
    tRingVibDone = false;
    tRingPeriod = 0;
  }
  if (!timerRinging) return;
  const uint32_t el = now - tRingStart;
  if (el >= ALARM_RING_MS) { stopTimerRinging(); return; }
  const uint32_t period = el / ALARM_PERIOD_MS;
  if (period != tRingPeriod) { tRingPeriod = period; tRingVibDone = false; }
  if (!tRingVibDone) { tRingVibDone = true; vibrate(ALARM_VIB_MS); }
  // Même extrait PCM et même volume que l'alarme, relancé si plus rien ne joue.
  if (D.alarmVol > 0 && !board::audioPlaying()) {
    applyAlarmVolume();
    power::playPcm(ALARM_PCM, ALARM_PCM_LEN, ALARM_PCM_RATE, true);
  }
}

// ------------------------------------------------------------------ fuseau horaire
// Page TIMEZONE (4e page du menu horloge, C depuis TIMER) : décalage UTC courant (D.tzOffset,
// clé NVS "tz", TZ_OFFSET_MIN_H..TZ_OFFSET_MAX_H, défaut UTC+1). B ouvre le sous-menu :
//   « -1H », « +1H », « RETOUR » ; A / C déplacent le curseur « > », B exécute le choix.
//   -1H / +1H : décalage modifié (bornes respectées), enregistré en NVS et affiché aussitôt ;
//   la synchronisation NTP l'utilise (wifi_config::timezoneChanged(), voir wifi_config.h).
//   RETOUR ou A long : retour à la page TIMEZONE.
// Pas de changement d'heure automatique : heure d'été de Paris = UTC+2 (+1H au printemps,
// -1H à l'automne).
uint8_t tzSel = 0;                        // 0 « -1H », 1 « +1H », 2 « RETOUR »
constexpr uint8_t TZ_SEL_LAST = 2;
void tzLabel(char* buf, size_t n) { snprintf(buf, n, "UTC%+d", (int)D.tzOffset); }   // UTC+1, UTC-5
// Grille 36 x 30 : « TIMEZONE » ligne 4, décalage centré ligne 12 (même mise en page que TIMER).
void drawTzPage() {
  lcd::clear();
  drawTextCentered("TIMEZONE", 4);
  char buf[8];
  tzLabel(buf, sizeof(buf));
  drawTextCentered(buf, 12);
}
// Sous-menu : décalage centré ligne 1, puis les 3 choix lignes 9, 16, 23 (x = 5) et le curseur
// « > » de la page des réglages devant le choix sélectionné (x = 0..2, comme les réglages).
void drawTzMenu() {
  static const char* const ITEMS[] = {"-1H", "+1H", "RETOUR"};
  static const int ITEM_Y[] = {9, 16, 23};
  lcd::clear();
  char buf[8];
  tzLabel(buf, sizeof(buf));
  drawTextCentered(buf, 1);
  for (uint8_t i = 0; i <= TZ_SEL_LAST; ++i) drawText(ITEMS[i], 5, ITEM_Y[i]);
  blitRect(F_SETTINGSBACKUP_SOUND, 0, 17, 3, 3, 0, ITEM_Y[tzSel] + 1);   // curseur « > »
}
void openTzPage() { clearAll(); mode = Mode::TZONE; drawTzPage(); }
void openTzMenu() { clearAll(); mode = Mode::TZONE_SET; tzSel = 0; drawTzMenu(); }
void tzAdjust(int dir) {
  const int v = D.tzOffset + dir;
  if (v < TZ_OFFSET_MIN_H || v > TZ_OFFSET_MAX_H) return;   // borne atteinte : inchangé
  D.tzOffset = (int8_t)v;
  storage::saveNow();
  wifi_config::timezoneChanged();
}

// ------------------------------------------------------------------ jeu (machine à sous)
// Portage de rouletteGame() / showResults() / enterButton() 'game' de script.js.
// Étapes : BET (texte BET clignotant, 500 ms) -> B : paie 5 W et lance les 3 rouleaux
// (ou NOT_ENOUGH 500 ms si < 5 W) -> SPIN : B arrête les rouleaux 1, 2 puis 3 ->
// résultat : WIN (gain crédité par tranches de 10) ou perte -> retour à BET.
// Tout est cadencé par millis() depuis gameLoop() (appelée par dynamicScreens()).
enum class GSt : uint8_t { BET, NOT_ENOUGH, SPIN, WIN };
enum : uint8_t { SYM_SEVEN, SYM_FLOWER, SYM_PIKA, SYM_FISH };   // ordre de A_GAME_ROULETTEn_*
// Bandes de l'original (roulete.slot1..3)
const uint8_t STRIP[3][8] = {
  {SYM_SEVEN, SYM_FLOWER, SYM_PIKA, SYM_SEVEN, SYM_FISH, SYM_FLOWER, SYM_SEVEN, SYM_FISH},
  {SYM_SEVEN, SYM_FISH, SYM_FLOWER, SYM_PIKA, SYM_SEVEN, SYM_FISH, SYM_FLOWER, SYM_PIKA},
  {SYM_SEVEN, SYM_FISH, SYM_FLOWER, SYM_PIKA, SYM_FISH, SYM_FLOWER, SYM_PIKA, SYM_FISH}};
const uint8_t RANDOM_WIN[5] = {SYM_FISH, SYM_FISH, SYM_FLOWER, SYM_PIKA, SYM_FLOWER};
const uint16_t REEL_MS[3] = {166, 170, 174};   // périodes décalées de l'original
constexpr int32_t BET_COST = 5;

struct Reel {
  uint8_t from = 0;        // symbole qui sort (image "Gone") quand split
  bool split = false;      // true : Gone(from) + Come(pos) ; false : pos centré
  uint8_t counter = 2;     // compteur de l'original : 2 = prochain tick "sort/arrive", 1 = centré
  bool run = false, stop = false;
  int8_t forced = -1;      // symbole imposé à l'arrêt (-1 = aucun)
  uint32_t next = 0;
} R[3];

GSt gst = GSt::BET;
bool gameStarted = false;      // partie payée en cours (bloque la sortie par A)
bool betBlink = true;
uint8_t stopPresses = 0;       // nombre d'appuis "stop" (étapes 1, 2, 3 de l'original)
uint8_t totalLosses = 0;       // défaites consécutives (non persisté, comme l'original)
uint8_t randomWinSel = SYM_FISH;
int32_t winLeft = 0;           // gain restant à créditer
uint16_t winFrame = F_GAME_WIN30, winPeriod = 200;
uint32_t gNextTick = 0;        // clignotement BET / crédit du gain / fin de NOT_ENOUGH

bool win777Active() { return cookie(D.win777Until); }
uint8_t reelSym(int r) { return STRIP[r][D.slot[r]]; }
uint16_t reelFrame(int r, uint8_t sym, uint8_t phase) {   // phase 0 Come, 1 centré, 2 Gone
  return animFrameIdOf(A_GAME_ROULETTE1_SEVEN + r * 4 + sym, phase);
}

// displayTotalWatts(screen,'game',...) + rouletteGame() : composition complète de l'écran
void gameDraw() {
  lcd::clear();
  displayWatts();
  lcd::orFrame(F_GAME_BASE);
  for (int r = 0; r < 3; ++r) {
    if (R[r].split) {
      lcd::orFrame(reelFrame(r, STRIP[r][R[r].from], 2));
      lcd::orFrame(reelFrame(r, reelSym(r), 0));
    } else {
      lcd::orFrame(reelFrame(r, reelSym(r), 1));
    }
  }
  switch (gst) {
    case GSt::BET:        if (betBlink) lcd::orFrame(F_GAME_BET); break;
    case GSt::NOT_ENOUGH: lcd::orFrame(F_GAME_NOTENOUFF); break;
    case GSt::SPIN:       lcd::orFrame(F_GAME_BET); break;
    case GSt::WIN:        lcd::orFrame(winFrame); break;
  }
}

// resetRoulette() + restartGame()
void gameToBet() {
  for (auto& r : R) { r.run = false; r.stop = false; r.forced = -1; r.split = false; }
  stopPresses = 0;
  gameStarted = false;
  gst = GSt::BET;
  betBlink = false;
  gNextTick = millis() + 500;
  gameDraw();
}

void openGame() {
  clearAll();
  mode = Mode::GAME;
  offAt = 0;   // l'original coupe la mise en veille pendant le jeu
  gameToBet();
  betBlink = true;   // displayTotalWatts(..., initialize=true) : BET affiché d'emblée
  gameDraw();
}

void gameExit() {
  if (gst == GSt::WIN && winLeft > 0) { D.watts += winLeft; winLeft = 0; }   // ne rien perdre en sortie forcée
  for (auto& r : R) r.run = false;
  gameStarted = false;
  storage::saveNow();
  goBackToPet();
}

// Étape 'try' de rouletteGame()
void gameTry() {
  if (D.watts < BET_COST) {
    gst = GSt::NOT_ENOUGH;
    gNextTick = millis() + 500;   // retour à BET après 500 ms
    gameDraw();
    return;
  }
  D.watts -= BET_COST;
  storage::saveNow();
  gameStarted = true;
  stopPlaying = true;   // comme l'original : Pikachu ne joue plus en revenant
  randomWinSel = RANDOM_WIN[rnd(0, 4)];
  stopPresses = 0;
  gst = GSt::SPIN;
  uint32_t now = millis();
  for (int r = 0; r < 3; ++r) {
    R[r].counter = 2; R[r].split = false; R[r].run = true; R[r].stop = false; R[r].forced = -1;
    R[r].next = now + REEL_MS[r];
  }
  gameDraw();
}

// enterButton() pendant la partie : arrêt des rouleaux 1, 2, 3 (avec gains forcés)
void gameStopNext() {
  if (stopPresses >= 3) return;
  int k = stopPresses++;
  R[k].stop = true;
  R[k].forced = -1;
  if (totalLosses == 5) R[k].forced = randomWinSel;              // victoire forcée après 5 défaites
  else if (hackSteps > 150 && !win777Active()) {                  // "hack" des 150 pas -> 777
    R[k].forced = SYM_SEVEN;
    if (k == 2) hackSteps++;                                      // reproduit tel quel l'original
  }
}

// showResults()
void gameResults() {
  uint8_t a = reelSym(0), b = reelSym(1), c = reelSym(2);
  storage::markDirty();
  if (a == b && b == c) {
    totalLosses = 0;
    winPeriod = 200;
    if (a == SYM_PIKA) { winLeft = 50; winFrame = F_GAME_WIN50; }
    else if (a == SYM_SEVEN) {
      winLeft = 500; winFrame = F_GAME_WIN500; winPeriod = 100;
      D.win777Until = nowS() + 6 * 3600;   // cookie has_win_777 : 6 h
    } else { winLeft = 30; winFrame = F_GAME_WIN30; }
    gst = GSt::WIN;
    gNextTick = millis() + winPeriod;
  } else {
    totalLosses++;
    gameToBet();
  }
}

// initSlot1/2/3 : un tick d'un rouleau
void reelTick(int r) {
  Reel& x = R[r];
  if (x.counter == 1) {           // symbole centré
    x.split = false;
    uint8_t s = reelSym(r);
    bool ok = x.stop && (x.forced < 0 || x.forced == s);
    if (ok && r == 2) {
      // Rouleau 3 : attend l'arrêt effectif des rouleaux 1 et 2 (voir rapport), et refuse un
      // second 777 tant que le cookie has_win_777 est actif.
      ok = !R[0].run && !R[1].run &&
           !(win777Active() && s == SYM_SEVEN && reelSym(0) == SYM_SEVEN && reelSym(1) == SYM_SEVEN);
    }
    if (ok) {
      x.run = false;
      if (r == 2) gameResults();
      return;
    }
    x.counter = 2;
  } else {                        // le symbole sort, le suivant arrive
    x.from = D.slot[r];
    x.split = true;
    D.slot[r] = (D.slot[r] + 1) % 8;
    x.counter = 1;
  }
}

void gameLoop() {
  uint32_t now = millis();
  switch (gst) {
    case GSt::BET:
      if ((int32_t)(now - gNextTick) >= 0) { gNextTick = now + 500; betBlink = !betBlink; gameDraw(); }
      break;
    case GSt::NOT_ENOUGH:
      if ((int32_t)(now - gNextTick) >= 0) gameToBet();
      break;
    case GSt::SPIN: {
      bool changed = false;
      for (int r = 0; r < 3 && gst == GSt::SPIN; ++r) {
        if (R[r].run && (int32_t)(now - R[r].next) >= 0) {
          R[r].next = now + REEL_MS[r];
          reelTick(r);
          changed = true;
        }
      }
      if (changed && gst == GSt::SPIN) gameDraw();
      break;
    }
    case GSt::WIN:
      if ((int32_t)(now - gNextTick) >= 0) {
        gNextTick = now + winPeriod;
        winLeft -= 10;
        D.watts += 10;
        gameDraw();
        if (winLeft <= 0) { winLeft = 0; storage::saveNow(); gameToBet(); }
      }
      break;
  }
}

// ------------------------------------------------------------------ démarrage / reset
void hatch() {
  vibrate(200);
  mode = Mode::RESTART;
  clearAll();
  play({{BLANK, 200}, {F_START_POP1, 800}, {F_START_POP2, 500}, {BLANK, 1500}}, false, [] {
    D.initDone = true;
    D.lastDay = rtc::day();
    storage::saveNow();
    showStepsCounter();
    menuSel = 0;
    armScreenOff();
    basicAnim(true, true, true, true, true);
  });
}

void pokeInit() {
  mode = Mode::POKEBALL;
  st = St::None;
  lcd::setMenu(-1);
  lcd::setSteps(-1);
  seqClear();
  for (int k = 0; k < 3; ++k) seqAdd(F_START_LEFTGIGGLE, 250);
  seqAdd(F_START_RIGHTGIGLE, 250); seqAdd(F_START_LEFTGIGGLE, 250);
  seqAdd(F_START_RIGHTGIGLE, 250); seqAdd(F_START_LEFTGIGGLE, 1000);
  seqStart(true);
}

void restartTamagotchi() {
  clearAll();
  lcd::setBacklight(true);   // RESET possible écran en veille : il faut le rallumer
  mode = Mode::RESTART;
  vibrate(1000);
  storage::resetAll();
  D.watts = 50;
  D.initEpoch = nowS();
  isLateAwake = true;
  storage::saveNow();
  lcd::fillAll();
  lcd::setMenu(0, true);
  lcd::setSteps(88888);
  setTimer(T_AUX1, 3000, [] { lcd::clear(); pokeInit(); });
}

// Baisse quotidienne de l'amitié (-100 / jour, plancher -1500)
void applyDailyDecay() {
  uint32_t today = rtc::day();
  if (D.lastDay && D.relOn && today > D.lastDay) {
    int32_t drop = (int32_t)(today - D.lastDay) * -100;
    if (D.friendship > -1500) D.friendship = max<int32_t>(-1500, D.friendship + drop);
  }
  D.lastDay = today;
  storage::markDirty();
}

// ------------------------------------------------------------------ extinction / réveil
void switchOff() {
  clearAll();
  resetGiven();
  mode = Mode::OFF;
  st = St::None;
  isLateAwake = false;
  justRestarted = false;   // web : remis à zéro au rechargement de la page
  offAt = 0;
  offStepsClear();         // nouvelle période écran éteint : tampon des pas vidé
  wakeWalkUntil = 0;
  isWalking = false;       // marche interrompue (son minuteur vient d'être effacé par clearAll())
  lcd::clear();
  lcd::setMenu(-1);
  lcd::setSteps(-1);
  lcd::setBacklight(false);
}

void wake() {
  // Pas des WAKE_WALK_WINDOW_MS précédant le rallumage, détectés écran éteint ; tampon vidé
  // ensuite (il ne sert qu'à ce rallumage).
  const uint8_t recentSteps = offStepsWithin(millis(), WAKE_WALK_WINDOW_MS);
  offStepsClear();
  wakeWalkUntil = 0;
  isWalking = false;   // aucune marche ne reprend d'avant l'extinction (le sommeil peut avoir commencé)
  wwsPending = vTestOn();   // VTest : AC_WalkWakeScreen à la première image (showF())
  WWS.on = false;
  lcd::setBacklight(true);
  applyDailyDecay();
  if (endReached()) { showEnd(); return; }
  mode = Mode::PET;
  st = St::None;
  showStepsCounter();
  menuSel = 0;
  lcd::setMenu(0);
  armScreenOff();
  // Pikachu dort (même condition que basicAnim() -> sleeping()) : pas de marche du
  // rallumage, réveil habituel (basicAnim() lance sleeping()).
  const bool asleep = !justRestarted && !isLateAwake && isSleepTime(rtc::hour());
  if (recentSteps > WAKE_WALK_MIN_STEPS && !asleep && D.vColorTheme && !vTestOn()) {
    // Thème Color (hors VTest) : au lieu de la marche, AC_WalkWakeScreen ou ComeHere tirée au
    // hasard (1 chance sur 2), jouée entièrement, puis comportement normal (wakeColorDone()).
    clearAll();
    stopPlaying = false;
    consecutiveSteps = 0;
    wwsStartColor(rnd(1, 2) == 1 ? vcolor::AC_WalkWakeScreen : (uint8_t)AC_COMEHERE);
    return;
  }
  if (recentSteps > WAKE_WALK_MIN_STEPS && !asleep) {
    // On marchait écran éteint : animation de marche directement (mêmes étapes que la
    // transition vers la marche de onStep()), au lieu de l'écran de réveil habituel.
    clearAll();
    stopPlaying = false;
    randomActivity = rnd(1, 20);
    consecutiveSteps = 0;
    isWalking = true;
    offAt = 0;
    walkingStart();
    // Au moins WAKE_WALK_MIN_LOOPS boucles complètes, même sans autre pas (4 images x 750 ms
    // = 3 s par boucle ; WAKE_WALK_MIN_LOOPS = 7 -> 21 s).
    wakeWalkUntil = millis() + WAKE_WALK_MIN_LOOPS * playerLoopMs();
    if (!wakeWalkUntil) wakeWalkUntil = 1;   // 0 réservé à « pas de minimum »
    setTimer(T_ACTION, walkStopDelay(), [] {   // relancé à chaque pas par onStep() tant qu'on marche
      clearAll();
      isWalking = false;
      wakeWalkUntil = 0;
      consecutiveSteps = 0;
      armScreenOff();
      walkingStop();
    });
    return;
  }
  setTimer(T_AUX1, 500, [] {
    stopPlaying = false;
    randomAnim = rnd(1, 10);
    randomActivity = rnd(1, 20);
    basicAnim();
  });
}

// Thème Color (hors VTest) : fin de l'animation du rallumage après des pas (wwsDone()) ->
// comportement normal, comme le rallumage sans pas.
void wakeColorDone() {
  clearAll();
  stopPlaying = false;
  randomAnim = rnd(1, 10);
  randomActivity = rnd(1, 20);
  armScreenOff();
  basicAnim();
}

// ------------------------------------------------------------------ gestion des évènements
void onB() {
  switch (mode) {
    case Mode::OFF: wake(); break;
    case Mode::POKEBALL: hatch(); break;
    case Mode::END: restartTamagotchi(); break;   // fin de partie : appui court = RESET
    case Mode::GIFT:
      armScreenOff();
      if (!giftInteractive()) break;
      if (gSel < 3) { gSel++; gNotEnoughAt = 0; }
      else if (givenAmount() <= D.watts) giftGive();
      break;
    case Mode::SETTINGS:
      if (setSel == SET_SOUND) {
        D.vol = (D.vol + 1) % 5;
        applyVolume();
        storage::saveNow();
        showSettings();
      }
      else if (setSel == SET_ALARM_VOL) {
        D.alarmVol = (D.alarmVol + 1) % 5;
        storage::saveNow();
        showSettings();
      }
      else if (setSel == SET_BRIGHT) {
        D.bright = (D.bright + 1) % 4;
        lcd::setBrightness(BRIGHT_LEVELS[D.bright]);
        storage::saveNow();
        showSettings();
      }
      else if (setSel == SET_LIMIT) {
        D.limitless = !D.limitless;
        // Activation : paliers acquis avec les seuils de la difficulté choisie remis à zéro s'ils
        // ne sont pas atteints avec ceux du mode difficile (unlockRow()), comme au changement de
        // difficulté (reach150 / reach300 seulement, reach450 n'y est pas remis à zéro).
        if (D.limitless) {
          if (D.totalSteps < UNLOCK[unlockRow(D.difficulty)][0]) { D.reach150 = false; D.today150Until = 0; }
          if (D.totalSteps < UNLOCK[unlockRow(D.difficulty)][1]) { D.reach300 = false; D.today300Until = 0; }
        }
        storage::saveNow();
        showSettings();
      }
      else if (setSel == SET_ECO) {
        D.eco = !D.eco;
        storage::saveNow();
        if (offAt) armScreenOff();   // extinction armée : délai du nouveau mode
        showSettings();
      }
      else if (setSel == SET_THEME) {
        if (D.ultimateTheme) { D.ultimateTheme = false; D.vColorTheme = true; D.vTestTheme = false; D.darkTheme = false; D.remasterTheme = false; } // Ultimate -> Color
        else if (vTestOn()) { D.vTestTheme = false; D.vColorTheme = false; D.darkTheme = false; D.remasterTheme = false; } // VTest -> Original
        else if (D.vColorTheme) { D.vColorTheme = false; D.vTestTheme = false; D.darkTheme = true; D.remasterTheme = false; } // Color -> Dark
        else if (D.darkTheme) { D.darkTheme = false; D.vColorTheme = true; D.vTestTheme = true; D.remasterTheme = false; }    // Dark -> VTest
        else if (D.remasterTheme) { D.ultimateTheme = true; storage::applyUltimate(); } // Remaster -> Ultimate (mode tiré au boot)
        else { D.remasterTheme = true; D.vColorTheme = false; D.vTestTheme = false; D.darkTheme = false; }                  // Original -> Remaster
        lcd::setDarkTheme(storage::darkPalette());   // redessin complet avec la nouvelle palette
        lcd::setRemaster(storage::remasterOn());     // Remaster : images colorisées (redessin complet)
        storage::saveNow();
        showSettings();
      }
      else if (setSel == SET_RESET) {
        if (resetSel == RESET_SEL_STEP) { D.steps = 0; storage::saveNow(); showStepsCounter(); beep(2000); }
        else if (RESET_ALL_CONFIRM && !resetAllPending) { resetAllPending = true; showResetSetting(); }
        else { resetAllPending = false; restartTamagotchi(); }   // comme l'écran de fin de partie
      }
      else if (setSel == SET_WIFI) {}   // lecture seule : B sans effet (pas la page DIFF LEVEL)
      else if (setSel == SET_WIFI_FORCE) {
        D.wifiMode = (D.wifiMode + 1) % WIFI_SET_COUNT;   // AUTO -> OFF -> ON -> AUTO
        storage::saveNow();
        showSettings();
      }
      else if (setSel == SET_REL) { mode = Mode::SETTINGS_REL; showRelToggle(); }
      else { mode = Mode::SETTINGS_DIFF; diffSel = D.difficulty; showDiff(true); }
      break;
    case Mode::SETTINGS_REL:
      D.relOn = !D.relOn;
      storage::saveNow();
      showRelToggle();
      break;
    case Mode::SETTINGS_DIFF:
      D.difficulty = diffSel;
      if (D.totalSteps < UNLOCK[unlockRow(diffSel)][0]) { D.reach150 = false; D.today150Until = 0; }
      if (D.totalSteps < UNLOCK[unlockRow(diffSel)][1]) { D.reach300 = false; D.today300Until = 0; }
      storage::saveNow();
      showDiff(true);
      break;
    case Mode::CLOCK_SET:
      if (++csField > CS_LAST) {
        rtc::setDateTime(2000 + csY, csMo, csD, csH, csM);   // date + heure en une écriture RTC
        applyDailyDecay();
        if (D.initDone) goBackToPet(); else restartTamagotchi();
      }
      break;
    case Mode::CLOCK: armScreenOff(); break;
    case Mode::ALARM:   // B : active / désactive l'alarme
      armScreenOff();
      D.alarmOn = !D.alarmOn;
      storage::saveNow();
      drawAlarmPage(D.alarmH, D.alarmM);
      break;
    case Mode::ALARM_SET:   // B : heures -> minutes -> validation (alarme activée)
      if (++asField > 1) {
        D.alarmH = asH;
        D.alarmM = asM;
        D.alarmOn = true;
        lastAlarmMinute = 0;   // nouvelle heure : peut sonner dès cette minute
        storage::saveNow();
        armScreenOff();
        openAlarmPage();
      }
      break;
    case Mode::TIMER:   // B : démarrer / pause / reprise (sans durée réglée : réglage)
      armScreenOff();
      if (tst == TSt::RUN) timerPause();
      else if (tst == TSt::PAUSE) timerResume();
      else if (D.timerMin == 0) { startTimerSetting(); break; }
      else timerStart();
      drawTimerPage();
      break;
    case Mode::TIMER_SET:   // B : heures -> minutes -> validation (durée >= 1 min)
      if (tsField == 0) { tsField = 1; break; }
      if (tsH == 0 && tsM == 0) break;   // durée nulle refusée : on reste sur les minutes
      D.timerMin = (uint16_t)(tsH * 60 + tsM);
      storage::saveNow();
      armScreenOff();
      openTimerPage();
      break;
    case Mode::TZONE: armScreenOff(); openTzMenu(); break;   // B : ouvre le sous-menu
    case Mode::TZONE_SET:   // B : exécute le choix sélectionné
      armScreenOff();
      if (tzSel == 0) tzAdjust(-1);
      else if (tzSel == 1) tzAdjust(+1);
      else { openTzPage(); break; }   // RETOUR
      drawTzMenu();
      break;
    case Mode::PET:
    case Mode::STATE:
      if (st == St::BackFromLeft || st == St::Busy) break;
      armScreenOff();
      if (menuSel == 0) openClock();
      else if (menuSel == 1) openGift();
      else if (menuSel == 2) { beep(3000); openGame(); }
      else if (menuSel == 3 && !endReached()) openSettings();
      break;
    case Mode::GAME:   // bouton Entrée de l'original
      if (gst == GSt::BET) gameTry();
      else if (gst == GSt::SPIN) gameStopNext();
      break;
    default: break;
  }
}

void onA() {   // précédent / retour
  switch (mode) {
    case Mode::OFF: wake(); break;
    case Mode::END: restartTamagotchi(); break;   // fin de partie : appui court = RESET
    case Mode::PET:
      if (menuSel > 0) menuSel--;
      break;
    case Mode::CLOCK: case Mode::STATE: goBackToPet(); break;
    case Mode::ALARM: armScreenOff(); openClock(); break;   // page précédente : l'heure
    case Mode::ALARM_SET:
      if (asField == 0) asH = (asH + 23) % 24; else asM = (asM + 59) % 60;
      break;
    case Mode::TIMER: armScreenOff(); openAlarmPage(); break;   // page précédente : ALARM
    case Mode::TZONE: armScreenOff(); openTimerPage(); break;   // page précédente : TIMER
    case Mode::TZONE_SET:   // choix précédent
      armScreenOff();
      if (tzSel > 0) { tzSel--; drawTzMenu(); }
      break;
    case Mode::TIMER_SET:
      if (tsField == 0) tsH = (tsH + 99) % 100; else tsM = (tsM + 59) % 60;
      break;
    case Mode::GAME:
      if (!gameStarted) gameExit();
      break;
    case Mode::GIFT:
      if (gSel == 0 || !giftInteractive()) goBackToPet();
      else { gSel = gSel == 3 ? 0 : gSel - 1; gNotEnoughAt = 0; }
      break;
    case Mode::SETTINGS:
      // Page RESET, curseur sur ALL : A remonte sur STEP (et annule « SURE? ») ; sinon page précédente.
      if (setSel == SET_RESET && resetSel == RESET_SEL_ALL) {
        resetSel = RESET_SEL_STEP; resetAllPending = false; showResetSetting();
      }
      else if (setSel > SET_DIFF) { setSel--; showSettings(); }
      break;
    case Mode::SETTINGS_DIFF:
      if (diffSel > 0) { diffSel--; showDiff(diffSel == D.difficulty); }
      break;
    case Mode::SETTINGS_REL: mode = Mode::SETTINGS; setSel = SET_REL; showSettings(); break;
    case Mode::CLOCK_SET: csAdjust(-1); break;
    default: break;
  }
}

void onC() {   // suivant / menu
  switch (mode) {
    case Mode::OFF: wake(); break;
    case Mode::END: restartTamagotchi(); break;   // fin de partie : appui court = RESET
    case Mode::PET:
      if (menuSel < MENU_LAST) menuSel++;
      break;
    case Mode::GIFT:
      if (!giftInteractive()) break;
      if (gSel == 0) gCent = (gCent + 1) % 10;
      else if (gSel == 1) gDec = (gDec + 1) % 10;
      else if (gSel == 2) gUnit = (gUnit + 1) % 10;
      break;
    case Mode::SETTINGS:
      // Page RESET (dernière) : C descend de STEP sur ALL ; sur ALL, C annule « SURE? ».
      if (setSel == SET_RESET) {
        resetSel = RESET_SEL_ALL; resetAllPending = false; showResetSetting();
      }
      else if (setSel < SET_LAST) { setSel++; showSettings(); }
      break;
    case Mode::SETTINGS_DIFF:
      if (diffSel < 2) { diffSel++; showDiff(diffSel == D.difficulty); }
      break;
    case Mode::CLOCK_SET: csAdjust(+1); break;
    case Mode::CLOCK: armScreenOff(); openAlarmPage(); break;   // page suivante : ALARM
    case Mode::ALARM_SET:
      if (asField == 0) asH = (asH + 1) % 24; else asM = (asM + 1) % 60;
      break;
    case Mode::ALARM: armScreenOff(); openTimerPage(); break;   // page suivante : TIMER
    case Mode::TIMER: armScreenOff(); openTzPage(); break;      // page suivante : TIMEZONE
    case Mode::TZONE_SET:   // choix suivant
      armScreenOff();
      if (tzSel < TZ_SEL_LAST) { tzSel++; drawTzMenu(); }
      break;
    case Mode::TIMER_SET:
      if (tsField == 0) tsH = (tsH + 1) % 100; else tsM = (tsM + 1) % 60;
      break;
    default: break;
  }
}

void onALong() {   // retour (depuis n'importe quel sous-menu)
  switch (mode) {
    case Mode::GIFT: case Mode::SETTINGS: case Mode::CLOCK: case Mode::STATE: case Mode::ALARM:
    case Mode::TIMER:   // le minuteur continue en arrière-plan
    case Mode::TZONE:
      goBackToPet();
      break;
    case Mode::TZONE_SET: armScreenOff(); openTzPage(); break;   // retour à la page TIMEZONE
    case Mode::TIMER_SET: armScreenOff(); openTimerPage(); break;   // annule le réglage
    case Mode::ALARM_SET: armScreenOff(); openAlarmPage(); break;   // annule le réglage
    case Mode::GAME: gameExit(); break;   // sortie forcée, même pendant une partie
    case Mode::SETTINGS_REL: case Mode::SETTINGS_DIFF:
      setSel = (mode == Mode::SETTINGS_REL) ? SET_REL : SET_DIFF;
      mode = Mode::SETTINGS;
      showSettings();
      break;
    case Mode::CLOCK_SET:
      if (D.initDone) goBackToPet();
      break;
    default: break;
  }
}

void onBLong() {   // bouton STATE de l'original (amitié + total des pas)
  if (mode == Mode::PET && st != St::BackFromLeft && st != St::Busy) {
    clearAll();
    mode = Mode::STATE;
    displayState();
  } else if (mode == Mode::CLOCK) {
    startClockSetting();
  } else if (mode == Mode::ALARM) {
    startAlarmSetting();
  } else if (mode == Mode::TIMER) {   // arrêté : réglage ; en cours / en pause : annulation
    if (tst == TSt::IDLE) startTimerSetting();
    else { timerCancel(); armScreenOff(); drawTimerPage(); }
  } else if (mode == Mode::END) {
    restartTamagotchi();   // fin de partie : appui long sur B = nouvelle partie (avant : écran bloqué)
  }
}

void onCLong() {   // bouton MENU de l'original (réglages)
  if (mode == Mode::PET && st != St::BackFromLeft && st != St::Busy && !endReached()) {
    openSettings();
  } else if (mode == Mode::GIFT && giftInteractive()) {   // décrémenter le chiffre
    if (gSel == 0) gCent = (gCent + 9) % 10;
    else if (gSel == 1) gDec = (gDec + 9) % 10;
    else if (gSel == 2) gUnit = (gUnit + 9) % 10;
  }
}

// ------------------------------------------------------------------ rendu des écrans dynamiques
uint32_t lastDyn = 0;
void dynamicScreens() {
  uint32_t now = millis();
  if (mode == Mode::CLOCK) {
    if (now - lastDyn >= 250) {
      lastDyn = now;
      drawClock(rtc::hour(), rtc::minute(), (now % 1000) < 500, -1, CLOCK_TIME_DY);
    }
  } else if (mode == Mode::CLOCK_SET) {
    if (now - lastDyn >= 250) {
      lastDyn = now;
      bool blinkOff = (now % 600) < 200;
      // Champs heure (0, 1) : clignotement de l'heure ; champs date (2..4) : voir pet::loop()
      drawClock(csH, csM, true, (blinkOff && csField <= 1) ? csField : -1, CLOCK_TIME_DY);
    }
  } else if (mode == Mode::ALARM) {
    if (now - lastDyn >= 250) { lastDyn = now; drawAlarmPage(D.alarmH, D.alarmM); }
  } else if (mode == Mode::ALARM_SET) {
    if (now - lastDyn >= 250) {
      lastDyn = now;
      bool blinkOff = (now % 600) < 200;
      drawAlarmPage(asH, asM, blinkOff ? asField : -1);
    }
  } else if (mode == Mode::TIMER || mode == Mode::TIMER_SET) {
    if (now - lastDyn >= 250) { lastDyn = now; drawTimerPage(); }
  } else if (mode == Mode::GIFT && giftInteractive()) {
    if (gNotEnoughAt && (int32_t)(now - gNotEnoughAt) >= 0) { gNotEnoughAt = 0; gSel = 0; }
    if (now - lastDyn >= 500) {   // SelectWatts : intervalle 500 ms, clignotement
      lastDyn = now;
      gBlink = !gBlink;
      drawGift();
    }
  } else if (mode == Mode::SETTINGS && setSel == SET_WIFI) {
    if (now - lastDyn >= 250) {   // redessin seulement si le mode Wi-Fi ou l'adresse IP change
      lastDyn = now;
      if (wifiInfoSig() != wifiShownSig) showWifiSetting();
    }
    if (wifiScrollOn) wifiMarqueeTick(now);   // défilement SSID / IP (station connectée)
  } else if (mode == Mode::STATE) {
    if (now - lastDyn >= 500) { lastDyn = now; displayState(); }
  } else if (mode == Mode::GAME) {
    gameLoop();
  }
}
}  // namespace

// ================================================================== API publique
void begin(bool askClockSetting) {
  randomAnimEat = rnd(1, 15);
  if (D.reach450) isStudySleeping = rnd(1, 10) <= 3;
  // Luminosité enregistrée (D.bright déjà validé 0..3 par storage::begin)
  lcd::setBrightness(BRIGHT_LEVELS[D.bright]);
  applyVolume();   // volume enregistré (D.vol déjà validé 0..4 par storage::begin)
  lcd::setBacklight(true);
  if (askClockSetting) { startClockSetting(); return; }
  if (!D.initDone) { restartTamagotchi(); return; }
  if (D.ultimateTheme) {
    // Thème Ultimate : mode tiré affiché brièvement (une seule fois, au démarrage).
    still(BLANK);
    drawTextCentered("Ultimate", 8);
    drawTextCentered(D.vColorTheme ? "Color" : "Remaster", 17);
    lcd::present();
    delay(1500);
  }
  switchOff();
  wake();
}

void startClockSetting() {
  clearAll();
  mode = Mode::CLOCK_SET;
  csField = 0;
  csH = rtc::hour();
  csM = rtc::minute();
  time_t e = rtc::epoch();
  struct tm t;
  gmtime_r(&e, &t);
  csD = t.tm_mday;
  csMo = t.tm_mon + 1;
  const int y = t.tm_year + 1900 - 2000;
  csY = (y < CS_YEAR_MIN || y > CS_YEAR_MAX) ? CS_YEAR_MIN : y;
  csClampDay();
  offAt = 0;
  lcd::setBacklight(true);
}

bool isRinging() { return ringing || timerRinging; }   // alarme ou minuteur

void onEvent(Ev e) {
  if (e == Ev::NONE) return;
  if (e == Ev::STEP_SIM) { onStep(); return; }
  if (e == Ev::RESET) {
    if (ringing) stopRinging();
    if (timerRinging) stopTimerRinging();
    if (mode != Mode::RESTART && mode != Mode::POKEBALL) restartTamagotchi();
    return;
  }
  // Sonnerie en cours : n'importe quel bouton / appui tactile l'arrête, sans autre action.
  // Idem pour la sonnerie du minuteur (un seul appui arrête les deux).
  if (ringing || timerRinging) {
    if (ringing) stopRinging();
    if (timerRinging) stopTimerRinging();
    if (offAt) armScreenOff();
    return;
  }
  beep();   // bip à chaque appui de bouton (STEP_SIM / RESET exclus ci-dessus)
  // Mode ÉCO : chaque appui repousse l'extinction déjà
  // armée, pour que l'écran ne s'éteigne pas pendant qu'on s'en sert. Les modes qui désarment
  // l'extinction (jeu, cadeau, réglages d'heure...) le font ensuite dans leur gestionnaire.
  if (D.eco && offAt) armScreenOff();
  switch (e) {
    case Ev::A: onA(); break;
    case Ev::B: onB(); break;
    case Ev::C: onC(); break;
    case Ev::A_LONG: onALong(); break;
    case Ev::B_LONG: onBLong(); break;
    case Ev::C_LONG: onCLong(); break;
    default: break;
  }
  if (mode == Mode::GIFT && giftInteractive()) { gBlink = true; drawGift(); lastDyn = millis(); }
  if (mode == Mode::GAME) gameDraw();
}

// ShakingSteps() de l'original
void onStep() {
  if (mode == Mode::RESTART || mode == Mode::POKEBALL || mode == Mode::CLOCK_SET) return;
  if (mode == Mode::OFF) offStepRecord(millis());   // horodatage, écran éteint seulement
  countStep();
  if (endReached()) {
    if (mode != Mode::OFF && mode != Mode::END) showEnd();
    return;
  }
  if (mode != Mode::OFF) showStepsCounter();
  consecutiveSteps++;
  lastStepMs = millis();
  clearTimer(T_ACTION);

  if (mode != Mode::PET) { consecutiveSteps = 0; return; }   // pas d'action en menu / écran éteint

  // Pikachu dort : jamais de marche (ni démarrage, ni reprise). Un isWalking resté vrai est
  // abandonné sans walkingStop() (qui afficherait l'image de marche) ; les pas suivent la
  // réaction habituelle du sommeil (stepReaction(), St::Sleeping).
  if (st == St::Sleeping && isWalking) { isWalking = false; wakeWalkUntil = 0; }

  // Thème Color (hors VTest), sommeil : SLEEP_HOLD_STEPS pas pendant la boucle 1 à 3 de
  // PikachuSleeps -> image 4 à la fin de la boucle en cours (SLP_PENDING, colorLoop()), tenue
  // SLEEP_HOLD_MS ; les pas comptés pendant l'image 4
  // décident ensuite de WakingPikachu (colorLoop(), voir slpPhase). La réaction habituelle
  // (stepReaction(), minuteur T_ACTION ci-dessous) reste armée.
  if (st == St::Sleeping && D.vColorTheme && !vTestOn()) {
    if (slpSteps < 255) ++slpSteps;
    if (slpPhase == SLP_NONE && slpSteps >= SLEEP_HOLD_STEPS && CP.anim == AC_PIKACHUSLEEPS &&
        lcd::colorActive() && SLEEP_HOLD_IDX < ANIMS_COLOR[AC_PIKACHUSLEEPS].count) {
      slpPhase = SLP_PENDING;   // l'image 4 attend la fin de la boucle 1 à 3 en cours
    }
  }

  // Thème Color (hors VTest), A_HAPPY1 (St::YawnHappy) : ROLL_STEPS pas pendant la boucle 2 à 4
  // -> image 1 de Rolling à la fin de la boucle en cours (rollPending, colorLoop()) ; pas
  // pendant l'attente ignorés ; un pas pendant l'image 1 -> sortie vers le comportement normal
  // (rollHoldStep, colorLoop()).
  if (st == St::YawnHappy && D.vColorTheme && !vTestOn() && CP.anim == AC_ROLLING &&
      lcd::colorActive()) {
    if (rollAfterSteps()) rollHoldStep = true;
    else if (!rollPending) {
      if (rollSteps < 255) ++rollSteps;
      if (rollSteps >= ROLL_STEPS) rollPending = true;
    }
  }

  // Thème Color (hors VTest), cerf-volant (normal ou rapide) : un pas -> tirage d'une animation
  // de pêche à la fin de la boucle FishingPoke 1 à 2 en cours (kitePending, colorLoop()) ;
  // ignoré pendant la lecture de l'animation tirée.
  if (kiteColorOn() && kiteAc == vcolor::NONE) kitePending = true;

  // Thème Color (hors VTest), A_HAPPY2 : un pas -> l'autre danse à la fin du cycle en cours
  // (dancePending, colorLoop()) ; ignoré une fois la séquence terminée (danceEndWait).
  // A_READING : pas de changement d'animation (accélération dans stepReaction()).
  if (danceColorOn() && !danceEndWait && st != St::Reading)
    dancePending = true;

  if (isWalking) {
    setTimer(T_ACTION, walkStopDelay(), [] {
      clearAll();
      isWalking = false;
      wakeWalkUntil = 0;
      consecutiveSteps = 0;
      armScreenOff();
      walkingStop();
    });
    return;
  }

  static const St walkOk[] = {St::Stand, St::StandMad, St::Sandcastle, St::StandLove, St::StandLike,
                              St::Eating, St::BathTime, St::PlayingRC, St::WatchTV, St::Reading,
                              St::BuildingBlocks};
  bool allowed = false;
  for (St s : walkOk) if (s == st) allowed = true;
  if (consecutiveSteps >= 20 && allowed && st != St::Sleeping) {
    clearAll();
    isWalking = true;
    offAt = 0;
    if (st == St::Eating) avoidEatAfterWalk = true;
    if (st == St::BathTime) { setCookie(D.bathUntil, COOKIE_1H); setCookie(D.brushUntil, COOKIE_1H); }
    walkingStart();
    setTimer(T_ACTION, 1000, [] {
      clearAll();
      isWalking = false;
      consecutiveSteps = 0;
      armScreenOff();
      walkingStop();
    });
    return;
  }
  setTimer(T_ACTION, actionDelayFor(st), stepReaction);
}

void loop() {
  uint32_t now = millis();
  vibLoop();
  alarmLoop();
  timerLoop();        // minuteur : décompte et sonnerie, écran allumé ou non
  timersLoop();
  playerLoop();
  colorLoop();        // thème VColor : images des animations couleur
  dynamicScreens();
  if (offAt && (int32_t)(now - offAt) >= 0 && mode != Mode::OFF) { switchOff(); }
  if (mode == Mode::PET || mode == Mode::STATE) lcd::setMenu(menuSel);
  else if (mode == Mode::CLOCK || mode == Mode::ALARM || mode == Mode::TIMER ||
           mode == Mode::TIMER_SET || mode == Mode::TZONE || mode == Mode::TZONE_SET) lcd::setMenu(0);
  else if (mode == Mode::GIFT) lcd::setMenu(1);
  else if (mode == Mode::GAME) lcd::setMenu(2);
  else if (mode == Mode::SETTINGS || mode == Mode::SETTINGS_REL || mode == Mode::SETTINGS_DIFF) lcd::setMenu(3);
  else if (mode != Mode::RESTART) lcd::setMenu(-1);
  // Date jj/mm/aa au-dessus de l'heure (écran horloge seulement), lue sur la même source
  // que l'heure (rtc::epoch(), cache du RTC PCF85063). Texte recalculé quand le jour change
  // (minuit, ou heure réglée) ; lcd::setDate() ne redessine que si le texte a changé.
  if (mode == Mode::CLOCK) {
    static uint32_t dateDay = UINT32_MAX;
    static char dateBuf[16];
    const uint32_t today = rtc::day();
    if (today != dateDay) {
      dateDay = today;
      time_t e = rtc::epoch();
      struct tm t;
      gmtime_r(&e, &t);   // l'epoch du RTC est déjà en heure locale (pas de fuseau)
      snprintf(dateBuf, sizeof(dateBuf), "%02u/%02u/%02u", (unsigned)t.tm_mday % 100u,
               (unsigned)(t.tm_mon + 1) % 100u, (unsigned)(t.tm_year + 1900) % 100u);   // jj/mm/aa
    }
    lcd::setDate(dateBuf);
  } else if (mode == Mode::CLOCK_SET) {
    // Réglage : date en cours de réglage au même endroit ; le champ sélectionné (jour, mois,
    // année) clignote comme les champs de l'heure (éteint 200 ms toutes les 600 ms).
    char buf[16];
    snprintf(buf, sizeof(buf), "%02u/%02u/%02u", (unsigned)csD % 100u, (unsigned)csMo % 100u,
             (unsigned)csY % 100u);
    if (csField >= 2 && (now % 600) < 200) { buf[(csField - 2) * 3] = ' '; buf[(csField - 2) * 3 + 1] = ' '; }
    lcd::setDate(buf);
  } else {
    lcd::setDate(nullptr);
  }
  lcd::present();
}
}  // namespace pet
