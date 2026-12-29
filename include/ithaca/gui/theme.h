// @component gui
// @purpose   Motivy rozhrani: vyber motivu (ThemeId), klice do predvoleb a dotaz svetly / tmavy.
// @depends   -
// @thread    gui
//
// Stranky motiv neznaji - jmenuji jen role barev a pisem (view/style.h) a vrstva gui je prevede
// podle aktualniho motivu. Motiv prepina aplikace (napr. z predvoleb) MEZI snimky.
//
// Motivy jsou prevzate z ithaca-legacy: N1 Nocturno (tmavy, vychozi) a palety podle obrazu
// impresionistu (M1 Lekniny, S1 Port-Marly, M2 Vychod slunce, M3 Vlci maky, M4 Stoh obili).
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace ithaca::gui {

// Motiv rozhrani. Hodnoty se smi jen pridavat na konec (indexy se ukladaji v prepinaci motivu).
// Prvnich sest (N1..M4) jsou umelecke palety ithaca-legacy; nasleduje deset klidnych produkcnich
// motivu (pet tmavych a pet svetlych se stropem jasu 0xEE proti oslneni oci).
enum class ThemeId : uint8_t {
    N1,
    M1,
    S1,
    M2,
    M3,
    M4,
    TerracottaDark,
    TerracottaLight,
    NocturnoDark,
    NocturnoLight,
    NiceDayDark,
    NiceDayLight,
    SlateDark,
    SlateLight,
    AutumnDark,
    AutumnLight,
};

inline constexpr int kThemeCount = 16;
inline constexpr int kCalmThemeCount = 10;

// Deset klidnych produkcnich motivu v kanonickem poradi pro prepinac rozhrani.
inline constexpr std::array<ThemeId, kCalmThemeCount> kCalmThemes = {
    ThemeId::NocturnoDark,
    ThemeId::NocturnoLight,
    ThemeId::TerracottaDark,
    ThemeId::TerracottaLight,
    ThemeId::NiceDayDark,
    ThemeId::NiceDayLight,
    ThemeId::SlateDark,
    ThemeId::SlateLight,
    ThemeId::AutumnDark,
    ThemeId::AutumnLight,
};

// Index v kCalmThemes (0..kCalmThemeCount - 1), nebo -1 pro ostatni (umelecke) motivy.
// Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
constexpr int calmThemeIndex(ThemeId id) noexcept {
    for (int i = 0; i < kCalmThemeCount; ++i) {
        if (kCalmThemes[static_cast<size_t>(i)] == id) return i;
    }
    return -1;
}

// true = motiv patri mezi deset klidnych produkcnich motivu.
// Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
constexpr bool isCalmTheme(ThemeId id) noexcept { return calmThemeIndex(id) >= 0; }

// Lokalizovany nazev motivu pres util::i18n (anglicky klic + vychozi cesky preklad z gui/texts.h).
// Pro klidne motivy vraci preklad ("Nocturno Dark" -> "Nocturno tmavý"), pro N1..M4 themeLabel(id).
// Vlakno: GUI. Chybu nehlasi.
const char* themeDisplayName(ThemeId id);

// Prepne motiv (barvy roli i vzhled ovladacu). Vlakno: GUI, mezi snimky. Chybu nehlasi.
void setTheme(ThemeId id);
// Aktualni motiv. Vlakno: GUI. Chybu nehlasi.
ThemeId currentTheme();
// true = aktualni motiv je tmavy (svetly text). Vlakno: GUI. Chybu nehlasi.
bool isDarkTheme();
// Klic motivu do predvoleb ("n1", "m1" ...). Vraci staticky retezec. Vlakno: libovolne. Chybu nehlasi.
const char* themeKey(ThemeId id);
// Popisek motivu pro prepinac ("N1 - NOCTURNO"). Vraci staticky retezec. Vlakno: libovolne.
// Chybu nehlasi.
const char* themeLabel(ThemeId id);
// Nastavi meritko rozhrani (1 = 100 %): nasobi velikosti pisem roli, ramecku, mezer a widgetu.
// Souradnice stranek (Box) se nemeni - stranka si rozmery nasobi sama pres Ui::scale().
// Hodnota se orizne do 0.5 az 3. Vlakno: GUI, mezi snimky. Chybu nehlasi.
void setUiScale(float scale);
// Aktualni meritko rozhrani. Vlakno: GUI. Chybu nehlasi.
float uiScale();
// Motiv podle klice z predvoleb. Vlakno: libovolne. Chybu nehlasi (neznamy klic = N1).
ThemeId themeFromKey(const std::string& key);

}  // namespace ithaca::gui
