// @component io
// @purpose   Vrstvena konfigurace: vychozi hodnoty -> uzivatelsky soubor -> prepsani z prostredi a prikazove radky.
// @depends   core
// @thread    worker
//
// Konfigurace je to, co nema byt zadratovane v kodu a nemeni se praci v aplikaci (kde je
// knihovna bank, kde lezi modely). Hodnota klice se hleda ve vrstvach od nejsilnejsi:
//
//   1. prepsani     prikazova radka "--klic=hodnota", promenna prostredi <PREFIX>_<KLIC>, setOverride()
//   2. uzivatel     plochy JSON ve slozce konfigurace, napr. <config_dir>/ithaca-editor.json
//   3. vychozi      soubor dodany s aplikaci a / nebo setDefault() v kodu
//
// Soubory jsou plochy JSON (io/flat_json.h): klic -> skalar, hierarchie teckou v klici.
// Chybejici klic = hodnota z nizsi vrstvy; chybejici uzivatelsky soubor neni chyba. Zapisuje se
// JEN uzivatelska vrstva (setUser). Vychazi z ithaca-legacy lib/util/app_config (tam jedina
// hodnota bank_dir se souborem config.json; tady obecne pro libovolne klice).
//
// Jmeno promenne prostredi: PREFIX + "_" + klic velkymi pismeny, kazdy jiny znak nez pismeno a
// cislice je '_':  prefix "ITHACA_EDITOR", klic "bank_dir" -> ITHACA_EDITOR_BANK_DIR.
// Z prostredi a z prikazove radky se berou jen ZNAME klice (ty, ktere ma nektera vrstva) -
// proto se vychozi hodnoty nastavuji jako prvni.
//
// Vsechny metody: jedno vlakno na objekt (typicky start aplikace), mimo audio a GUI tam, kde
// se cte nebo pise soubor.
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/io/vfs.h>

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace ithaca::io {

// Ze ktere vrstvy hodnota pochazi.
enum class ConfigLayer : uint8_t { None, Default, User, Override };

// Jmeno vrstvy pro vypisy: "none", "default", "user", "override". Vlakno: libovolne, RT-SAFE.
const char* configLayerName(ConfigLayer layer) noexcept;

// Jmeno promenne prostredi pro klic (viz uvod). Vlakno: libovolne mimo RT. Chybu nehlasi.
std::string configEnvName(const std::string& prefix, const std::string& key);

class LayeredConfig {
public:
    // -- vychozi vrstva ------------------------------------------------------------------------
    // Nastavi vychozi hodnotu v kodu. Chybu nehlasi.
    void setDefault(const std::string& key, const std::string& value);
    // Nacte vychozi hodnoty ze souboru dodaneho s aplikaci (prida k uz nastavenym, soubor ma prednost).
    // Chyby: NotFound (soubor neni), InvalidArgument (nad 64 MiB), Io.
    Status loadDefaults(Vfs& vfs, const std::string& path);

    // -- uzivatelska vrstva --------------------------------------------------------------------
    // Nacte uzivatelsky soubor a zapamatuje si ho pro setUser(). Chybejici soubor NENI chyba
    // (vrstva je prazdna). `vfs` musi prezit tento objekt. Chyby: InvalidArgument (prazdna
    // cesta, soubor nad 64 MiB), Io.
    Status loadUser(Vfs& vfs, const std::string& path);
    // Nastavi hodnotu v uzivatelske vrstve a soubor atomicky prepise (vsechny uzivatelske klice).
    // Pri chybe zapisu zustane soubor i vrstva v pameti beze zmeny.
    // Chyby: InvalidArgument (nebyl volan loadUser, prazdny klic), Io.
    Status setUser(const std::string& key, const std::string& value);

    // -- prepsani -------------------------------------------------------------------------------
    // Nastavi prepsani primo (nejsilnejsi vrstva; do souboru se nezapisuje). Chybu nehlasi.
    void setOverride(const std::string& key, const std::string& value);
    // Pro kazdy znamy klic precte promennou prostredi <prefix>_<KLIC>; neprazdna hodnota se
    // stane prepsanim. Vraci pocet prepsanych klicu. Prazdny prefix = nic. Chybu nehlasi.
    size_t applyEnvironment(const std::string& prefix);
    // Projde argumenty tvaru "--klic=hodnota"; znamy klic se stane prepsanim (pomlcka v argumentu
    // odpovida i podtrzitku v klici: "--bank-dir=x" nastavi "bank_dir"). Ostatni argumenty se
    // ignoruji. Vraci pocet prepsanych klicu. Chybu nehlasi.
    size_t applyArguments(const std::vector<std::string>& args);

    // Vse najednou: vychozi soubor (prazdna cesta = zadny), uzivatelsky soubor (prazdna cesta =
    // zadny), prostredi. Prikazovou radku prida volajici pres applyArguments().
    // Chyby: jako loadDefaults a loadUser.
    Status load(Vfs& vfs, const std::string& default_file, const std::string& user_file, const std::string& env_prefix);

    // -- cteni ----------------------------------------------------------------------------------
    // Ma klic hodnotu v nektere vrstve? Chybu nehlasi.
    bool has(const std::string& key) const { return layerOf(key) != ConfigLayer::None; }
    // Nejsilnejsi vrstva, ktera klic ma. Chybu nehlasi.
    ConfigLayer layerOf(const std::string& key) const;
    // Hodnota jako retezec; `fallback`, kdyz klic nema zadna vrstva. Chybu nehlasi.
    std::string getString(const std::string& key, const std::string& fallback = {}) const;
    // Hodnota jako cele cislo; `fallback`, kdyz klic chybi nebo to neni cele cislo. Chybu nehlasi.
    int64_t getInt(const std::string& key, int64_t fallback) const;
    // Hodnota jako desetinne cislo (desetinna tecka bez ohledu na jazyk systemu); `fallback`,
    // kdyz klic chybi nebo to neni cislo. Chybu nehlasi.
    double getNumber(const std::string& key, double fallback) const;
    // Hodnota jako bool ("true" / "1" = true, "false" / "0" = false); jinak `fallback`. Chybu nehlasi.
    bool getBool(const std::string& key, bool fallback) const;
    // Vsechny zname klice, serazene. Chybu nehlasi.
    std::vector<std::string> keys() const;

private:
    using Layer = std::map<std::string, std::string>;

    // Hodnota klice z nejsilnejsi vrstvy; nullptr = klic nikde neni.
    const std::string* find(const std::string& key) const;

    Layer       defaults_;
    Layer       user_;
    Layer       overrides_;
    Vfs*        user_vfs_ = nullptr;   // nastavi loadUser()
    std::string user_path_;
};

}  // namespace ithaca::io
