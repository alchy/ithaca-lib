// @component cmake-tests
// @purpose   Modul "piano" ciziho projektu: prihlasovaci funkce ve vlastni knihovne.
// @depends   -
// @thread    any
#include "consumer.h"

namespace consumer::plugins {

// Prihlasi modul piano. Vlakno: libovolne. Chybu nehlasi.
void install_piano(Registrar& registrar) { registrar.names.push_back("piano"); }

}  // namespace consumer::plugins
