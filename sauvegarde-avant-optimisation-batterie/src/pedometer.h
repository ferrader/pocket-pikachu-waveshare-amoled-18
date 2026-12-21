#pragma once
#include <stdint.h>

namespace pedometer {
void begin();
// Renvoie true si un pas vient d'être détecté (appel non bloquant, à chaque loop)
bool poll();
bool available();
// V8 : millisecondes avant le prochain échantillon IMU (0 = dû maintenant ; IMU absente :
// UINT32_MAX). Sert à dimensionner le light sleep sans changer la cadence de 100 Hz.
uint32_t msUntilNextSample();
}
