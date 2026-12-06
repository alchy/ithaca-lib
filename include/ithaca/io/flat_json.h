// @component io
// @purpose   Plochy JSON (objekt klic -> skalar) s tolerantnim ctenim pro soubory nastaveni aplikaci.
// @depends   core
// @thread    worker
//
// Pro soubory, ktere uzivatel upravuje rucne (state.json prehravace, nastaveni editoru). Cteni
// je zamerne TOLERANTNI: jedna poskozena hodnota (napr. "gain": abc) nesmi zahodit zbytek
// nastaveni - proto ne io::parseJson, ktery odmitne cely soubor. Hierarchie se vyjadruje teckou
// v klici ("dsp.AGC.target_rms", "recent.0"). Prevzato z ithaca-legacy lib/app/flat_json.
//
// Zapis: klice v poradi pridani, retezce s plnym escapovanim, atomicky pres Vfs.
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/io/vfs.h>

#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace ithaca::io {

// Nacteny soubor: klic -> syrova hodnota (retezec s vyresenymi escapy; cislo a bool jako text).
// Cteci metody vraceji vychozi hodnotu pri chybejicim i vadnem klici - nikdy chybu.
class FlatJson {
public:
    // Rozebere text; co nejde precist, preskoci. Vlakno: libovolne mimo RT. Chybu nehlasi.
    static FlatJson parse(const std::string& text);
    // Nacte soubor. Vlakno: libovolne mimo audio a GUI. Chyby: NotFound, InvalidArgument
    // (soubor nad 64 MiB), Io. Vadny obsah chyba neni (vysledek je jen chudsi).
    static Result<FlatJson> load(Vfs& vfs, const std::string& path);

    // Je klic v souboru? Vlakno: libovolne. Chybu nehlasi.
    bool has(const std::string& key) const { return values_.count(key) != 0; }
    // Hodnota jako retezec; `fallback`, kdyz klic chybi. Vlakno: libovolne mimo RT. Chybu nehlasi.
    std::string str(const std::string& key, const std::string& fallback = {}) const;
    // Hodnota jako cele cislo; `fallback`, kdyz klic chybi, neni to cislo nebo se nevejde do int.
    // Vlakno: libovolne. Chybu nehlasi.
    int i(const std::string& key, int fallback) const;
    // Hodnota jako desetinne cislo; `fallback`, kdyz klic chybi nebo to neni cislo.
    // Vlakno: libovolne. Chybu nehlasi.
    float f(const std::string& key, float fallback) const;
    // Hodnota jako bool ("true" nebo "1" = true, jina hodnota = false); `fallback`, kdyz klic chybi.
    // Vlakno: libovolne. Chybu nehlasi.
    bool b(const std::string& key, bool fallback) const;
    // Vsechny dvojice klic -> syrova hodnota. Vlakno: libovolne. Chybu nehlasi.
    const std::map<std::string, std::string>& all() const { return values_; }

private:
    std::map<std::string, std::string> values_;
};

// Zapisovac plocheho JSON v poradi pridani.
class FlatJsonWriter {
public:
    // Prida retezec (zapise se s escapovanim). Vlakno: jedno vlakno na objekt, mimo RT. Chybu nehlasi.
    void str(const std::string& key, const std::string& value);
    // Prida desetinne cislo (desetinna tecka bez ohledu na jazyk systemu). Vlakno: jako str(). Chybu nehlasi.
    void num(const std::string& key, double value);
    // Prida cele cislo. Vlakno: jako str(). Chybu nehlasi.
    void i(const std::string& key, int64_t value);
    // Prida bool jako true / false. Vlakno: jako str(). Chybu nehlasi.
    void b(const std::string& key, bool value);
    // Cely text souboru (bez visici carky). Vlakno: libovolne mimo RT. Chybu nehlasi.
    std::string text() const;
    // Atomicky zapis pres Vfs; pri chybe zustane puvodni soubor. Vlakno: libovolne mimo audio a GUI.
    // Chyba: Io.
    Status save(Vfs& vfs, const std::string& path) const;

private:
    std::vector<std::pair<std::string, std::string>> items_;   // klic -> hotovy literal JSON
};

// Retezec jako literal JSON vcetne uvozovek (ridici znaky jako \uXXXX, UTF-8 beze zmeny).
// Vlakno: libovolne mimo RT. Chybu nehlasi.
std::string jsonQuote(const std::string& text);

}  // namespace ithaca::io
