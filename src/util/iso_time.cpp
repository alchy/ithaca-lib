// @component util
// @purpose   Aktualni cas v mikrosekundach a prevod na text ISO 8601 v UTC.
// @depends   -
// @thread    any
#include <ithaca/util/iso_time.h>

#include <chrono>
#include <cstdio>

namespace ithaca::util {

uint64_t nowMicros() noexcept {
    using namespace std::chrono;
    return static_cast<uint64_t>(duration_cast<microseconds>(system_clock::now().time_since_epoch()).count());
}

// Prevod poctu dni od 1. 1. 1970 na rok, mesic a den (gregoriansky kalendar).
// Znamy celociselny algoritmus "civil_from_days" (H. Hinnant); bez tabulek a bez casovych zon.
static void daysToCivil(int64_t days_since_epoch, int& year, int& month, int& day) noexcept {
    const int64_t z = days_since_epoch + 719468;                 // posun pocatku na 1. 3. roku 0
    const int64_t era = (z >= 0 ? z : z - 146096) / 146097;       // obdobi 400 let
    const int64_t day_of_era = z - era * 146097;                  // 0 .. 146096
    const int64_t year_of_era =
        (day_of_era - day_of_era / 1460 + day_of_era / 36524 - day_of_era / 146096) / 365;   // 0 .. 399
    const int64_t day_of_year = day_of_era - (365 * year_of_era + year_of_era / 4 - year_of_era / 100);
    const int64_t month_index = (5 * day_of_year + 2) / 153;      // 0 = brezen
    day = static_cast<int>(day_of_year - (153 * month_index + 2) / 5 + 1);
    month = static_cast<int>(month_index < 10 ? month_index + 3 : month_index - 9);
    year = static_cast<int>(year_of_era + era * 400 + (month <= 2 ? 1 : 0));
}

std::string microsToIso(uint64_t micros_since_epoch) {
    const uint64_t total_seconds = micros_since_epoch / 1000000ull;
    const int64_t days = static_cast<int64_t>(total_seconds / 86400ull);
    const int second_of_day = static_cast<int>(total_seconds % 86400ull);
    int year = 1970;
    int month = 1;
    int day = 1;
    daysToCivil(days, year, month, day);
    char buffer[40];
    std::snprintf(buffer, sizeof(buffer), "%04d-%02d-%02dT%02d:%02d:%02dZ", year, month, day,
                  second_of_day / 3600, (second_of_day / 60) % 60, second_of_day % 60);
    return std::string(buffer);
}

std::string nowIso() { return microsToIso(nowMicros()); }

}  // namespace ithaca::util
