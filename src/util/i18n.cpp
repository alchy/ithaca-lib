// @component util
// @purpose   Preklad textu rozhrani: tabulky registrovane aplikaci, aktivni jazyk, oblasti.
// @depends   -
// @thread    gui
//
// Klic = anglicky text presne tak, jak je v kodu (vcetne formatovacich znacek %d / %s - preklad
// je musi mit ve STEJNEM poradi). Chybi-li preklad, vrati se anglictina.
#include <ithaca/util/i18n.h>

#include <atomic>
#include <cstring>
#include <deque>
#include <mutex>
#include <shared_mutex>
#include <string>
#include <unordered_map>
#include <utility>

namespace ithaca::util::i18n {

namespace {

std::atomic<int> g_lang{static_cast<int>(Lang::En)};

// Zamek pro tabulky prekladu: vic ctenaru v tr() (shared_lock), vyhradni zapis pri add* / clearForTests.
std::shared_mutex& tableMutex() {
    static std::shared_mutex mutex;
    return mutex;
}

// Ulozene texty prekladu. std::deque pri pridavani nepresouva drive ulozene prvky, takze
// ukazatele vracene z tr() zustavaji platne do konce programu i pri soubeznem pridavani z jine
// instance pluginu.
std::deque<std::string>& storage() {
    static std::deque<std::string> texts;
    return texts;
}

// Spolecne preklady: anglicky text -> cesky text.
std::unordered_map<std::string, const char*>& commonMap() {
    static std::unordered_map<std::string, const char*> map;
    return map;
}

// Preklady oblasti: klic je "oblast" + znak 0x1F + anglicky text.
std::unordered_map<std::string, const char*>& scopedMap() {
    static std::unordered_map<std::string, const char*> map;
    return map;
}

constexpr char kScopeSeparator = '\x1f';

// Aktivni oblast prekladu na tomto vlakne (nullptr = zadna).
thread_local const char* t_scope = nullptr;

// Vola se vyhradne pod unique_lock(tableMutex()).
const char* keepText(const char* text) {
    storage().emplace_back(text);
    return storage().back().c_str();
}

}  // namespace

void setLang(Lang lang) noexcept { g_lang.store(static_cast<int>(lang), std::memory_order_relaxed); }

Lang lang() noexcept { return static_cast<Lang>(g_lang.load(std::memory_order_relaxed)); }

const char* langKey(Lang lang) noexcept { return lang == Lang::Cz ? "cz" : "en"; }

Lang langFromKey(const char* key) noexcept {
    if (key && (std::strcmp(key, "cz") == 0 || std::strcmp(key, "cs") == 0)) return Lang::Cz;
    return Lang::En;
}

void add(const char* en, const char* cz) {
    if (!en || !cz) return;
    std::string key(en);
    std::unique_lock lock(tableMutex());
    commonMap()[std::move(key)] = keepText(cz);
}

void addDefault(const char* en, const char* cz) {
    if (!en || !cz) return;
    std::string key(en);
    std::unique_lock lock(tableMutex());
    auto& map = commonMap();
    if (map.find(key) == map.end()) map[std::move(key)] = keepText(cz);
}

void addScoped(const char* scope, const char* en, const char* cz) {
    if (!scope || !en || !cz) return;
    std::string key(scope);
    key += kScopeSeparator;
    key += en;
    std::unique_lock lock(tableMutex());
    scopedMap()[std::move(key)] = keepText(cz);
}

const char* tr(const char* en) {
    if (!en || lang() == Lang::En) return en;

    // Klic pro hledani: vlaknove lokalni retezec si drzi kapacitu, takze po prvnim volani
    // na vlakne uz bezne nealokuje.
    thread_local std::string t_key;

    std::shared_lock lock(tableMutex());
    if (t_scope) {
        const auto& scoped_map = scopedMap();
        if (!scoped_map.empty()) {
            t_key.assign(t_scope);
            t_key += kScopeSeparator;
            t_key += en;
            const auto scoped = scoped_map.find(t_key);
            if (scoped != scoped_map.end()) return scoped->second;
        }
    }
    t_key.assign(en);
    const auto& common_map = commonMap();
    const auto common = common_map.find(t_key);
    return common == common_map.end() ? en : common->second;
}

void clearForTests() {
    std::unique_lock lock(tableMutex());
    commonMap().clear();
    scopedMap().clear();
    storage().clear();
    setLang(Lang::En);
}

Scope::Scope(const char* scope) noexcept : previous_(t_scope) { t_scope = scope; }

Scope::~Scope() { t_scope = previous_; }

}  // namespace ithaca::util::i18n
