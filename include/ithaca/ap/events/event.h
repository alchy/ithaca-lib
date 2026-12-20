// @component ap_events
// @purpose   Deterministicky log udalosti protokolu ap: katalog, koder zpravy {"event":...} a zapis do ithaca::log; tentyz koder pro katalog aplikace (EventCatalog).
// @depends   core, log
// @thread    any
//
// Vsechno, co protokol loguje, je udalost z katalogu docs/protocols/ap-log-events.md. Udalost
// ma pevne jmeno, uroven, kanal a pole v pevnem poradi; stejna udalost da vzdy stejnou zpravu
// (kompaktni JSON, zadny volny text). Koder je jeden pro klienta i relay, C++ i Python.
//
// Katalog v C++ (EventId v event_id.h a tabulka v src/ap/events/event_catalog_table.inc) se
// negeneruje rucne: vyrabi ho tools/ap/generate_event_catalog.py z log-events.json.
//
// Hodnoty poli se predavaji v poradi katalogu. Typ hodnoty musi sedet s typem pole:
//   text                    Field::text      (delsi nez 64 znaku Unicode se zkrati)
//   integer, seconds        Field::integer
//   boolean                 Field::boolean
//   id16, id32, fingerprint Field::bytes     (16 / 32 / 32 bajtu; prazdne = nezname -> "")
//   vycet                   Field::text      (jen hodnota z vyctu katalogu)
// Nikdy sem nepatri tajemstvi, hesla, kody, tokeny ani klice (jen otisky); e-mail jen zkracene
// (emailHint).
//
// Vlakno: libovolne mimo RT (alokace; zapis do loggeru zamyka). Udalosti jednoho spojeni pise
// jedno vlakno (poradi zaznamu = poradi kroku protokolu).
#pragma once

#include <ithaca/ap/events/event_id.h>
#include <ithaca/core/result.h>
#include <ithaca/log/log.h>

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <string>
#include <string_view>

namespace ithaca::ap::events {

// Typ pole v katalogu.
enum class FieldType : uint8_t { Text, Integer, Boolean, Seconds, Id16, Id32, Fingerprint, Enum };

// Nejvetsi delka textoveho pole ve znacich Unicode; delsi text se pred zapisem zkrati.
inline constexpr size_t kEventTextMaxCodePoints = 64;

// Popis jednoho pole udalosti (ukazatele miri do staticke tabulky katalogu).
struct FieldInfo {
    const char*        name = "";
    FieldType          type = FieldType::Text;
    const char*        enum_name = "";         // jmeno vyctu; prazdne, kdyz pole neni vycet
    const char* const* enum_values = nullptr;  // hodnoty vyctu
    size_t             enum_value_count = 0;
};

// Popis udalosti z katalogu.
struct EventInfo {
    EventId       id = EventId{};
    const char*   name = "";                      // napr. "relay_handshake_started"
    log::Severity severity = log::Severity::Info;
    const char*   channel = "";                   // napr. "ap.secure"
    size_t        field_count = 0;
};

// Udalost podle id, nebo nullptr pro hodnotu mimo katalog. Vlakno: libovolne, RT-SAFE.
const EventInfo* eventInfo(EventId id) noexcept;
// Udalost podle jmena z katalogu, nebo nullptr. Vlakno: libovolne, RT-SAFE.
const EventInfo* findEvent(std::string_view name) noexcept;
// Pole udalosti podle poradi (od 0). Chyba: InvalidArgument (udalost nebo index mimo katalog).
Result<FieldInfo> eventField(EventId id, size_t index);

// Hodnota jednoho pole udalosti.
class Field {
public:
    enum class Kind : uint8_t { Text, Integer, Boolean, Bytes };

    static Field text(std::string_view value);
    static Field integer(uint64_t value);
    static Field boolean(bool value);
    // Id nebo otisk jako bajty; do zpravy jde jako hex velkymi pismeny. Prazdne = nezname.
    static Field bytes(std::span<const uint8_t> value);

    Kind               kind() const noexcept { return kind_; }
    const std::string& textValue() const noexcept { return text_; }   // u Bytes surove bajty
    uint64_t           integerValue() const noexcept { return number_; }
    bool               booleanValue() const noexcept { return number_ != 0; }

private:
    Kind        kind_ = Kind::Text;
    std::string text_;
    uint64_t    number_ = 0;
};

// Slozi zpravu udalosti: {"event":"<jmeno>",<pole v poradi katalogu>} podle pravidel serializace
// katalogu (kap. 2). Chyba: InvalidArgument (udalost mimo katalog, jiny pocet poli, typ hodnoty
// nesedi s katalogem, hodnota mimo vycet, id / otisk spatne delky, text neni platne UTF-8).
Result<std::string> encodeEvent(EventId id, std::span<const Field> fields);
Result<std::string> encodeEvent(EventId id, std::initializer_list<Field> fields);

// Slozi zpravu a zapise ji do loggeru na kanal a uroven z katalogu cestou bez orezu
// (Logger::logFull). Pri chybe se nic nezapise. Chyby jako encodeEvent.
Status writeEvent(log::Logger& logger, EventId id, std::span<const Field> fields);
Status writeEvent(log::Logger& logger, EventId id, std::initializer_list<Field> fields);

// Udalost mimo katalog protokolu: katalog aplikace nad knihovnou (napr. udalosti jejiho SSH).
// Zprava, typy poli, vycty a zapis do loggeru maji stejna pravidla jako udalosti katalogu; nazev,
// uroven, kanal a pole dava aplikace (staticka tabulka, ukazatele musi zit, dokud se pise).
// Kanal ma byt jmenny prostor aplikace (ne "ap.*").
struct EventSpec {
    const char*      name = "";
    log::Severity    severity = log::Severity::Info;
    const char*      channel = "";
    const FieldInfo* fields = nullptr;
    size_t           field_count = 0;
};

// Jako encodeEvent / writeEvent pro udalost katalogu. Chyby stejne (InvalidArgument).
Result<std::string> encodeEvent(const EventSpec& spec, std::span<const Field> fields);
Result<std::string> encodeEvent(const EventSpec& spec, std::initializer_list<Field> fields);
Status writeEvent(log::Logger& logger, const EventSpec& spec, std::span<const Field> fields);
Status writeEvent(log::Logger& logger, const EventSpec& spec, std::initializer_list<Field> fields);

// Katalog aplikace: tabulka udalosti stejneho tvaru jako katalog protokolu (jmeno, uroven, kanal,
// pole s typy a vycty). Aplikace ji typicky generuje ze svych schemat jako staticke pole EventSpec
// a k nemu vycet indexu; ukazatele musi zit, dokud se pise. Zprava je bajtove shodna s katalogem
// protokolu (stejny koder). Katalog protokolu se tim nemeni.
struct EventCatalog {
    const EventSpec* events = nullptr;
    size_t           event_count = 0;
};

// Kontrola tvaru katalogu (volat jednou pri startu nebo v testu): neprazdna a jedinecna jmena
// udalosti, kanal neprazdny a mimo jmenny prostor protokolu "ap.", pole s neprazdnymi
// a jedinecnymi jmeny (ne "event"), znamy typ, vycet s aspon jednou hodnotou.
// Chyba: InvalidArgument (zprava jmenuje udalost a pole). Vlakno: libovolne.
Status validateCatalog(const EventCatalog& catalog);
// Udalost katalogu podle jmena, nebo nullptr. Vlakno: libovolne, RT-SAFE.
const EventSpec* findEvent(const EventCatalog& catalog, std::string_view name) noexcept;

// Jako encodeEvent / writeEvent pro udalost katalogu protokolu; `index` = poradi udalosti
// v katalogu aplikace (od 0). Chyba: InvalidArgument (index mimo katalog, jiny pocet poli, typ
// hodnoty nesedi, hodnota mimo vycet, id spatne delky, text neni UTF-8). Pri chybe se nic nezapise.
Result<std::string> encodeEvent(const EventCatalog& catalog, size_t index, std::span<const Field> fields);
Result<std::string> encodeEvent(const EventCatalog& catalog, size_t index, std::initializer_list<Field> fields);
Status writeEvent(log::Logger& logger, const EventCatalog& catalog, size_t index, std::span<const Field> fields);
Status writeEvent(log::Logger& logger, const EventCatalog& catalog, size_t index, std::initializer_list<Field> fields);

// Zkraceny e-mail do logu: prvni znak casti pred "@", "***", "@" a cela domena, malymi pismeny
// ASCII ("tomas@firma.cz" -> "t***@firma.cz"). Chybu nehlasi.
std::string emailHint(std::string_view email);

// Radek relay ze zaznamu loggeru (katalog, kap. 4):
//   {"time":<ms>,"level":"<uroven malymi>","component":"<kanal>",<zprava bez uvodni zavorky>  + LF
// Zprava se nekoduje znovu. Chyba: InvalidArgument (zprava neni objekt udalosti - nezacina
// {"event":).
Result<std::string> relayLine(const log::LogEntry& entry);

}  // namespace ithaca::ap::events
