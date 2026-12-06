// @component util
// @purpose   Mechanismus prekladu textu rozhrani: anglicky text je klic, tr() vrati preklad.
// @depends   -
// @thread    gui
//
// Anglictina je zaklad: text v kodu JE klic a tr() vrati preklad aktivniho jazyka (nebo klic,
// kdyz preklad chybi). Knihovna dodava jen mechanismus; tabulku prekladu si pri startu
// zaregistruje aplikace (add / addScoped). Logy se neprekladaji.
//
// Vlakna: registrace (add, addScoped) probiha PRI STARTU z jednoho vlakna, driv nez se zacne
// kreslit. tr() se pak smi volat z libovolneho vlakna (tabulky se uz nemeni).
#pragma once

namespace ithaca::util::i18n {

enum class Lang { En = 0, Cz = 1 };

// Nastavi aktivni jazyk. Vlakno: libovolne (atomicky zapis). Chybu nehlasi.
void setLang(Lang lang) noexcept;

// Vrati aktivni jazyk. Vlakno: libovolne. Chybu nehlasi.
Lang lang() noexcept;

// Klic jazyka pro ulozeni do konfigurace: "en" / "cz". Vlakno: libovolne. Chybu nehlasi.
const char* langKey(Lang lang) noexcept;

// Jazyk podle klice ("cz" i "cs" -> Cz). Vlakno: libovolne. Chyba: neznamy klic nebo nullptr -> En.
Lang langFromKey(const char* key) noexcept;

// Zaregistruje spolecny preklad anglickeho textu. Texty se kopiruji a ziji do konce programu.
// Vlakno: jen pri startu, jedno vlakno. Chyba: nullptr se tise ignoruje.
void add(const char* en, const char* cz);

// Zaregistruje VYCHOZI preklad: zapise ho jen tehdy, kdyz pro `en` jeste zadny spolecny preklad
// neni (texty, ktere vypisuje sama knihovna; preklad aplikace ma vzdy prednost, i kdyz ho
// aplikace zaregistrovala drive). Vlakno: jen pri startu, jedno vlakno. Chyba: nullptr se ignoruje.
void addDefault(const char* en, const char* cz);

// Zaregistruje preklad platny jen v oblasti `scope` (napr. id modulu); tam ma prednost pred
// spolecnym prekladem. Vlakno: jen pri startu, jedno vlakno. Chyba: nullptr se tise ignoruje.
void addScoped(const char* scope, const char* en, const char* cz);

// Preklad anglickeho textu do aktivniho jazyka. Vraceny ukazatel plati do konce programu
// (nebo je to primo `en`). Vlakno: libovolne po dokonceni registrace; nealokuje krome prvniho
// volani s oblasti na danem vlakne. Chyba: chybejici preklad vrati `en`.
const char* tr(const char* en);

// Smaze vsechny registrovane preklady a nastavi anglictinu. JEN PRO TESTY.
// Vlakno: jedno, kdyz nikdo jiny nepreklada. Chybu nehlasi.
void clearForTests();

// Oblast prekladu pro tr() na tomto vlakne po dobu zivota objektu (stranky jednoho modulu).
//   { i18n::Scope scope("sampler"); ui.label(i18n::tr("Gain")); }
class Scope {
public:
    // Zapne oblast `scope` (nullptr = zadna). Retezec musi zit dele nez objekt.
    // Vlakno: libovolne (plati jen pro volajici vlakno). Chybu nehlasi.
    explicit Scope(const char* scope) noexcept;
    // Vrati predchozi oblast. Vlakno: to same jako konstruktor. Chybu nehlasi.
    ~Scope();
    Scope(const Scope&) = delete;
    Scope& operator=(const Scope&) = delete;

private:
    const char* previous_;
};

}  // namespace ithaca::util::i18n
