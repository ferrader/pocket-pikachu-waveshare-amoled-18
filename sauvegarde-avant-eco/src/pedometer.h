#pragma once
#include <stdint.h>

namespace pedometer {
void begin();
// Renvoie true si un pas vient d'être détecté (appel non bloquant, à chaque loop)
bool poll();
bool available();
}
