# Pocket Pikachu V6 – Waveshare ESP32-S3-Touch-AMOLED-1.8

> **Version 6 (V6)**, créée à partir de la V5. Le détail des changements est dans
> [CHANGELOG.md](CHANGELOG.md). Les étiquettes `V7` / `V8` / `V9` des commentaires du code sont
> des étapes de l'ancien portage M5Stack Core2, pas des versions de ce projet.

Portage personnel de l'émulateur web
[Pocket-pikachu-emulator](https://github.com/Alberto-rp/Pocket-pikachu-emulator) (podomètre /
animal virtuel Pikachu) sur la carte **Waveshare ESP32-S3-Touch-AMOLED-1.8**, en C++ avec le
framework Arduino et PlatformIO. Tout ce qui dépend de la carte est isolé dans
`src/board_waveshare.*`.

## État des tests

La plupart des fonctions ajoutées depuis la V3 sont notées dans le CHANGELOG comme
**« compilé, non testé sur la carte »** :

- V2 : RTC via la bibliothèque RTC_NXP_Arduino (compilé, non téléversé, non testé sur la carte) ;
- V3 : synchronisation NTP de la RTC, Wi-Fi multi-réseaux, bouton « Scanner les réseaux » de la
  page web ;
- V4 : icône Wi-Fi / point d'accès en bas à gauche, page WIFI des réglages, déplacement des pages ;
- V5 : retrait de la flèche des pages de réglages, page RESET avec STEP / ALL, en-têtes redessinés ;
- V6 : page WIFI MODE (AUTO / FORCE OFF / FORCE ON), SSID et IP avec défilement sur la page WIFI,
  ordre des pages (WIFI MODE avant WIFI), en-tête « OPTIONS ».

La page TIMEZONE (fuseau horaire) n'a pas d'entrée dédiée dans le CHANGELOG ; elle est décrite
ici d'après le code (`src/pet.cpp`, `src/wifi_config.cpp`, `src/config.h`).

## Impression 3D

Le boîtier pour transformer la carte en montre peut être imprimé en 3D ; les fichiers sont sur
[Thingiverse](https://www.thingiverse.com/thing:7456838).

## Affichage et écran tactile (`src/display.cpp`, `src/input.cpp`)

- L'écran LCD d'origine (grille de 36 × 30 pixels) est reproduit sur l'AMOLED 368 × 448 en
  portrait (`LCD_ROTATION = 0`) : chaque pixel de la grille fait 10 × 10 px. Une bande en haut
  affiche les icônes du menu, une bande en bas le compteur de pas, la batterie et l'icône
  Wi-Fi.
- Dessin dans un tampon en PSRAM ; seules les lignes modifiées sont envoyées à l'écran.
- **Thèmes** (page THEME des réglages) : **Color** (fond vert LCD d'origine) ou **Dark** (fond
  noir, pixels allumés en vert ; thème par défaut, moins gourmand sur un AMOLED). Le changement
  est immédiat.
- **Luminosité** (page BRIGHT) : 25 / 50 / 75 / 100 %. Luminosité au démarrage : `BRIGHT_ON`
  (110/255).
- Extinction de l'écran après 30 s sans activité (`SCREEN_OFF_MS`, `ECO_SCREEN_OFF_MS`).
- Pourcentage de batterie lu sur l'AXP2101.

### Zones tactiles

La carte n'a pas de boutons A / B / C physiques. L'écran est partagé en trois zones verticales :

| Zone | Rôle général |
|---|---|
| Tiers gauche = **A** | précédent / retour / diminuer |
| Centre = **B** | valider / action |
| Tiers droit = **C** | suivant / augmenter |

- **Appui court** : A, B ou C selon la zone.
- **Appui long** (800 ms ou plus sans bouger, `HOLD_MS`) : A long, B long ou C long.
- **Glissé** (40 px ou plus, `FLICK_PX`) : simule un pas.
- **Bouton BOOT** : clic = B, appui long = B long.
- **BOOT + doigt sur l'écran maintenus 3 s** (`RESET_COMBO_MS`) : remise à zéro de la partie.
- Écran éteint : A, B ou C le rallume.
- Le bouton PWR (géré par l'AXP2101) n'est pas utilisé.

## Le Pikachu, les animations et les états (`src/pet.cpp`)

- Machine à états non bloquante (cadencée par `millis()`, sans `delay()`), portage de la
  logique du `script.js` d'origine.
- Animations en flash (`src/anims.h`, généré par `tools/gen_anims.py`).
- Comportements selon l'heure : dormir, manger, se brosser les dents, bain, sucette / glace,
  château de sable, lecture, télévision, ordinateur, cubes, étude, cerf-volant, voiture
  télécommandée, yoyo, piano, salto, vol, plongée, ballon, trompette, salutations…
- **Amitié** à 5 états : parti, fâché, normal, aime, adore. Baisse quotidienne désactivable
  (page REL DROP).
- **Paliers de pas** qui débloquent des animations, selon la difficulté :
  - facile : 1 500 / 3 000 / 4 500 / 10 000 pas ;
  - moyen : 15 000 / 30 000 / 45 000 / 100 000 ;
  - difficile : 150 000 / 300 000 / 450 000 / 1 000 000.
- Écran de fin de partie au dernier palier, sauf en mode LIMITLESS.
- Séquence de démarrage / éclosion (Poké Ball).
- **B long** depuis le Pikachu : écran **STATE** (amitié et total des pas).

### Podomètre (`src/pedometer.cpp`)

- Accéléromètre QMI8658 lu à 100 Hz (50 Hz écran éteint en mode ÉCO).
- Un pas est compté quand |‖a‖ − 1 g| dépasse 3,0 m/s² (environ 0,306 g), avec au moins
  250 ms entre deux pas.
- 20 pas = 1 watt (monnaie du jeu). 20 pas de suite déclenchent l'animation de marche.

### Menu principal (icônes en haut de l'écran)

Depuis le Pikachu, A / C déplacent la sélection, B ouvre l'élément, C long ouvre les réglages.

1. **Horloge** (voir ci-dessous).
2. **Cadeau** : choisir un nombre de watts (3 chiffres) à donner au Pikachu ; C augmente le
   chiffre (C long le diminue), B passe au chiffre suivant puis donne.
3. **Jeu** : machine à sous à 3 rouleaux (5 W la partie, bonus « 777 ») ; B mise puis arrête
   les rouleaux un par un, A sort (sauf pendant une partie), A long force la sortie.
4. **Réglages** (voir plus bas).

A long : retour au Pikachu depuis la plupart des sous-menus.

## Menu Horloge

Le menu Horloge a quatre pages, parcourues avec C (suivante) et A (précédente) :
heure → ALARM → TIMER → TIMEZONE.

### Heure et date

- Heure au format 12 h avec indicateur AM/PM, deux-points clignotants, date `jj/mm/aa`
  au-dessus, cloche de l'alarme en dessous (OFF / ON).
- **B long** : réglage de l'heure et de la date (heures → minutes → jour → mois → année, de
  2024 à 2099, années bissextiles gérées). A / C changent le champ, B passe au champ suivant ;
  le dernier valide et écrit la RTC.
- RTC jamais réglée ou invalide au démarrage : valeur par défaut 01/01/2026 12:00 et ouverture
  de l'écran de réglage.

### Alarme (page ALARM)

- B active / désactive l'alarme. B long lance le réglage (A / C changent, B valide les heures
  puis les minutes ; la validation active l'alarme). A long annule le réglage.
- Se déclenche au plus une fois par minute et rallume l'écran s'il est éteint.
- Sonnerie : extrait PCM « pika-pikachu » (`src/alarm_sound.h`, généré par
  `tools/gen_alarm_sound.py`), joué en boucle sans bloquer, 30 s au plus (`ALARM_RING_MS`).
  N'importe quel appui (tactile ou BOOT) l'arrête.
- Volume propre à l'alarme : page **ALARM VOL** des réglages. Aucun son à 0 %. La vibration est
  appelée mais sans effet : la carte n'a pas de moteur.

### Minuteur (page TIMER)

- Compte à rebours affiché `H:MM:SS`, durée réglable de 1 min à 99 h 59 min. Tant qu'aucune
  durée n'a été réglée, la page affiche `-:--:--` et le minuteur ne peut pas démarrer.
- B : démarrer (sans durée réglée : ouvre le réglage), pause en cours (« PAUSE » clignote),
  reprise en pause. B long : réglage de la durée à l'arrêt, annulation du compte à rebours en
  cours ou en pause.
- Réglage : A / C changent le champ qui clignote, B valide les heures puis les minutes (0:00
  refusé), A long annule.
- Dernière durée mémorisée (clé NVS `timerMin`), conservée par RESET ALL.
- Basé sur `millis()` : le compte à rebours continue écran éteint et dans les autres menus.
- À zéro : même sonnerie et même volume (ALARM VOL) que l'alarme, 30 s au plus, rallume l'écran.

### Fuseau horaire (page TIMEZONE)

- La page affiche « TIMEZONE » et le décalage courant, par exemple `UTC+1`.
- B ouvre le sous-menu `-1H` / `+1H` / `RETOUR` : A / C déplacent le curseur « > », B exécute le
  choix. Le décalage est enregistré aussitôt (clé NVS `tz`).
- Plage : de **UTC−12 à UTC+12** (`TZ_OFFSET_MIN_H`, `TZ_OFFSET_MAX_H`), heures entières,
  **défaut UTC+1** (`TZ_OFFSET_DEFAULT_H`). Le réglage est conservé par RESET ALL.
- **Pas de changement d'heure automatique** : pour l'heure d'été de Paris, régler UTC+2 à la
  main (+1H au printemps, −1H à l'automne).
- RETOUR ou A long : retour à la page TIMEZONE ; sur la page TIMEZONE, A revient à TIMER et
  A long au Pikachu.

## RTC, NTP et sauvegarde de l'heure (`src/rtc_clock.cpp`, `src/wifi_config.cpp`)

- L'heure est gardée par la **RTC PCF85063** de la carte, lue une fois par seconde avec la
  bibliothèque [RTC_NXP_Arduino](https://registry.platformio.org/libraries/teddokano/RTC_NXP_Arduino)
  (classe `PCF85063A`, adresse 0x51). Elle conserve l'heure entre deux redémarrages tant que
  son alimentation de secours tient. Si la RTC est absente ou illisible, l'heure continue avec
  `millis()`.
- Chaque lecture est contrôlée (erreur I2C, drapeau d'arrêt de l'oscillateur, année 2024–2099),
  chaque écriture est relue. Au démarrage, plusieurs lectures sont faites et la valeur par
  défaut n'est écrite que si la RTC est vraiment invalide ; jamais d'écriture en cours de
  fonctionnement en dehors d'un réglage ou d'une synchronisation.
- La RTC contient directement l'heure locale (pas de fuseau dans la RTC).
- **Synchronisation NTP** (`NTP_*` dans `src/config.h`) : uniquement en mode station (réseau
  enregistré, adresse IP obtenue), jamais en point d'accès. Requête à `pool.ntp.org` à chaque
  connexion, puis une fois par jour (nouvel essai 10 min après un échec), non bloquante,
  abandon après 10 s. L'heure UTC reçue + le décalage de la page TIMEZONE est écrite dans la
  RTC au début de la minute suivante. Heure refusée si l'année est avant 2025 ou après 2099.
- Décalage changé après une synchronisation réussie depuis le démarrage : la RTC est réécrite
  à la minute suivante avec le nouveau décalage, sans attendre le réseau ; sinon il est
  appliqué à la prochaine synchronisation.
- **Non testé sur la carte** (CHANGELOG V2 et V3).

## Menu Réglages

En-tête « OPTIONS ». A / C changent de page, B change la valeur. Ouverture sur DIFF LEVEL.
Ordre réel des pages (`SET_*` dans `src/pet.cpp`) :

| # | Page | Effet de B |
|---|---|---|
| 1 | **DIFF LEVEL** | ouvre le choix de la difficulté (facile / moyen / difficile) |
| 2 | **REL DROP** | ouvre l'interrupteur ON / OFF de la baisse quotidienne d'amitié |
| 3 | **SOUND** | volume général : 0 → 25 → 50 → 75 → 100 % |
| 4 | **ALARM VOL** | volume de l'alarme et du minuteur : 0 → 25 → 50 → 75 → 100 % |
| 5 | **BRIGHT** | luminosité : 25 → 50 → 75 → 100 % |
| 6 | **LIMITLESS** | ON / OFF : pas de fin de partie au dernier palier |
| 7 | **ECO** | ON / OFF : mode économie d'énergie (activé par défaut) |
| 8 | **THEME** | Color / Dark |
| 9 | **WIFI MODE** | AUTO → FORCE OFF → FORCE ON → AUTO |
| 10 | **WIFI** | lecture seule (B sans effet) : SSID et IP, ou identifiants du point d'accès |
| 11 | **RESET** | choix **STEP** ou **ALL** |

Page **RESET** (dernière) : C déplace le curseur de STEP à ALL, A de ALL à STEP.
- **STEP** : B remet le compteur de pas à zéro (sans confirmation).
- **ALL** : B affiche « SURE? », un 2e B remet toute la partie à zéro (A / C annule). Les
  réglages de l'appareil (volume d'alarme, durée du minuteur, fuseau, mode Wi-Fi…) sont
  conservés.

Les réglages sont enregistrés en NVS (`Preferences`, espace `pokpik`), immédiatement pour la
plupart ; les autres données (pas, watts, amitié, paliers, alarme…) au plus toutes les 30 s.

## Wi-Fi (`src/wifi_config.*`)

### Réseaux enregistrés et point d'accès

- Jusqu'à **5 réseaux** enregistrés (`WIFI_MAX_NETWORKS`), en NVS (espace `wifi`).
- Au démarrage du Wi-Fi : scan asynchrone (10 s au plus), puis connexion au réseau enregistré
  visible qui a **le meilleur signal** (RSSI). En cas d'échec après 15 s
  (`WIFI_CONNECT_TIMEOUT_MS`), réseau enregistré suivant par signal décroissant.
- Aucun réseau enregistré visible, ou toutes les connexions en échec : **repli sur le point
  d'accès** `Pikachu`, mot de passe `pikapika` (WPA2, `WIFI_AP_SSID` / `WIFI_AP_PASS`),
  adresse `192.168.4.1`. Nom d'hôte DHCP en station : `pikachu`.

### Page web de configuration

Accessible sur `http://<adresse IP>/` (station) ou `http://192.168.4.1/` (point d'accès) :
- liste des réseaux enregistrés, ajout (SSID déjà connu : mot de passe remplacé), suppression ;
- après un ajout : nouveau scan et nouvelle tentative de connexion, sans redémarrer la carte ;
- bouton **« Scanner les réseaux »** : réseaux visibles triés par signal (nom, dBm, ouvert ou
  protégé, 30 au plus) ; un clic remplit le champ SSID sans enregistrer.

**Non testé sur la carte** (CHANGELOG V3).

### Mode Wi-Fi (page WIFI MODE)

Clé NVS `wfMode`, défaut AUTO, conservé par RESET ALL.

- **AUTO** : Wi-Fi seulement quand l'USB est branché (présence lue sur l'AXP2101, changement
  retenu après 3 lectures identiques espacées de 500 ms). USB débranché : serveur arrêté, radio
  coupée.
- **FORCE OFF** : Wi-Fi toujours coupé, même sur USB (ni scan, ni connexion, ni NTP, ni point
  d'accès).
- **FORCE ON** : Wi-Fi aussi sur batterie, selon le niveau (`WIFI_FORCE_BATT_*` dans
  `src/config.h`) :
  - allumé tant que la batterie est **au-dessus de 20 %** ;
  - coupé à **20 % ou moins** (ou niveau illisible) ;
  - après une coupure, rallumé seulement à **25 % ou plus** ;
  - anti-oscillation : niveau lu toutes les 2 s, coupure après 5 lectures basses de suite
    (environ 8 s), redémarrage après 30 lectures hautes de suite (environ 1 min) ;
  - **USB branché : Wi-Fi toujours allumé**, quel que soit le niveau.

Tant que la radio est active, le light sleep du mode ÉCO est refusé.

**Non testé sur la carte** (CHANGELOG V6).

### Icônes d'état en bas à gauche

- Station connectée : icône réseau « ((•)) » seule.
- Point d'accès actif : même icône suivie du texte **« AP »**.
- Wi-Fi coupé ou non connecté : pas d'icône.

**Non testé sur la carte** (CHANGELOG V4).

### Page WIFI des réglages

- Station connectée : **SSID** sur la première ligne et **adresse IP** complète sur la
  deuxième. Un texte trop large pour la zone **défile** vers la gauche (1 px toutes les 200 ms,
  pause au début et à la fin, puis retour au début) ; chaque ligne défile indépendamment, un
  texte qui tient reste fixe. Caractère sans glyphe affiché « ? ».
- Point d'accès : « AP ID/PASS », puis `Pikachu` et `pikapika`.
- Sinon : « WIFI » et « OFFLINE ».

**Non testé sur la carte** (CHANGELOG V4 et V6).

## Batterie et économie d'énergie (`src/power.cpp`)

- CPU à 160 MHz écran allumé, 80 MHz écran en veille (et pendant l'assombrissement en ÉCO).
- Ampli et codec ES8311 mis en veille après 2 s de silence.
- Tactile en mode « monitor » (balayage lent) sans doigt posé.
- **Mode ÉCO** (activé par défaut) : après 20 s sans contact, luminosité réduite à 20/255
  jusqu'au contact suivant ; sur batterie (sans USB) et Wi-Fi coupé, light sleep (50 ms au plus)
  entre deux échantillons du podomètre, écran éteint et allumé ; réveil par minuterie, doigt ou
  BOOT. Pas de deep sleep (podomètre et alarme en continu).
- Les gains indiqués dans `src/config.h` sont des estimations, non mesurées.

## Son

- Codec ES8311 en I2S, bips générés par une tâche dédiée, non bloquants ; bip à chaque appui.
- La même tâche joue la sonnerie PCM de l'alarme et du minuteur.

## Matériel

- **Carte** : Waveshare ESP32-S3-Touch-AMOLED-1.8.
- **Microcontrôleur** : ESP32-S3R8 (16 Mo de flash QIO, 8 Mo de PSRAM octale).
- **Écran** : AMOLED 1,8″ 368 × 448, QSPI. Contrôleur **CO5300** par défaut
  (`WS_USE_CO5300 1` dans `src/board_waveshare.h`), mettre `0` pour un SH8601.
- **Bus I2C partagé** : extenseur TCA9554, tactile FT3168, PMU AXP2101, IMU QMI8658, RTC
  PCF85063, codec ES8311. Un périphérique absent est simplement désactivé.

| Fonction | GPIO | État dans le code |
|---|---|---|
| Écran QSPI CS / SCK | 12 / 11 | vérifié |
| Écran QSPI D0–D3 | 4, 5, 6, 7 | vérifié |
| I2C SDA / SCL | 14 / 15 | vérifié (le code essaie aussi l'ordre inverse) |
| INT tactile | 21 | vérifié |
| Bouton BOOT | 0 | vérifié |
| I2S MCLK / BCLK / WS / DOUT / DIN | 16 / 9 / 45 / 8 / 10 | hypothèse |
| Activation de l'ampli | 46 | hypothèse |

Les valeurs marquées `[H]` dans `src/board_waveshare.h` (broches audio, adresses I2C,
registres AXP2101 / FT3168) restent à confirmer sur le schéma Waveshare.

## Compilation et téléversement (PlatformIO)

Configuration (`platformio.ini`) :
- environnement **`[env:esp32s3]`** ;
- `platform = espressif32` (version non épinglée ; le commentaire mentionne 8.0.0,
  Arduino-ESP32 3.3.x), `board = waveshare_esp32_s3_touch_amoled_18`, `framework = arduino` ;
- `lib_deps` : `moononournation/GFX Library for Arduino@^1.6.0` (écran) et
  `teddokano/RTC_NXP_Arduino@^1.1.3` (RTC) ;
- `extra_scripts = pre:tools/pio_skip_lib_tests.py` : exclut l'exemple `test_LM75B.cpp` de la
  dépendance `I2C_device_Arduino`, qui ne compile pas sur ESP32-S3 ;
- mémoire : `qio_opi`, flash QIO 16 Mo, partitions `default_16MB.csv` ;
- `upload_port = /dev/ttyACM0`.

Si la définition de carte `waveshare_esp32_s3_touch_amoled_18` n'existe pas dans votre version
de la plateforme, la remplacer par `board = esp32-s3-devkitc-1` avec
`board_upload.flash_size = 16MB`.

Étapes :

1. Installer PlatformIO Core (Python 3) :
   ```bash
   pip install -U platformio
   ```
2. Cloner le dépôt :
   ```bash
   git clone https://github.com/ferrader/pocket-pikachu-waveshare-amoled-18.git
   cd pocket-pikachu-waveshare-amoled-18
   ```
3. Compiler :
   ```bash
   pio run -e esp32s3
   ```
4. Téléverser (câble USB branché) :
   ```bash
   pio run -e esp32s3 -t upload
   ```
   Le port dépend de la machine : `/dev/ttyACM0` (valeur de `platformio.ini`) ou
   `/dev/ttyUSB0`. Vérifier avec `pio device list`, puis au besoin :
   ```bash
   pio run -e esp32s3 -t upload --upload-port /dev/ttyUSB0
   ```
   Sous Linux, l'utilisateur doit avoir accès au port (groupe `dialout` ou règles udev de
   PlatformIO). Si le téléversement n'arrive pas à se connecter, maintenir le bouton **BOOT**
   pendant le lancement du téléversement.

### Régénérer les animations (facultatif)

`src/anims.h` est fourni. Pour le régénérer (Python 3, bibliothèque standard seulement) :

```bash
python3 tools/gen_anims.py chemin/vers/anims.json src/anims.h
```

`anims.json` vient du projet web d'origine et n'est pas inclus dans ce dépôt.

### Régénérer la sonnerie (facultatif)

`src/alarm_sound.h` est fourni. Pour le régénérer depuis un fichier audio (Python 3 et
`ffmpeg`) :

```bash
python3 tools/gen_alarm_sound.py ~/Téléchargements/pika-pikachu.mp3
```

Options : `--rate` (défaut 8000 Hz), `--start`, `--duration` (défaut 8,5 s), `--fade`,
`--no-compress`, `--out` (défaut `src/alarm_sound.h`).

## Points à vérifier

- Tout ce qui est noté « non testé sur la carte » dans [État des tests](#état-des-tests).
- Contrôleur d'écran (CO5300 ou SH8601) selon la révision de la carte.
- Valeurs `[H]` de `src/board_waveshare.h`.
- Dérive de la RTC sur plusieurs heures, quartz 32,768 kHz et alimentation de secours
  (voir `NOTES_REPRISE.md`).

## Licence

Projet sous licence **Creative Commons Attribution - Pas d'utilisation commerciale 4.0
International** (**CC BY-NC 4.0**). Texte complet dans le fichier [LICENSE](LICENSE) ; page
officielle : https://creativecommons.org/licenses/by-nc/4.0/

Ce projet est un portage de
[Pocket-pikachu-emulator](https://github.com/Alberto-rp/Pocket-pikachu-emulator) ; la licence
du projet d'origine et ses conditions de réutilisation (code et images des animations) doivent
être vérifiées avant toute diffusion.
