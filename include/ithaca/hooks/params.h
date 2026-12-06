// @component hooks
// @purpose   Parametry podle staleho id (IParamSet): popis, cteni, okamzity zapis, vychozi hodnota, vypinac skupiny.
// @depends   -
// @thread    gui
//
// IParamSet je jedina cesta, kterou GUI meni cisla v enginu, efektu nebo sluzbe. Z popisu parametru
// umi knihovna sama vykreslit panel (view::Ui::paramPanel). Hodnota je vzdy float; druh (ParamKind)
// rika, jak ji ukazat.
//
// Stale id ("master.gain") slouzi konfiguraci, presetum a automatizaci. Stranka si index parametru
// zjisti JEDNOU (indexOf) a dal pracuje s indexem - zadne hledani retezce kazdy snimek.
#pragma once

#include <cstdint>

namespace ithaca::hooks {

// Druh hodnoty parametru.
enum class ParamKind : uint8_t {
    Float,    // spojita hodnota
    Int,      // cele cislo (zaokrouhluje se)
    Toggle,   // 0 / 1
    Choice,   // vyber z nekolika hodnot: min .. max (cela cisla); jmena dava valueName()
};

// Priznaky parametru (ParamInfo::flags).
inline constexpr uint32_t kParamReadOnly = 1u << 0;   // jen pro cteni (ukazatel)
inline constexpr uint32_t kParamLog      = 1u << 1;   // logaritmicka stupnice (kmitocet, cas)
inline constexpr uint32_t kParamHidden   = 1u << 2;   // jen v konfiguraci, na panelu se neukazuje
inline constexpr uint32_t kParamSetup    = 1u << 3;   // cte se pri startu enginu; meni se jen pred startem
inline constexpr uint32_t kParamNextNote = 1u << 4;   // projevi se az od dalsi noty

// Popis jednoho parametru. Retezce jsou staticke (ziji po celou dobu zivota sady).
struct ParamInfo {
    const char* id = "";                 // staly klic ("master.gain")
    const char* label = "";              // popisek anglicky ("GAIN"); GUI prelozi
    ParamKind   kind = ParamKind::Float;
    float       min = 0.f;
    float       max = 1.f;
    const char* format = "%.2f";         // format hodnoty ("%.1f dB")
    uint32_t    flags = 0;               // kParam*
    const char* group = "";              // skupina na panelu ("TINE"); "" = bez skupiny
};

// Sada parametru jednoho objektu (engine, efekt, sluzba).
class IParamSet {
public:
    virtual ~IParamSet() = default;

    // Pocet parametru. Vlakno: GUI. Chybu nehlasi.
    virtual int count() const = 0;
    // Popis parametru `index` (0 .. count()-1). Vlakno: GUI. Chyba: index mimo rozsah je chyba
    // volajiciho; implementace vrati prazdny popis.
    virtual ParamInfo info(int index) const = 0;
    // Index parametru podle staleho id; -1 = nezname id. Stranka si index zapamatuje.
    // Vlakno: GUI. Chybu hlasi hodnotou -1.
    virtual int indexOf(const char* id) const = 0;
    // Aktualni hodnota (cteni atomiky). Vlakno: GUI, kazdy snimek; neblokuje. Chybu nehlasi.
    virtual float get(int index) const = 0;
    // Nastavi hodnotu HNED (zapis atomiky, orez do min..max) - okamzita cesta, ne az pristi snimek.
    // Vraci false, kdyz parametr nejde menit (read-only, index mimo rozsah). Vlakno: GUI; neblokuje.
    virtual bool set(int index, float value) = 0;
    // Vychozi hodnota. Smi se menit za behu (napr. podle nacteneho nastroje), proto neni v ParamInfo.
    // Vlakno: GUI. Chybu nehlasi.
    virtual float defaultOf(int index) const = 0;
    // Jmeno hodnoty u druhu Choice (value = min .. max); nullptr = bez jmen (GUI ukaze cislo).
    // Vlakno: GUI. Chybu nehlasi.
    virtual const char* valueName(int /*index*/, int /*value*/) const { return nullptr; }

    // -- volitelny vypinac cele skupiny (efekt zapnut / vypnut) --
    // true = sada ma vypinac. Vlakno: GUI. Chybu nehlasi.
    virtual bool hasEnable() const { return false; }
    // Stav vypinace. Vlakno: GUI. Chybu nehlasi.
    virtual bool enabled() const { return true; }
    // Prepne vypinac HNED (okamzita cesta). Vlakno: GUI; neblokuje. Chybu nehlasi.
    virtual void setEnabled(bool /*on*/) {}
};

// Vrati vsechny menitelne parametry sady na vychozi hodnoty (defaultOf).
// Vlakno: GUI. Chybu nehlasi (read-only parametry preskoci).
inline void resetToDefaults(IParamSet& params) {
    const int count = params.count();
    for (int i = 0; i < count; ++i) {
        if (params.info(i).flags & kParamReadOnly) continue;
        params.set(i, params.defaultOf(i));
    }
}

}  // namespace ithaca::hooks
