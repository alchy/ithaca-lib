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
    // Hodnota jako retezec / cele cislo / desetinne cislo / bool; `fallback` pri chybejicim nebo
    // vadnem klici. Vlakno: libovolne mimo RT. Chybu nehlasi.
    std::string str(const std::string& key, const std::string& fallback = {}) const;
    int         i(const std::string& key, int fallback) const;
    float       f(const std::string& key, float fallback) const;
    bool        b(const std::string& key, bool fallback) const;
    // Vsechny dvojice klic -> syrova hodnota. Vlakno: libovolne. Chybu nehlasi.
    const std::map<std::string, std::string>& all() const { return values_; }

private:
    std::map<std::string, std::string> values_;
};

// Zapisovac plocheho JSON v poradi pridani.
class FlatJsonWriter {
public:
    // Prida dvojici. Vlakno: jedno vlakno na objekt, mimo RT. Chybu nehlasi.
    void str(const std::string& key, const std::string& value);
    void num(const std::string& key, double value);
    void i(const std::string& key, int64_t value);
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
