# Notes de reprise — pocket-pikachu (Waveshare AMOLED 1.8, V1)

> Notes héritées de la V1, conservées telles quelles dans la V2 (état relevé le 24/12/2026 sur la V1).

**Date de la session :** jeudi 24 décembre 2026

État du dépôt relevé avec `git status` et `git diff --stat` (branche `main`, à jour avec `origin/main`, rien n'est commité) :

```
 src/board_waveshare.cpp | 21 ++++++++++++---
 src/board_waveshare.h   |  3 ++-
 src/rtc_clock.cpp       | 72 +++++++++++++++++++++++++++++++++++++++----------
 3 files changed, 77 insertions(+), 19 deletions(-)
```

Fichier non suivi : `images/IMG_20261221_203523.jpg`

---

## 0. V2 — RTC passée sur la bibliothèque RTC_NXP_Arduino (24/12/2026)

- Le pilote PCF85063 écrit à la main (`board::rtcGet/rtcSet/rtcEnabled/rtcOscStopped` dans
  `src/board_waveshare.*`) est **supprimé**. `src/rtc_clock.cpp` utilise maintenant
  `teddokano/RTC_NXP_Arduino@^1.1.3` (classe `PCF85063A`, adresse 0x51, bus `Wire` démarré par
  `board::begin()`). L'API `rtc::*` est inchangée.
- La détection du RTC et l'effacement du bit STOP se font maintenant dans `rtc::begin()`
  (avant : `board::begin()`). Les messages `[rtc]` sont les mêmes, plus des contrôles
  après écriture (Control_1 et relecture de l'heure).
- `tools/pio_skip_lib_tests.py` (dans `extra_scripts`) exclut un exemple de la dépendance
  `I2C_device_Arduino` qui ne compile pas sur ESP32-S3.
- Compilation : **OK** (`pio run`, 24/12/2026). **Non téléversé, non testé sur la carte.**
- Les remarques ci-dessous (sections 1 à 3, héritées de la V1) parlent de l'ancien pilote
  dans `board_waveshare.cpp` ; le comportement du correctif est conservé.

## 1. Correction de la RTC

Fichiers modifiés (pas encore commités) :

- `src/rtc_clock.cpp`
- `src/board_waveshare.cpp`
- `src/board_waveshare.h`

Ce qui a changé :

- Les lectures et les écritures de la RTC font maintenant plusieurs essais.
- La valeur par défaut n'est écrite que dans des cas précis, au lieu de l'être systématiquement.
- Des messages `[rtc]` s'affichent sur la console série.
- Nouvelle fonction `board::rtcOscStopped()` (déclarée dans `board_waveshare.h`, définie dans `board_waveshare.cpp`). Elle renvoie vrai si la dernière lecture I2C a trouvé le drapeau OS levé, c'est-à-dire que l'oscillateur s'est arrêté.

État :

- Compilation : **OK** avec `pio run`. Le dernier `firmware.bin` dans `.pio/build/esp32s3/` date du 24/12/2026 à 10:44:46.
- Téléversement : **téléversement non confirmé.** Il a été demandé, mais aucun log de téléversement n'a été trouvé dans le projet.

## 2. Mesure de l'heure

- Le 24/12/2026, entre 10:56 et 10:58 environ, la RTC avançait régulièrement, sans anomalie visible.
- La dérive n'a pas encore été mesurée sur plusieurs heures.

## 3. À faire

- [ ] Vérifier les messages `[rtc]` au démarrage : ouvrir le moniteur série, puis appuyer sur RESET.
- [ ] V2 (RTC_NXP_Arduino) : après téléversement, vérifier `[rtc] heure lue : …` au démarrage,
      régler l'heure depuis le menu puis faire RESET (l'heure doit être conservée), et vérifier
      qu'aucun message `[rtc] ERREUR` ni `Control_1 … remise a` n'apparaît après un réglage.
- [ ] Mesurer la dérive : comparer l'heure de la RTC à une référence, à quelques heures d'intervalle.
- [ ] Vérifier le quartz 32,768 kHz et sa capacité de charge (CL).
- [ ] Vérifier l'alimentation de secours de la RTC (pile ou supercondensateur, tension).

## 4. Tâche en attente

- Dans l'affichage du menu, descendre de 2 pixels la date, l'heure et l'icône de l'alarme.
- Statut : **non commencé ou non confirmé.**

## 5. Commandes utiles

| Action | Commande |
|---|---|
| Compiler | `pio run` |
| Compiler et téléverser | `pio run -t upload` |
| Moniteur série, arrêt automatique après 10 s | `timeout 10 pio device monitor` |
| Port série | `/dev/ttyACM0` |

Si besoin, on peut indiquer le port explicitement : `pio run -t upload --upload-port /dev/ttyACM0` et `timeout 10 pio device monitor -p /dev/ttyACM0`.
