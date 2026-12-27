// @component util
// @purpose   Cteni standardniho vstupu v UTF-8 nezavisle na kodove strance konzole (Windows: ReadConsoleW).
// @depends   -
// @thread    any (stdin cte naraz jedno vlakno; funkce se vzajemne vylucuji)
//
// Na Windows konzole s kodovou strankou 65001 (SetConsoleCP) vraci pres ReadFile / std::cin pro
// znaky mimo ASCII nulove bajty (conhost Windows 10). Kdyz je stdin konzole, cte se proto po UTF-16
// (ReadConsoleW) a prevadi do UTF-8; roura nebo soubor se ctou beze zmeny (bajty). Jinde nez na
// Windows: read(0) a std::cin.
//
//   std::string password;
//   password.reserve(kMax + 2);                            // heslo: bez realokace (zadne kopie na halde)
//   if (!ithaca::util::readInputLine(password, kMax)) ...  // konec vstupu
//   if (password.size() > kMax) ...                        // prilis dlouhe
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace ithaca::util {

// Precte ze stdin az `capacity` bajtu (aspon 4) do `out`; blokuje, dokud neco neprijde. Konzole na
// Windows: co uzivatel napsal (v rezimu bez radkoveho vstupu i jednotlive klavesy a sekvence VT),
// prevedene do UTF-8; znak, ktery se uz nevejde, a polovina paru surrogatu se vrati pristim
// volanim. Vraci pocet bajtu; 0 = konec vstupu nebo chyba (nerozlisuji se). Vnitrni mezipamet se
// po pouziti nuluje.
size_t readInput(uint8_t* out, size_t capacity) noexcept;

// Precte ze stdin jeden radek do `line` (obsah se nahradi), bez konce radku ("\n", "\r\n"; z konzole
// Windows i samotne "\r"). Do `line` se zapise nejvys max_bytes + 1 bajtu (zbytek radku se zahodi),
// takze s line.reserve(max_bytes + 2) se `line` nerealokuje; delsi radek pozna volajici podle
// line.size() > max_bytes (z konzole Windows i radek, ktery conhost oriznul na delku bufferu, 16382
// znaku - pro max_bytes pod 49152). Z roury a souboru plati i posledni radek bez konce radku (jako
// std::getline); z konzole Windows je selhani cteni uprostred radku false a Ctrl+Z na zacatku radku
// konec vstupu. false = konec vstupu nebo chyba (line je prazdna a vynulovana). Z roury a souboru
// se cte pres std::cin (cte dopredu, jeho mezipamet se nenuluje): tam readInputLine a readInput
// nemichat - bajty nactene do std::cin by readInput nevidel. Konzole a terminal: michat lze.
bool readInputLine(std::string& line, size_t max_bytes) noexcept;

// true = readInput ma data bez dalsiho cteni systemu: Windows konzole - bajty z posledniho
// ReadConsoleW, ktere si volajici jeste nevzal, nebo nesparovany horni surrogat. Takova data
// handle konzole uz nesignalizuje: kdo pred readInput ceka na handle (WaitForMultipleObjects),
// ma pri true cekani preskocit. Jine systemy a roura: vzdy false (cte se primo). Bere zamek cteni:
// volat z vlakna, ktere cte (jinde ceka za probihajicim readInput). Samotny horni surrogat = true;
// readInput pak ceka na jeho dvojici (obvykle uz v konzoli od tehoz stisku).
bool inputBuffered() noexcept;

}  // namespace ithaca::util
