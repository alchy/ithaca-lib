// @component gui
// @purpose   Ceske preklady textu, ktere vypisuje sama knihovna (seznam uloh, odznak uloh, ovladani sluzby, prohlizec slozek, stavy uloh a sluzeb).
// @depends   -
// @thread    gui
//
// Knihovna texty jen vypisuje pres util::i18n; tabulku prekladu ma aplikace. Aby okno nebylo napul
// anglicky, knihovna sve vlastni texty zaregistruje jako VYCHOZI preklady (i18n::addDefault):
// preklad, ktery aplikace zaregistrovala sama (pred i po), ma vzdy prednost.
#pragma once

namespace ithaca::gui {

// Zaregistruje vychozi ceske preklady textu knihovny. AppHost::open ji vola sam; aplikace ji
// nemusi volat. Opakovane volani nic nezmeni. Vlakno: jen pri startu, jedno vlakno. Chybu nehlasi.
void addLibraryTranslations();

// Anglicke klice textu, ktere knihovna vypisuje (pro kontrolu uplnosti tabulek aplikaci a testy).
// Konci nullptr. Vlakno: libovolne. Chybu nehlasi.
const char* const* libraryTextKeys();

}  // namespace ithaca::gui
