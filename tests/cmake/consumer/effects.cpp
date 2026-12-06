// @component cmake-tests
// @purpose   Efekty ciziho projektu: vsechny prihlasovaci funkce v jedne knihovne.
// @depends   -
// @thread    any
#include "consumer.h"

namespace consumer::effects {

// Prihlasi efekt chorus. Vlakno: libovolne. Chybu nehlasi.
void install_chorus(Registrar& registrar) { registrar.names.push_back("chorus"); }
// Prihlasi efekt reverb. Vlakno: libovolne. Chybu nehlasi.
void install_reverb(Registrar& registrar) { registrar.names.push_back("reverb"); }

}  // namespace consumer::effects
