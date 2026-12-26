# Changelog — Pocket Pikachu Waveshare AMOLED 1.8

## V6 — 26/12/2026 : créée à partir de la V5

- Copie de la V5 (dossier .pio exclu), aucune modification de code pour l'instant.
- Réglages : nouvelle page WIFI MODE (libellé « FORCE » renommé « MODE », affichage seulement) à trois modes AUTO / OFF / ON (défaut AUTO), B fait défiler AUTO -> OFF -> ON -> AUTO, A / C naviguent ; page entre WIFI et RESET (`SET_WIFI_FORCE` = 9, `SET_RESET` = 10, RESET reste la dernière page) ; « WIFI » lignes 8-12 (x 5..17), « MODE » lignes 16-20 (x 5..22 : M 5..9, O 11..14, D 16..18, E 20..22, glyphes déjà présents), mode lignes 23-27, libellés « AUTO » (16 px, x 5..20), « FORCE OFF » (35 px, x 0..34) et « FORCE ON » (32 px, x 0..31) au lieu de « OFF » / « ON » ; les deux libellés FORCE sont placés à x 0 (pas de curseur sur cette ligne) car à x 5 ils dépasseraient la colonne 35 (jusqu'à 39 et 36), glyphes tous présents, logique / `WIFI_SET_*` / `wfMode` inchangés, « WIFI MODE » sur une ligne ferait 34 px (x 5..38) et déborderait. AUTO : Wi-Fi seulement sur USB, comme avant. OFF : Wi-Fi toujours coupé, même sur USB (ni scan, ni connexion, ni NTP, ni point d'accès), radio coupée dès le passage à OFF. ON : Wi-Fi (station puis point d'accès en cas d'échec) aussi sur batterie si le niveau (`power::batteryLevel()`, relais de `board::batteryLevel()`) est > 20 % ; à 20 % ou moins (ou niveau illisible) radio coupée, redémarrage automatique à 25 % ou plus ; anti-oscillation : niveau lu toutes les 2 s (seulement en mode ON), coupure après 5 lectures basses de suite, redémarrage après 30 lectures hautes de suite (~1 min), constantes `WIFI_FORCE_BATT_*` de `src/config.h` ; USB présent : Wi-Fi allumé quel que soit le niveau. Clé NVS `wfMode` (espace `pokpik`, 0 = AUTO, 1 = OFF, 2 = ON, constantes `WIFI_SET_*`), valeur invalide -> AUTO ; clé absente : migration depuis l'ancienne clé booléenne `wfForce` (vraie -> ON, sinon AUTO) ; conservée par RESET ALL comme les autres réglages de l'appareil (`src/pet.cpp`, `src/wifi_config.*`, `src/storage.*`, `src/power.*`, `src/config.h`) — compilé, non testé sur la carte.
- Réglages > WIFI en station connectée : le SSID du réseau remplace l'étiquette « WIFI IP » lignes 8-12 (curseur « > » x 0..2, SSID x 5..35, 31 px au plus), adresse IP inchangée lignes 16-20 et 22-26 (coupée après un point). SSID trop large : **tronqué sur une seule ligne** et terminé par « .. » (ex. « Livebox-A1B2 » → « Livebox.. ») ; pas de découpe sur 2 lignes car SSID 2 lignes + IP 2 lignes demanderaient 23 lignes, il n'en reste que 22 (8..29). Caractère sans glyphe (UTF-8 multi-octets, contrôle) affiché « ? ». Glyphes ajoutés à la police 3x5 pour tout l'ASCII imprimable manquant (J K Q X Y, b d f g j m n q s v w x y z, ponctuation et symboles), glyphes existants inchangés. Nouvelle fonction `wifi_config::staSsid(char*, size_t)` (lecture seule, `State::STA` et `staLinkUp`) ; page redessinée aussi quand le SSID change. Point d'accès, OFFLINE et autres pages inchangés (`src/pet.cpp`, `src/wifi_config.*`) — compilé, non testé sur la carte.
- Réglages > WIFI en station connectée : SSID seul lignes 8-12 (curseur « > » x 0..2, zone x 5..35, 31 px) et adresse IP complète sur une seule ligne, lignes 16-20 (même zone), au lieu de l'IP coupée en deux. Texte plus large que 31 px : défilement vers la gauche (marquee) de 1 px toutes les 200 ms, arrêt 1,2 s au début et 0,8 s quand la fin du texte touche le bord droit (x 35), puis retour au début ; chaque ligne indépendante, texte qui tient = fixe. Cadencé par `millis()` dans `dynamicScreens()` (aucun `delay()`), seule la zone de la ligne (x 5..35, 5 lignes) est effacée puis redessinée, pixels découpés à la zone. `fitSsid()` (troncature « .. ») remplacée par `sanitizeSsid()` (« ? » pour un caractère sans glyphe, sans troncature) ; `drawTextWrapped()`, devenue inutilisée, supprimée. Point d'accès, OFFLINE, ordre des pages, Wi-Fi / NTP / RTC / alarme / WIFI MODE inchangés (`src/pet.cpp`) — compilé, non testé sur la carte.
- Réglages : page WIFI MODE déplacée juste avant la page WIFI (informations SSID / IP ou AP ID/PASS). Ordre : DIFF LEVEL, REL DROP, SOUND, ALARM VOL, BRIGHT, LIMITLESS, ECO, THEME, WIFI MODE, WIFI, RESET (`SET_WIFI_FORCE` = 8, `SET_WIFI` = 9, `SET_RESET` = 10 = `SET_LAST`, `static_assert` sur l'ordre) ; navigation A / C, ouverture sur DIFF LEVEL et retours (REL DROP, DIFF) inchangés car écrits avec les noms de constantes ; Wi-Fi / NTP / RTC / alarme / stockage non touchés (`src/pet.cpp`) — compilé, non testé sur la carte.
- Réglages : en-tête « OPTION » → « OPTIONS ». Le mot est tracé en pixels dans les images d'origine (`F_SETTINGS_*`, `F_SETTINGSBACKUP_*`, `F_SETTINGSREL_*`, `F_SETTINGSDIFF_*` de `src/anims.h`, lignes 0-4, x 1..21) ; images **non modifiées** : `drawSettingsHeader()` ajoute un « S » (police 3 x 5) à x 23..25 lignes 0-4, « OPTIONS » occupe x 1..25, sans toucher la ligne 5 vide ni la pointillée ligne 6. Toutes les pages de réglages en profitent. Exception : la sous-page de choix de difficulté (`showDiff()`, images `F_SETTINGSDIFF_*`) garde « OPTION-DIF » d'origine (x 1..34), faute de place pour un « S » (`src/pet.cpp`) — compilé, non testé sur la carte.

## V5 — 26/12/2026 : créée à partir de la V4

- Copie de la V4 (dossier .pio exclu), aucune modification de code pour l'instant.
- Réglages : flèche coudée des images d'origine retirée sur toutes les pages de réglages (RESET, DIFF LEVEL, REL DROP, REL ON/OFF, SOUND, ALARM VOL, BRIGHT, LIMITLESS, ECO, THEME, WIFI, RESET ALL) : pointe et tige lignes 0-5 x 31..35, raccord ligne 6 x 29 et 31, trait x 28 lignes 7-10, trait ligne 10 x 25..27 (`eraseSettingsArrow()`, `drawSettingsHeader()`, `stillSettings()` dans `src/pet.cpp`) ; pointillée et textes inchangés, jeu et menu principal non touchés — compilé, non testé sur la carte.
- Réglages : page de remise à zéro du compteur de pas (ancienne 1re page, image `F_SETTINGS_RESET`) supprimée ; ordre : DIFF LEVEL, REL DROP, SOUND, ALARM VOL, BRIGHT, LIMITLESS, ECO, THEME, WIFI, RESET (`SET_DIFF` = 0 … `SET_WIFI` = 8, `SET_RESET` = 9), ouverture sur DIFF LEVEL inchangée. La page RESET (dernière) propose « STEP » (lignes 16-20, x 5..19) et « ALL » (lignes 23-27, x 5..15) sous le titre « RESET » (lignes 8-12), curseur « > » devant le choix (C : STEP → ALL, A : ALL → STEP puis page WIFI) ; B sur STEP remet le compteur de pas à zéro comme l'ancienne page (sauvegarde, bip, sans confirmation) ; B sur ALL : « SURE? » puis 2e B = reset complet comme avant (A / C annule) — compilé, non testé sur la carte.
- Réglages : la 1re page affichait encore « RESET » parce que les images d'origine `F_SETTINGS_DIFFLEVEL`, `F_SETTINGS_RELDROP`, `F_SETTINGSREL_ON` / `OFF` sont des listes de 3 lignes qui commencent par « RESET » (lignes 8-12). Ces pages sont maintenant redessinées comme les autres : en-tête OPTIONS, « > DIFF-LEVEL » (x 5..32) ou « > REL-DROP » (x 5..33) ligne 8, texte copié de l'image d'origine ; sous-page REL : titre « REL-DROP » ligne 8 + interrupteur ON / OFF d'origine lignes 15-20 ; `stillSettings()` supprimée (`showDiffLevelSetting()`, `showRelDropSetting()`, `showRelToggle()` dans `src/pet.cpp`) ; numéros de page et navigation A / B / C inchangés — compilé, non testé sur la carte.

## V4 — 26/12/2026 : créée à partir de la V3

- Copie de la V3 (dossier `.pio` exclu), aucune modification de code pour l'instant.
- Icône Wi-Fi en bas à gauche quand connecté — compilé, non testé sur la carte.
- Icône réseau « ((•)) » unique en bas à gauche, 24 x 24 px (x 16..39) : station connectée = icône seule (remplace les trois barres), point d'accès = icône + texte « AP » à sa droite (police 6 x 8 taille 2, texte à x 43..66, zone réservée élargie de 40 à 68 px en AP seulement) — compilé, non testé sur la carte.
- Réglages : page WIFI (dernière page, après RESET ALL, A / C pour naviguer, A long pour sortir, B sans effet) : en point d'accès, « AP SSID » `Pikachu` et « AP PASS » `pikapika` affichés ensemble (lignes 6, 12, 18, 24 de la grille, en-tête OPTIONS sans pointillés), constantes `WIFI_AP_SSID` / `WIFI_AP_PASS` ; en station connectée, « WIFI IP » + adresse IP sur 2 lignes ; sinon « WIFI » + « OFFLINE » ; redessinée seulement quand le mode Wi-Fi ou l'adresse IP change — compilé, non testé sur la carte.
- Réglages > WIFI en point d'accès : les étiquettes « AP SSID » et « AP PASS » sont remplacées par une seule étiquette « AP ID/PASS » sans curseur « > », en-tête OPTIONS complet avec la ligne pointillée (lignes 0-7) comme les autres pages ; « AP ID/PASS » lignes 9-13 (x 0..34 sur 36), `WIFI_AP_SSID` lignes 16-20 (x 5..29), `WIFI_AP_PASS` lignes 23-27 (x 5..31) ; glyphe « / » ajouté à la police 3x5 — compilé, non testé sur la carte.
- Réglages : la page RESET ALL devient la toute dernière page, après WIFI (`SET_WIFI` = 9, `SET_RESET_ALL` = 10, `SET_LAST` = `SET_RESET_ALL`) ; navigation A / C et comportement des autres pages inchangés — compilé, non testé sur la carte.

## V3 — 26/12/2026 : synchronisation NTP de la RTC

- Wi-Fi en mode station : RTC réglée par NTP (`pool.ntp.org`, heure de Paris avec changement d'heure, non bloquant, 10 s max) à chaque connexion puis une fois par jour, jamais en point d'accès (constantes `NTP_*` de `src/config.h`) ; compilé, **non testé sur la carte**.
- Wi-Fi multi-réseaux : jusqu'à 5 réseaux enregistrés (NVS « wifi », clés `n`, `s0`..`s4`, `p0`..`p4` ; l'ancien réseau unique `ssid`/`pass` est migré en tête de liste). Scan asynchrone, connexion au réseau enregistré au meilleur RSSI, puis au suivant après 15 s d'échec, sinon point d'accès. Page web : liste, ajout, suppression (constantes `WIFI_MAX_NETWORKS`, `WIFI_SCAN_TIMEOUT_MS` de `src/config.h`) ; compilé, **non testé sur la carte**.
- Page web : bouton « Scanner les réseaux » (scan asynchrone, `POST /scan` puis `GET /scan` en JSON, 10 s max), réseaux visibles triés par signal (nom, dBm, ouvert/protégé) ; un clic remplit le champ SSID sans enregistrer (constante `WIFI_WEB_SCAN_MAX`) ; compilé, **non testé sur la carte**.

## V2 — 24/12/2026 : RTC via la bibliothèque RTC_NXP_Arduino

Le pilote PCF85063 écrit à la main (dans `src/board_waveshare.cpp`) est remplacé par la
bibliothèque PlatformIO `teddokano/RTC_NXP_Arduino@^1.1.3` (classe `PCF85063A`, adresse 0x51,
bus `Wire` existant). API publique `rtc::*` (`src/rtc_clock.h`) **inchangée** : le jeu ne voit
aucune différence. Compilé avec `pio run` (SUCCESS) ; **non téléversé, non testé sur la carte**.

### Modifié
- `src/rtc_clock.cpp` : réécrit autour d'un objet `PCF85063A dev(Wire, WS_ADDR_PCF85063)`.
  - Détection (`ping()`, 5 essais) et remise en marche si bit STOP actif : déplacées depuis
    `board::begin()` vers `rtc::begin()`.
  - Lecture : rafale de 7 registres avec `reg_r()` de la bibliothèque (compte rendu d'erreur),
    drapeau OS et plage d'année contrôlés. `time()` de la bibliothèque n'est pas utilisée : elle
    ne masque pas le bit OS et ne signale pas les échecs I2C.
  - Écriture : `set()` de la bibliothèque (STOP pendant l'écriture, jour de la semaine calculé),
    puis contrôle : Control_1 relu (lu avant, restauré si STOP resté à 1 ou registre modifié)
    et heure relue (écart de 0 à 2 s attendu). Messages `[rtc] ERREUR …` sinon.
  - Correctif RTC hérité conservé : 5 lectures au démarrage, valeur par défaut écrite seulement si
    le RTC est vraiment invalide, jamais d'écriture en cours de fonctionnement, messages `[rtc]`.
- `src/board_waveshare.h` / `.cpp` : suppression de `board::DateTime`, `rtcEnabled()`, `rtcGet()`,
  `rtcSet()`, `rtcOscStopped()` et de l'initialisation du PCF85063 (`WS_ADDR_PCF85063` reste).
- `src/main.cpp` : commentaires de `board::begin()` / `rtc::begin()` seulement.
- `platformio.ini` : `lib_deps` + `extra_scripts = pre:tools/pio_skip_lib_tests.py`.
- `tools/pio_skip_lib_tests.py` (nouveau) : exclut `test_LM75B.cpp` de `I2C_device_Arduino`
  (exemple inutilisé qui ne compile pas sur ESP32-S3 : macro `INTERRUPT`).
- `README.md`, `NOTES_REPRISE.md` : mis à jour.

## V2 — 24/12/2026 (création)

Copie complète de `pocket-pikachu-waveshare-amoled-18-V1` (sources, `.git`, `.pio`, images,
outils). **Aucun changement de comportement** : seules des étiquettes de version ont été modifiées.
Ni compilation ni téléversement n'ont été faits pour cette V2.

### Modifié
- `README.md` : titre « Pocket Pikachu V2 », encadré de version, précision sur les étiquettes
  `V7` / `V8` / `V9` des commentaires (étapes historiques du portage M5Stack Core2).
- `platformio.ini` : commentaire d'en-tête « Pocket Pikachu V2 ».
- `src/main.cpp` : commentaire d'en-tête « Pocket Pikachu V2 » (commentaire seulement).
- `NOTES_REPRISE.md` : mention « notes héritées de la V1 » (contenu inchangé).
- `CHANGELOG.md` : nouveau fichier.

### Volontairement inchangé
- `src/storage.cpp` : `constexpr uint8_t VERSION = 1` est la **version du format NVS**, pas celle
  du projet. La passer à 2 effacerait les données sauvegardées (pas, watts, amitié, réglages)
  au premier démarrage.
- Étiquettes `V7` / `V8` / `V9` des commentaires de code : historique du portage.
- Dépôt Git : la V2 garde l'historique de la V1 **et le même remote `origin`**
  (`ferrader/pocket-pikachu-waveshare-amoled-18`). Un `git push` depuis la V2 irait sur le même
  dépôt GitHub que la V1.

### Hérité de la V1 (non commité dans la V1)
- `src/rtc_clock.cpp` : correctif RTC (lectures répétées, valeur par défaut écrite seulement si
  le RTC est vraiment invalide, messages `[rtc]`). Compilé dans la V1, téléversement non confirmé
  (voir `NOTES_REPRISE.md`).
- Fichiers non suivis : `NOTES_REPRISE.md`, `images/IMG_20261221_203523.jpg`.

---

## Améliorations possibles (non réalisées, à valider)

### Documentation / commentaires (sans risque)
1. **README, section « Serial console »** : elle dit que le firmware n'affiche aucun message au
   démarrage, mais le correctif RTC affiche maintenant `[rtc] heure lue : …` (et d'autres messages
   `[rtc]`). À mettre à jour.
2. **`src/power.h`** : le commentaire d'en-tête (« Aucun light sleep… », « exactement comme en
   V6 ») et celui de `setLowPower()` (« false : 240 MHz ») sont dépassés : il y a du light sleep
   en mode ÉCO et le CPU actif tourne à `CPU_MHZ_ACTIVE` = 160 MHz.
3. **`src/main.cpp`** : commentaires `power::begin(); // V7 : CPU à 240 MHz` et
   « 80 MHz … 240 MHz sinon » à corriger (160 MHz).
4. **`src/config.h`** : le commentaire de la section Alarme décrit encore les bips.
5. **README, « Building from scratch »** : l'URL de clonage pointe vers le dépôt V1 ; à adapter
   si la V2 a son propre dépôt ou sa propre branche.

### Nettoyage de code (sans effet sur le comportement)
6. **Constantes inutilisées dans `src/config.h`** : `ALARM_BEEPS`, `ALARM_BEEP_GAP_MS`,
   `ALARM_BEEP_MS`, `ALARM_BEEP_HZ` (remplacées par la sonnerie PCM) et `ECO_DARK_THEME`
   (remplacée par la page THEME). Aucune utilisation trouvée dans `src/*.cpp`.
7. **Vibration** : `vibrate(ALARM_VIB_MS)` est appelé alors que la carte n'a pas de moteur
   (`board::setVibration()` est vide). On peut garder (portabilité) ou retirer.

### Configuration
8. **Épingler la plateforme** : `platform = espressif32` n'a pas de version ; le commentaire
   mentionne 8.0.0 (Arduino-ESP32 3.3.x). Fixer la version rend la compilation reproductible.
9. **Version du firmware** : ajouter un `-DFW_VERSION="V2"` dans `build_flags` et l'afficher dans
   la réponse à la commande série `d` (petit changement de comportement : à décider).

### Matériel / à vérifier
10. Valeurs marquées `[H]` dans `src/board_waveshare.h` (broches I2S, ampli GPIO46, adresses
    I2C, registres AXP2101 / FT3168) : à confirmer sur le schéma Waveshare.
11. RTC : mesurer la dérive sur plusieurs heures, vérifier le quartz 32,768 kHz et l'alimentation
    de secours (liste « À faire » de `NOTES_REPRISE.md`).
12. Tâche en attente héritée de la V1 : descendre de 2 px la date, l'heure et l'icône d'alarme
    dans l'affichage du menu Horloge.

### Robustesse (mineur)
13. Commande série `tHHMM` : les caractères ne sont pas vérifiés comme chiffres ; seule la plage
    0–23 / 0–59 est contrôlée (ex. `t1/30` règle 09:30).
