// @component core
// @purpose   Jednotne hlaseni chyb hodnotou: ErrorCode, Error (Status) a Result<T>.
// @depends   -
// @thread    any
//
// Knihovna nevyhazuje vyjimky. Funkce, ktera muze selhat, vraci bud Status (nema-li navratovou
// hodnotu), nebo Result<T> (hodnota NEBO chyba). Text chyby je anglicky a je urcen pro log;
// GUI si zobrazeny text sklada a preklada samo podle ErrorCode.
//
// Pozor: Error nese std::string, proto se Result ani Status NEPOUZIVA na real-time ceste
// (audio vlakno). RT funkce vraceji bool nebo celociselny kod.
#pragma once

#include <cassert>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>

namespace ithaca {

// Druh chyby. Hodnoty se smi jen pridavat na konec (cisla se mohou objevit v logu).
enum class ErrorCode : uint16_t {
    Ok = 0,
    InvalidArgument,   // volajici predal spatny parametr
    NotFound,          // soubor, zarizeni nebo polozka neexistuje
    Io,                // cteni / zapis selhal
    Format,            // data maji spatny format
    Unsupported,       // na teto platforme nebo v tomto sestaveni to nejde
    Busy,              // zdroj je prave obsazeny
    Cancelled,         // operaci zrusil uzivatel
    Timeout,           // vyprsel cas
    Device,            // chyba zarizeni (zvuk, MIDI)
    Internal,          // chyba uvnitr knihovny nebo zachycena cizi vyjimka
    VerificationFailed,  // podpis nebo overovaci znacka (AEAD) nesouhlasi - data nejsou prava
};

// Jmeno kodu chyby anglicky, napr. "InvalidArgument". Vraci staticky retezec.
// Vlakno: libovolne, RT-SAFE. Chybu nehlasi (neznamy kod vrati "Unknown").
inline const char* errorCodeName(ErrorCode code) noexcept {
    switch (code) {
        case ErrorCode::Ok:              return "Ok";
        case ErrorCode::InvalidArgument: return "InvalidArgument";
        case ErrorCode::NotFound:        return "NotFound";
        case ErrorCode::Io:              return "Io";
        case ErrorCode::Format:          return "Format";
        case ErrorCode::Unsupported:     return "Unsupported";
        case ErrorCode::Busy:            return "Busy";
        case ErrorCode::Cancelled:       return "Cancelled";
        case ErrorCode::Timeout:         return "Timeout";
        case ErrorCode::Device:          return "Device";
        case ErrorCode::Internal:        return "Internal";
        case ErrorCode::VerificationFailed: return "VerificationFailed";
    }
    return "Unknown";
}

// Chyba: kod + anglicky text pro log. Vychozi hodnota znamena "bez chyby".
// `subcode` je volne cislo upresneni pro vrstvu nad knihovnou (napr. zabalena domena, kod a doba
// cekani aplikacni chyby); knihovna sama ho nenastavuje ani necte a 0 znamena "bez upresneni".
// Pri prebaleni chyby (makeError s novym textem) se subcode neprenasi - kdo ho potrebuje
// zachovat, zkopiruje ho (withSubcode). Do errorText() se nepise.
struct Error {
    ErrorCode   code = ErrorCode::Ok;
    std::string message;
    uint32_t    subcode = 0;

    // true = zadna chyba. Vlakno: libovolne (ne RT kvuli std::string v typu).
    bool ok() const noexcept { return code == ErrorCode::Ok; }
};

// Funkce bez navratove hodnoty vraci Status: `if (!status.ok()) ...`.
using Status = Error;

// Status "vse v poradku". Vlakno: libovolne mimo RT. Chybu nehlasi.
inline Status okStatus() { return Status{}; }

// Sestavi chybu z kodu a textu. Vlakno: libovolne mimo RT (alokuje text). Chybu nehlasi.
inline Error makeError(ErrorCode code, std::string message) {
    Error error;
    error.code = code;
    error.message = std::move(message);
    return error;
}

// Chyba s kodem, upresnenim `subcode` a textem. Vlakno: libovolne mimo RT (alokuje text). Chybu nehlasi.
inline Error makeError(ErrorCode code, uint32_t subcode, std::string message) {
    Error error = makeError(code, std::move(message));
    error.subcode = subcode;
    return error;
}

// Kopie chyby s jinym upresnenim (kod a text beze zmeny). Vlakno: libovolne mimo RT. Chybu nehlasi.
inline Error withSubcode(Error error, uint32_t subcode) {
    error.subcode = subcode;
    return error;
}

// Text chyby pro log ve tvaru "Io: cannot open file". Vlakno: libovolne mimo RT. Chybu nehlasi.
inline std::string errorText(const Error& error) {
    if (error.message.empty()) return errorCodeName(error.code);
    return std::string(errorCodeName(error.code)) + ": " + error.message;
}

// Vysledek funkce: bud hodnota typu T, nebo chyba. Zadne vyjimky.
//
//   Result<int> r = parse(text);
//   if (!r.ok()) { LOG_ERROR("app", "%s", errorText(r.error()).c_str()); return; }
//   int number = r.value();
template <class T>
class [[nodiscard]] Result {
public:
    // Uspech: ulozi hodnotu. Vlakno: libovolne mimo RT. Chybu nehlasi.
    Result(T value) : value_(std::move(value)) {}

    // Neuspech: ulozi chybu. Chyba s kodem Ok tu nedava smysl (neni zadna hodnota),
    // proto se prevede na Internal, aby ok() nikdy nelhalo. Vlakno: libovolne mimo RT.
    Result(Error error) : error_(std::move(error)) {
        if (error_.code == ErrorCode::Ok) {
            error_.code = ErrorCode::Internal;
            error_.message = "Result constructed from an Error with code Ok";
        }
    }

    // true = je ulozena hodnota. Vlakno: libovolne. Chybu nehlasi.
    bool ok() const noexcept { return value_.has_value(); }
    // Totez jako ok(), pro zapis `if (result)`. Vlakno: libovolne. Chybu nehlasi.
    explicit operator bool() const noexcept { return ok(); }

    // Hodnota. Vlakno: libovolne. Chyba: smi se volat JEN kdyz ok(); jinak je to chyba
    // programatora, kterou v ladicim sestaveni zachyti assert.
    const T& value() const {
        assert(ok() && "Result::value() volano na vysledku s chybou");
        return *value_;
    }
    T& value() {
        assert(ok() && "Result::value() volano na vysledku s chybou");
        return *value_;
    }

    // Presune hodnotu ven (pro velke objekty). Vlakno: libovolne. Chyba: smi se volat JEN kdyz
    // ok() (assert); po volani uz hodnotu znovu necti.
    T&& take() {
        assert(ok() && "Result::take() volano na vysledku s chybou");
        return std::move(*value_);
    }

    // Hodnota, nebo nahradni hodnota pri chybe. Vlakno: libovolne mimo RT (kopiruje). Chybu nehlasi.
    T valueOr(T fallback) const { return ok() ? *value_ : std::move(fallback); }

    // Chyba. Kdyz ok(), vraci Error s kodem Ok. Vlakno: libovolne. Chybu nehlasi.
    const Error& error() const noexcept { return error_; }

private:
    std::optional<T> value_;
    Error            error_;
};

}  // namespace ithaca
