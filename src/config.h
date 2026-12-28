#pragma once
#include <stdint.h>

// ---- Affichage ----
// Rotation (0..3, sens horaire). 0 = portrait 368x448 (AMOLED Waveshare 1,8").
// Échelle et décalages de la grille 36x30 sont calculés à l'exécution (voir display.cpp) :
// en portrait, pixels de 10 px, grille 360x300, bandes de 74 px en haut (menu) et en bas
// (pas + batterie). En paysage (1 ou 3) les marges ne font que 8 px : déconseillé.
static constexpr uint8_t LCD_ROTATION = 0;
static constexpr int      STRIP_TEXT_SIZE = 3;  // taille du texte pas / batterie (police 6x8 x3)
static constexpr int      ICON_SCALE      = 2;  // agrandissement des pictogrammes du menu
static constexpr uint16_t COL_BG     = 0x9DEE;  // vert LCD
static constexpr uint16_t COL_PIX_ON = 0x18C3;  // pixel allumé
static constexpr uint16_t COL_PIX_OFF= 0x94AC;  // pixel éteint (léger fantôme)
// Thème VColor (animations couleur 40 x 32 de anims_color.*) : les pixels blancs (fond des
// images, ANIMC_COL_WHITE) sont dessinés comme les pixels éteints de la grille Color
// (COL_PIX_OFF, fantôme sur fond COL_BG). false : blanc de ANIMC_PALETTE.
static constexpr bool     VCOLOR_WHITE_AS_OFF = true;
static constexpr uint8_t  BRIGHT_ON  = 110;     // luminosité au démarrage (la veille coupe
                                                // l'écran puis restaure la luminosité d'avant)

// ---- Temps ----
static constexpr uint32_t SCREEN_OFF_MS   = 30000;  // extinction après 30 s (original : 60 s)
static constexpr uint32_t NVS_COMMIT_MS   = 30000;  // écriture NVS max toutes les 30 s
static constexpr uint32_t COOKIE_1H       = 3600;   // "cookies" d'une heure (s)
static constexpr uint32_t COOKIE_1D       = 86400;

// ---- Son ----
// Codec ES8311 + ampli de la carte Waveshare (voir board_waveshare.*). Volume 0..255.
static constexpr uint8_t  SPEAKER_VOLUME = 128;
static constexpr uint16_t BEEP_FREQ_HZ   = 4000;  // bip d'appui
static constexpr uint32_t BEEP_MS        = 30;    // durée d'un bip (non bloquant)
static constexpr uint16_t WALK_BEEP_HZ   = 1500;  // petit "tap" à chaque pas visible de la marche

// ---- Alarme ----
// Signal non bloquant : à chaque période, ALARM_BEEPS bips (+ vibration : pas de moteur
// sur la carte Waveshare, sans effet), pendant
// ALARM_RING_MS au plus (n'importe quel bouton / appui tactile l'arrête avant).
static constexpr uint32_t ALARM_RING_MS     = 30000; // durée maximale de la sonnerie
static constexpr uint32_t ALARM_PERIOD_MS   = 1000;  // un motif par seconde
static constexpr uint8_t  ALARM_BEEPS       = 3;     // bips par motif
static constexpr uint32_t ALARM_BEEP_GAP_MS = 200;   // écart entre deux bips du motif
static constexpr uint32_t ALARM_BEEP_MS     = 120;   // durée d'un bip d'alarme
static constexpr uint16_t ALARM_BEEP_HZ     = 2700;
// Sonnerie = extrait PCM de src/alarm_sound.h (tools/gen_alarm_sound.py), répété tant que
// l'alarme sonne ; ALARM_BEEP_* ne servent plus. Crête des échantillons à 100 % du volume
// alarme (échelle 16 bits ; le bip carré monte à 12000).
static constexpr int32_t  ALARM_PCM_PEAK    = 24000;
static constexpr uint32_t ALARM_VIB_MS      = 400;   // vibration au début de chaque motif

// ---- Podomètre ----
// L'original compare |‖a‖ - 9.81| à 3.0 en m/s² (le commentaire du JS dit "G" mais
// l'unité est bien m/s²). 3.0 m/s² = 0.306 g. Mettre 3.0f ici pour un vrai seuil de 3 G
// (il faudrait alors secouer violemment la carte).
static constexpr float    STEP_THRESHOLD_G = 3.0f / 9.81f;
static constexpr uint32_t STEP_DELAY_MS    = 250;
static constexpr uint32_t IMU_PERIOD_MS    = 10;    // 100 Hz
// Réveil en marchant : pas horodatés (millis) pendant l'écran éteint, dans un tampon
// circulaire de OFF_STEP_BUF entrées (RAM seulement). Au rallumage, plus de
// WAKE_WALK_MIN_STEPS pas (strictement) dans les WAKE_WALK_WINDOW_MS précédentes ->
// animation de marche directement.
static constexpr uint8_t  OFF_STEP_BUF        = 32;
static constexpr uint32_t WAKE_WALK_WINDOW_MS = 10000;
static constexpr uint8_t  WAKE_WALK_MIN_STEPS = 5;
// Marche lancée au rallumage : au moins ce nombre de boucles complètes de l'animation
// (2 boucles de 3 s -> au moins 6 s).
static constexpr uint8_t  WAKE_WALK_MIN_LOOPS = 2;


// ---- Entrées (tactile + bouton BOOT) ----
static constexpr uint32_t HOLD_MS        = 800;   // appui long
static constexpr int      FLICK_PX       = 40;    // glissé (pas simulé) au-delà de ce déplacement
static constexpr uint32_t RESET_COMBO_MS = 3000;  // BOOT + doigt sur l'écran maintenus = RESET

// ---- Économie de batterie ----
// Écran en veille : processeur ralenti et entrées lues moins souvent ; tout revient à la
// normale au réveil. Pas de light sleep / deep sleep (podomètre et alarme continus).
// Optimisation batterie : 160 MHz au lieu de 240 MHz écran allumé. Le bus APB reste à
// 80 MHz (I2C, QSPI, I2S inchangés) ; le jeu (grille 36x30, envoi des lignes modifiées) ne
// sature pas le CPU à 160 MHz. Gain attendu : ~3 à 8 mA tant que l'écran est allumé et pas
// encore assombri. Remettre 240 si une animation ou le réveil semblent ralentis.
static constexpr uint32_t CPU_MHZ_ACTIVE      = 160;   // écran allumé (avant : 240)
static constexpr uint32_t CPU_MHZ_SLEEP       = 80;    // écran en veille (APB inchangé à 80 MHz)
static constexpr uint32_t INPUT_SLEEP_POLL_MS = 50;    // lecture bouton BOOT / tactile en veille
                                                       // (immédiate dès qu'un doigt est posé)
static constexpr uint32_t SPK_IDLE_OFF_MS     = 2000;  // ampli coupé après 2 s sans bip
// Optimisation batterie : le codec ES8311 (DAC + références analogiques) restait alimenté en
// permanence, même ampli coupé. true : il est mis en veille en même temps que l'ampli
// (après SPK_IDLE_OFF_MS de silence) et réveillé juste avant le bip suivant (8 écritures I2C,
// < 1 ms). Séquences suspend/resume du pilote es8311 d'ESP-ADF. Gain attendu : ~2 à 5 mA en
// continu (écran éteint compris), soit le gain le plus important en veille.
// false : comportement d'avant (codec toujours actif).
static constexpr bool     AUDIO_CODEC_SUSPEND = true;

// ---- Mode ÉCO (page ECO des réglages, activé par défaut) ----
// ECO OFF = exactement le comportement décrit ci-dessus. ECO ON ajoute :
//  - luminosité réduite après ECO_DIM_AFTER_MS sans toucher l'écran ni BOOT (rétablie au
//    premier contact, l'appui est traité normalement) + CPU à CPU_MHZ_SLEEP pendant ce temps ;
//  - extinction de l'écran après ECO_SCREEN_OFF_MS au lieu de SCREEN_OFF_MS ;
//  - boucle cadencée à ECO_LOOP_MS et tactile lu toutes les ECO_INPUT_POLL_MS écran allumé
//    (lecture immédiate dès qu'un doigt est posé ou BOOT appuyé) ;
//  - écran éteint ET sur batterie (ni VBUS ni hôte USB) : light sleep entre deux échantillons
//    du podomètre (réveil par minuterie, doigt posé ou BOOT). Podomètre et alarme inchangés.
static constexpr uint32_t ECO_DIM_AFTER_MS   = 20000; // assombrissement après 20 s sans contact
static constexpr uint8_t  ECO_DIM_BRIGHT     = 20;    // luminosité assombrie (0..255, ~8 %)
static constexpr uint32_t ECO_SCREEN_OFF_MS  = 30000; // extinction après 30 s en mode ÉCO (normal : SCREEN_OFF_MS)
static constexpr uint32_t ECO_LOOP_MS        = 5;     // pause de fin de boucle écran allumé
static constexpr uint32_t ECO_INPUT_POLL_MS  = 10;    // lecture du tactile écran allumé
static constexpr bool     ECO_LIGHT_SLEEP    = true;  // false : jamais de light sleep (delay seul)
static constexpr uint32_t ECO_SLEEP_MAX_MS   = 50;    // durée maximale d'un light sleep
static constexpr uint32_t ECO_VBUS_CHECK_MS  = 2000;  // relecture de la présence USB (AXP2101)

// ---- Optimisation batterie (toutes actives seulement en mode ÉCO) ----
// 1) Thème sombre AMOLED. Sur un AMOLED, un pixel noir est éteint et ne consomme rien ; le fond
//    vert clair (COL_BG) allumait les 368 x 448 pixels en permanence. En ÉCO : fond noir, pixels
//    « allumés » en vert LCD, pixels éteints en fantôme presque noir. Gain attendu : de l'ordre
//    de 50 à 80 % du courant de la dalle écran allumé (le poste le plus gros).
//    Le thème est désormais choisi dans la page THEME des réglages (« Color » = COL_*,
//    « Dark » = DARK_*, par défaut Dark), indépendamment du mode ÉCO. ECO_DARK_THEME n'est
//    plus utilisé (conservé pour mémoire) ; la valeur par défaut est dans PetData::darkTheme.
static constexpr bool     ECO_DARK_THEME     = true;
static constexpr uint16_t DARK_BG            = 0x0000;  // fond : noir (pixels éteints)
static constexpr uint16_t DARK_PIX_ON        = 0x9DEE;  // pixel allumé : le vert LCD d'origine
static constexpr uint16_t DARK_PIX_OFF       = 0x0841;  // fantôme très sombre (presque gratuit)
// 2) Light sleep aussi écran ALLUMÉ (sur batterie). L'AMOLED garde son image dans sa propre
//    mémoire (GRAM) et le transfert QSPI est synchrone : le processeur peut dormir entre deux
//    échantillons du podomètre au lieu de tourner dans delay(). Mêmes garde-fous qu'écran éteint (USB,
//    son, doigt posé, BOOT, alarme). Gain attendu : ~10 à 20 mA écran allumé.
//    false : delay(ECO_LOOP_MS) écran allumé.
static constexpr bool     ECO_LIGHT_SLEEP_SCREEN_ON = true;
// 3) Podomètre échantillonné à 50 Hz au lieu de 100 Hz écran éteint : deux fois moins de
//    réveils du light sleep. Un pas produit un pic d'accélération de ~100 ms et l'anti-rebond
//    est de 250 ms : 20 ms d'écart suffisent. Mettre IMU_PERIOD_MS pour revenir à 100 Hz.
static constexpr uint32_t ECO_IMU_SLEEP_PERIOD_MS = 20;
// 4) Tactile FT3168 : passage automatique en mode « monitor » (balayage lent) quand aucun
//    doigt n'est posé (registre 0x86 = 1, registres FocalTech [H]). Le premier contact le
//    remet en mode actif (INT toujours signalée). Gain attendu : ~1 à 3 mA en continu.
static constexpr bool     TOUCH_AUTO_MONITOR = true;

// ---- Wi-Fi de configuration (src/wifi_config.*) ----
// Le Wi-Fi suit la présence de l'USB (AXP2101, power::isUsbPresent()) :
//  - USB branché : recherche des réseaux visibles (scan asynchrone, au plus
//    WIFI_SCAN_TIMEOUT_MS), puis connexion au réseau enregistré dont le signal (RSSI) est le
//    meilleur, au plus WIFI_CONNECT_TIMEOUT_MS ; en cas d'échec, réseau enregistré suivant par
//    signal décroissant. Liste d'au plus WIFI_MAX_NETWORKS réseaux en NVS (espace "wifi", clés
//    "n" = nombre, "s0".."s4" = SSID, "p0".."p4" = mot de passe ; l'ancien réseau unique,
//    clés "ssid"/"pass", devient le premier élément de la liste). Aucun réseau enregistré
//    visible ou aucune connexion réussie : point d'accès WIFI_AP_SSID / WIFI_AP_PASS (WPA2,
//    adresse 192.168.4.1). Dans les deux cas, une page web (http://<adresse IP>/) permet
//    d'ajouter, de lister et de supprimer des réseaux (nouvelle recherche après un ajout).
//  - USB débranché : serveur web arrêté, Wi-Fi déconnecté, radio et pilote arrêtés.
//  - AXP2101 illisible : Wi-Fi jamais démarré.
// Un changement d'état USB n'est pris en compte qu'après WIFI_USB_STABLE_READS lectures
// identiques de suite, espacées de WIFI_USB_POLL_MS (contact instable filtré).
// Page WIFI MODE des réglages (storage::d.wifiMode, constantes WIFI_SET_* ci-dessous) :
// AUTO = comportement ci-dessus, OFF = Wi-Fi jamais démarré (même sur USB), ON = exception
// sur batterie (constantes WIFI_FORCE_* ci-dessous).
// BATTERIE : la radio n'est allumée que sur USB (ou Wi-Fi forcé) ; le light sleep du mode ÉCO (déjà interdit
// sur USB) est en plus refusé tant que la radio est active (voir main.cpp).
// WIFI_ENABLED = false : aucun Wi-Fi du tout.
static constexpr bool     WIFI_ENABLED            = true;
static constexpr char     WIFI_AP_SSID[]          = "Pikachu";       // nom du point d'accès
static constexpr char     WIFI_AP_PASS[]          = "pikapika";   // WPA2 : 8 caractères minimum
static constexpr char     WIFI_HOSTNAME[]         = "pikachu";    // nom d'hôte DHCP
static constexpr uint32_t WIFI_CONNECT_TIMEOUT_MS = 15000;        // attente de la connexion (par réseau)
static constexpr uint32_t WIFI_SCAN_TIMEOUT_MS    = 10000;        // attente maximale du scan
static constexpr uint8_t  WIFI_MAX_NETWORKS       = 5;            // réseaux enregistrés (au plus 10)
static constexpr uint8_t  WIFI_WEB_SCAN_MAX       = 30;           // réseaux listés par le bouton « Scanner »
static constexpr uint32_t WIFI_USB_POLL_MS        = 500;          // lecture de la présence USB
static constexpr uint8_t  WIFI_USB_STABLE_READS   = 3;            // lectures identiques de suite
// Mode Wi-Fi (page WIFI MODE des réglages, storage::d.wifiMode, clé NVS "wfMode") :
//   WIFI_SET_AUTO : radio allumée sur USB seulement (défaut) ;
//   WIFI_SET_OFF  : radio toujours coupée, même sur USB (ni connexion, ni NTP, ni point d'accès) ;
//   WIFI_SET_ON   : Wi-Fi forcé, voir ci-dessous.
static constexpr uint8_t  WIFI_SET_AUTO  = 0;
static constexpr uint8_t  WIFI_SET_OFF   = 1;
static constexpr uint8_t  WIFI_SET_ON    = 2;
static constexpr uint8_t  WIFI_SET_COUNT = 3;
// Wi-Fi forcé (mode WIFI_SET_ON) : radio aussi sur batterie
// tant que le niveau (power::batteryLevel()) est > WIFI_FORCE_BATT_MIN_PCT. Niveau
// <= WIFI_FORCE_BATT_MIN_PCT (ou illisible) : radio coupée ; elle ne repart qu'à
// >= WIFI_FORCE_BATT_RESUME_PCT. Anti-oscillation : niveau lu toutes les WIFI_FORCE_BATT_POLL_MS,
// coupure après WIFI_FORCE_BATT_OFF_READS lectures basses de suite, redémarrage après une coupure
// seulement après WIFI_FORCE_BATT_ON_READS lectures hautes de suite ; 1re décision (mode ON
// choisi, démarrage) après WIFI_FORCE_BATT_FIRST_READS lectures identiques.
static constexpr int      WIFI_FORCE_BATT_MIN_PCT     = 20;    // coupure à 20 % ou moins
static constexpr int      WIFI_FORCE_BATT_RESUME_PCT  = 25;    // redémarrage à 25 % ou plus
static constexpr uint32_t WIFI_FORCE_BATT_POLL_MS     = 2000;  // lecture de la jauge
static constexpr uint8_t  WIFI_FORCE_BATT_FIRST_READS = 3;     // ~4 s
static constexpr uint8_t  WIFI_FORCE_BATT_OFF_READS   = 5;     // ~8 s
static constexpr uint8_t  WIFI_FORCE_BATT_ON_READS    = 30;    // ~1 min
static_assert(WIFI_FORCE_BATT_RESUME_PCT > WIFI_FORCE_BATT_MIN_PCT, "seuils Wi-Fi force");

// ---- Synchronisation NTP de la RTC (src/wifi_config.cpp) ----
// Uniquement en mode station (réseau enregistré, adresse IP obtenue), jamais en point d'accès
// (pas d'accès Internet). Requête lancée à chaque connexion, puis toutes les NTP_RESYNC_MS tant
// que la connexion reste active (NTP_RETRY_MS après un échec). Non bloquant : le statut SNTP
// est consulté à chaque tour de wifi_config::loop(), abandon après NTP_TIMEOUT_MS.
// L'heure UTC reçue est convertie en heure locale = UTC + décalage du fuseau (page TIMEZONE du
// menu horloge, PetData::tzOffset, clé NVS "tz", en heures entières ; pas de changement
// d'heure automatique : heure d'été de Paris = UTC+2 à régler à la main), puis écrite avec
// rtc::setDateTime() au début de la minute suivante (setDateTime() met les secondes à 0 : on
// attend la minute ronde pour ne pas perdre jusqu'à 59 s). La RTC et rtc_clock.cpp restent en
// heure locale sans fuseau. Décalage modifié après une synchronisation réussie depuis le
// démarrage : RTC réécrite à la minute suivante avec l'heure système (UTC) + nouveau décalage,
// sans attendre le réseau (sinon : appliqué à la prochaine synchronisation).
// Heure refusée (RTC inchangée) si l'année est avant NTP_MIN_YEAR ou après 2099.
static constexpr bool     NTP_ENABLED    = true;
static constexpr char     NTP_SERVER[]   = "pool.ntp.org";
static constexpr uint32_t NTP_TIMEOUT_MS = 10000;      // attente maximale de la réponse
static constexpr uint32_t NTP_RESYNC_MS  = 86400000;   // resynchronisation : une fois par jour
static constexpr uint32_t NTP_RETRY_MS   = 600000;     // nouvel essai 10 min après un échec
static constexpr uint16_t NTP_MIN_YEAR   = 2025;       // année minimale jugée plausible
// Fuseau horaire (page TIMEZONE) : décalage UTC en heures, de TZ_OFFSET_MIN_H à TZ_OFFSET_MAX_H.
// Défaut UTC+1 = heure d'hiver de Paris (l'ancien réglage fixe NTP_TZ « CET-1CEST »).
static constexpr int8_t   TZ_OFFSET_DEFAULT_H = 1;
static constexpr int8_t   TZ_OFFSET_MIN_H     = -12;
static constexpr int8_t   TZ_OFFSET_MAX_H     = 12;
