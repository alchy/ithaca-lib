// @component util
// @purpose   Cteni standardniho vstupu v UTF-8 nezavisle na kodove strance konzole (Windows: ReadConsoleW).
// @depends   -
// @thread    main
//
// Na Windows konzole s kodovou strankou 65001 (SetConsoleCP) vraci pres ReadFile / std::cin pro
// znaky mimo ASCII nulove bajty (conhost Windows 10). Kdyz je stdin konzole, cte se proto po UTF-16
// (ReadConsoleW) a prevadi do UTF-8; roura nebo soubor se ctou beze zmeny (bajty). Jinde nez na
// Windows: read(0) a std::getline(std::cin).
//
//   std::string password;
//   password.reserve(kMax + 2);                          // hesla: bez realokace (zadne kopie na halde)
//   if (!ithaca::util::readInputLine(password, kMax)) ...  // konec vstupu
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace ithaca::util {

// Precte ze stdin az `capacity` bajtu (aspon 4) do `out`; blokuje, dokud neco neprijde. Konzole na
// Windows: co uzivatel napsal (v rezimu bez radkoveho vstupu i jednotlive klavesy a sekvence VT),
// prevedene do UTF-8; znak, ktery se uz nevejde, a polovina paru surrogatu se vrati pristim
// volanim. Vraci pocet bajtu; 0 = konec vstupu nebo chyba. Vnitrni mezipamet se po pouziti nuluje.
// Vlakno: jedno vlakno cte stdin (stav mezi volanimi je spolecny pro proces).
size_t readInput(uint8_t* out, size_t capacity) noexcept;

// Precte ze stdin jeden radek do `line` (bez koncoveho "\n" i "\r\n"; obsah `line` se nahradi).
// Do `line` se zapise nejvyse max_bytes + 1 bajtu (zbytek radku se zahodi), takze s
// line.reserve(max_bytes + 2) se `line` nerealokuje - pro hesla; delsi radek pozna volajici podle
// line.size() > max_bytes. false = konec vstupu nebo chyba (line je prazdna).
// Vlakno: jako readInput.
bool readInputLine(std::string& line, size_t max_bytes) noexcept;

}  // namespace ithaca::util
