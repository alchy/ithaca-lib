// @component gui
// @purpose   Tabulka vychozich ceskych prekladu textu knihovny (viz gui/texts.h).
// @depends   util
// @thread    gui
#include <ithaca/gui/texts.h>

#include <ithaca/util/i18n.h>

#include <cstddef>

namespace ithaca::gui {

namespace {

// Dvojice anglicky klic -> cesky text. Klice musi presne odpovidat textum v kodu knihovny
// (view/ui.h, hooks/jobs.h, hooks/service.h, src/gui/*.cpp).
struct TextPair {
    const char* en;
    const char* cz;
};

const TextPair kTexts[] = {
    // seznam uloh a odznak (view::Ui::jobList, jobBadge)
    {"No jobs", "Žádné úlohy"},
    {"Cancel", "Zrušit"},
    {"Dismiss", "Odklidit"},
    {"Log", "Log"},
    {"%d running", "běží %d"},
    {"%d running, %d queued", "běží %d, čeká %d"},
    {"%s is running", "Běží %s"},
    // stavy uloh (hooks::jobStateName)
    {"Queued", "Čeká"},
    {"Running", "Běží"},
    {"Cancelling", "Ruší se"},
    {"Succeeded", "Hotovo"},
    {"Failed", "Chyba"},
    {"Cancelled", "Zrušeno"},
    {"Unknown", "Neznámý"},
    // ovladani sluzby (view::Ui::serviceControls, hooks::servicePhaseName)
    {"Start", "Spustit"},
    {"Pause", "Pozastavit"},
    {"Resume", "Pokračovat"},
    {"Stop", "Zastavit"},
    {"Paused", "Pozastaveno"},
    {"Stopped", "Zastaveno"},
    {"Waiting", "Čeká"},
    // panel parametru, prohlizec slozek
    {"ENABLED", "ZAPNUTO"},
    {"Empty folder", "Prázdná složka"},
    {"Choose", "Vybrat"},
    // klidne produkcni motivy (gui/theme.h)
    {"Nocturno Dark", "Nocturno tmavý"},
    {"Nocturno Light", "Nocturno světlý"},
    {"Terracotta Dark", "Terakota tmavý"},
    {"Terracotta Light", "Terakota světlý"},
    {"Nice Day Dark", "Krásný den tmavý"},
    {"Nice Day Light", "Krásný den světlý"},
    {"Slate Dark", "Břidlice tmavý"},
    {"Slate Light", "Břidlice světlý"},
    {"Autumn Dark", "Podzim tmavý"},
    {"Autumn Light", "Podzim světlý"},
};

}  // namespace

void addLibraryTranslations() {
    for (const TextPair& pair : kTexts) util::i18n::addDefault(pair.en, pair.cz);
}

const char* const* libraryTextKeys() {
    static const char* keys[sizeof kTexts / sizeof kTexts[0] + 1] = {};
    if (keys[0] == nullptr) {
        for (std::size_t i = 0; i < sizeof kTexts / sizeof kTexts[0]; ++i) keys[i] = kTexts[i].en;
    }
    return keys;
}

}  // namespace ithaca::gui
