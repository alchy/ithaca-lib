// @component util
// @purpose   Jediny prevod mezi cestou v UTF-8 (std::string) a std::filesystem::path.
// @depends   -
// @thread    any
//
// Cesty jsou v cele knihovne i v aplikacich retezce UTF-8 (std::string). Prevod na
// std::filesystem::path a zpet jde VZDY pres tyto dve funkce - na Windows tak nezavisi na
// kodove strance procesu (path::string() tam u znaku mimo kodovou stranku vyhodi vyjimku).
// Spustitelne programy navic nesou manifest "activeCodePage UTF-8", takze i fopen, argv a
// getenv pracuji v UTF-8; processIsUtf8() overi, ze manifest plati.
#pragma once

#include <filesystem>
#include <string>
#include <string_view>

namespace ithaca::util {

// Prevede retezec UTF-8 na cestu. Vlakno: libovolne mimo RT (alokuje). Chybu nehlasi.
inline std::filesystem::path u8path(std::string_view utf8) {
    return std::filesystem::path(std::u8string(utf8.begin(), utf8.end()));
}

// Prevede cestu na retezec UTF-8. Vlakno: libovolne mimo RT (alokuje). Chybu nehlasi.
inline std::string u8str(const std::filesystem::path& path) {
    const std::u8string text = path.u8string();
    return std::string(text.begin(), text.end());
}

// Jsou uzke retezce procesu v UTF-8? Na Windows: aktivni kodova stranka je 65001 (manifest);
// jinde vzdy true. Vlakno: libovolne. Chybu nehlasi.
bool processIsUtf8() noexcept;

// Kontrola na zacatku programu (prvni krok kompozicniho korene, pred logem i zpracovanim argumentu).
// Je to processIsUtf8() s hlaskou: true = proces je v UTF-8. Jinak vypise na stderr anglickou hlasku
// "<program>: the process code page is not UTF-8 (...)" (chybi manifest programu, nebo Windows starsi
// nez 10 verze 1903) a s gui=true ji na Windows ukaze i v okne MessageBoxW (graficky program spusteny
// z Pruzkumniku stderr nema). program = jmeno spustitelneho souboru v ASCII (napr. "moje-cli").
// Volajici pak skonci kodem 2. Jen zjistit stav bez hlasky: processIsUtf8().
// Manifest (activeCodePage UTF-8) pridava sestaveni ke kazdemu spustitelnemu programu.
// Vlakno: hlavni, na zacatku programu. Jinde nez na Windows vzdy true a nic nevypisuje.
//
//   int main(int argc, char** argv) {
//       if (!ithaca::util::requireProcessUtf8("moje-cli", false)) return 2;   // GUI program: true
//       const ithaca::util::ConsoleUtf8 console;                             // jen konzolove programy
//       ...
//   }
bool requireProcessUtf8(std::string_view program, bool gui) noexcept;

// Konzole procesu v UTF-8 po dobu zivota objektu (Windows: SetConsoleCP a SetConsoleOutputCP na
// CP_UTF8, destruktor vrati puvodni stranky). Manifest kodovou stranku konzole nemeni: bez toho by
// text psany do konzole (napr. heslo s diakritikou) mel jine bajty nez v GUI. Bez konzole a jinde
// nez na Windows nic nedela (konzole pripojena az pozdeji se neprepne). Vytvari se hned po
// requireProcessUtf8. Konzole je sdilena s rodicovskym shellem: pri exit() nebo Ctrl+C se destruktor
// nezavola a stranky zustanou v UTF-8. Vlakno: hlavni; jeden objekt na program (v main) - vnorene objekty by vracely
// stranky v opacnem poradi, nez vznikly.
class ConsoleUtf8 {
public:
    ConsoleUtf8() noexcept;
    ~ConsoleUtf8();
    ConsoleUtf8(const ConsoleUtf8&) = delete;
    ConsoleUtf8& operator=(const ConsoleUtf8&) = delete;

private:
    [[maybe_unused]] unsigned int input_ = 0;    // puvodni stranka vstupu (0 = nemenilo se; jen Windows)
    [[maybe_unused]] unsigned int output_ = 0;   // puvodni stranka vystupu (0 = nemenilo se; jen Windows)
};

}  // namespace ithaca::util
