// @component hooks
// @purpose   Typovane prikazy z GUI dovnitr sluzby za behu (ICommandQueue) - okamzita cesta.
// @depends   -
// @thread    gui
//
// Tri pravidla pro prikazy (docs/api/hooks.md):
//   1. OKAMZITA CESTA: co je bezpecne udelat hned, udela se hned na vlakne GUI - nota (bezzamkova
//      fronta), nastaveni parametru (zapis atomiky), prikaz sluzbe (post do schranky). Zadne cekani
//      na dalsi snimek.
//   2. ODLOZENA CESTA jen pro zmeny struktury (slozeni FX retezu): fasada aplikace je provede na
//      zacatku dalsiho snimku, nikdy uprostred kresleni.
//   3. VELKA DATA vlastnictvim: prikaz nese std::shared_ptr<const T> na nemenna data, nikdy holy
//      ukazatel ani kopii.
// Typ Command si definuje aplikace (struct nebo std::variant); knihovna ho nezna.
#pragma once

#include <cstdint>

namespace ithaca::hooks {

// Fronta prikazu dovnitr sluzby.
template <class Command>
class ICommandQueue {
public:
    virtual ~ICommandQueue() = default;

    // Odesle prikaz HNED (ulozi ho do schranky sluzby) a vrati jeho poradove cislo (1, 2, 3 ...).
    // Sluzba cislo posledniho zapracovaneho prikazu hlasi v ServiceStatus::applied_command, takze
    // stranka pozna, zda stav uz jeji prikaz odrazi.
    // Vlakno: GUI (nebo jine podle implementace); NEBLOKUJE. Chybu nehlasi (0 = prikaz zahozen).
    virtual uint64_t post(Command command) = 0;
};

}  // namespace ithaca::hooks
