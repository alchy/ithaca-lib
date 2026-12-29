// @component util-tests
// @purpose   Vicevlaknovy stress test util::i18n: soubezna registrace spolecnych i oblastnich prekladu a cteni tr() ze 4 vlaken.
// @depends   util
#include <doctest.h>

#include <ithaca/util/i18n.h>

#include <atomic>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

using namespace ithaca::util;

TEST_CASE("i18n: soubezna registrace a cteni ze 4 vlaken s aktivnim Scope") {
    i18n::clearForTests();
    i18n::add("Baseline", "Zaklad");
    i18n::addDefault("DefaultSeed", "VychoziSeed");
    i18n::addScoped("shared_scope", "Gain", "Zisk sdileny");
    i18n::setLang(i18n::Lang::Cz);

    // Ukazatel ziskany pred spustenim vlaken musi zustat platny i behem soubezneho pridavani
    // novych prekladu (stabilita std::deque<std::string>).
    const char* const baseline_ptr = i18n::tr("Baseline");
    REQUIRE(baseline_ptr != nullptr);
    REQUIRE(std::string(baseline_ptr) == "Zaklad");

    constexpr int kThreads = 4;
    constexpr int kIterations = 400;

    std::atomic<int>  ready{0};
    std::atomic<bool> start{false};
    std::atomic<int>  mismatches{0};
    std::atomic<int>  null_returns{0};

    std::vector<std::thread> workers;
    workers.reserve(kThreads);

    for (int t = 0; t < kThreads; ++t) {
        workers.emplace_back([&, t] {
            const std::string scope_name = "plugin_" + std::to_string(t);
            const std::string peer_scope_prefix = "common_" + std::to_string((t + 1) % kThreads) + "_";
            const std::string peer_val_prefix = "spol_" + std::to_string((t + 1) % kThreads) + "_";

            ready.fetch_add(1, std::memory_order_release);
            while (!start.load(std::memory_order_acquire)) {
                std::this_thread::yield();
            }

            i18n::Scope scope(scope_name.c_str());
            for (int i = 0; i < kIterations; ++i) {
                const std::string idx = std::to_string(i);
                const std::string common_key = "common_" + std::to_string(t) + "_" + idx;
                const std::string common_val = "spol_" + std::to_string(t) + "_" + idx;
                const std::string default_key = "default_" + idx;
                const std::string default_val = "vychozi_" + idx;
                const std::string scoped_key = "param_" + idx;
                const std::string scoped_val = "hodnota_" + std::to_string(t) + "_" + idx;

                i18n::add(common_key.c_str(), common_val.c_str());
                i18n::addDefault(default_key.c_str(), default_val.c_str());
                i18n::addScoped(scope_name.c_str(), scoped_key.c_str(), scoped_val.c_str());

                const char* got_common = i18n::tr(common_key.c_str());
                if (!got_common) null_returns.fetch_add(1, std::memory_order_relaxed);
                else if (common_val != got_common) mismatches.fetch_add(1, std::memory_order_relaxed);

                const char* got_default = i18n::tr(default_key.c_str());
                if (!got_default) null_returns.fetch_add(1, std::memory_order_relaxed);
                else if (default_val != got_default) mismatches.fetch_add(1, std::memory_order_relaxed);

                const char* got_scoped = i18n::tr(scoped_key.c_str());
                if (!got_scoped) null_returns.fetch_add(1, std::memory_order_relaxed);
                else if (scoped_val != got_scoped) mismatches.fetch_add(1, std::memory_order_relaxed);

                const char* got_base = i18n::tr("Baseline");
                if (!got_base || std::strcmp(got_base, "Zaklad") != 0 || std::strcmp(baseline_ptr, "Zaklad") != 0) {
                    mismatches.fetch_add(1, std::memory_order_relaxed);
                }

                {
                    i18n::Scope nested("shared_scope");
                    const char* got_nested = i18n::tr("Gain");
                    if (!got_nested || std::strcmp(got_nested, "Zisk sdileny") != 0) {
                        mismatches.fetch_add(1, std::memory_order_relaxed);
                    }
                }

                // Soubezne cteni klice, ktery zapisuje sousedni vlakno: vrati bud anglicky klic,
                // nebo kompletni cesky preklad (nikdy nullptr ani poskozeny retezec).
                const std::string peer_key = peer_scope_prefix + idx;
                const std::string peer_val = peer_val_prefix + idx;
                const char* got_peer = i18n::tr(peer_key.c_str());
                if (!got_peer) {
                    null_returns.fetch_add(1, std::memory_order_relaxed);
                } else if (peer_key != got_peer && peer_val != got_peer) {
                    mismatches.fetch_add(1, std::memory_order_relaxed);
                }

                const char* missing = "missing_key_never_registered";
                if (i18n::tr(missing) != missing) {
                    mismatches.fetch_add(1, std::memory_order_relaxed);
                }
            }
        });
    }

    while (ready.load(std::memory_order_acquire) < kThreads) {
        std::this_thread::yield();
    }
    start.store(true, std::memory_order_release);

    for (std::thread& worker : workers) {
        worker.join();
    }

    CHECK(null_returns.load() == 0);
    CHECK(mismatches.load() == 0);
    CHECK(std::string(baseline_ptr) == "Zaklad");

    for (int t = 0; t < kThreads; ++t) {
        const std::string scope_name = "plugin_" + std::to_string(t);
        i18n::Scope scope(scope_name.c_str());
        for (int i = 0; i < kIterations; i += 40) {
            const std::string idx = std::to_string(i);
            CHECK(std::string(i18n::tr(("common_" + std::to_string(t) + "_" + idx).c_str())) ==
                  "spol_" + std::to_string(t) + "_" + idx);
            CHECK(std::string(i18n::tr(("param_" + idx).c_str())) ==
                  "hodnota_" + std::to_string(t) + "_" + idx);
        }
    }

    i18n::clearForTests();
}

TEST_CASE("i18n: soubezne prepisovani stejnych klicu zachova platnost drive vracenych ukazatelu") {
    i18n::clearForTests();
    i18n::add("HotKey", "init_common");
    i18n::addScoped("hot_scope", "HotKey", "init_scoped");
    i18n::setLang(i18n::Lang::Cz);

    constexpr int kThreads = 4;
    constexpr int kIterations = 300;

    std::atomic<int>  ready{0};
    std::atomic<bool> start{false};
    std::atomic<int>  invalid_ptrs{0};

    std::vector<std::thread> workers;
    workers.reserve(kThreads);

    for (int t = 0; t < kThreads; ++t) {
        workers.emplace_back([&, t] {
            std::vector<const char*> seen_ptrs;
            seen_ptrs.reserve(kIterations * 2);

            ready.fetch_add(1, std::memory_order_release);
            while (!start.load(std::memory_order_acquire)) {
                std::this_thread::yield();
            }

            const std::string common_val = "v_common_" + std::to_string(t);
            const std::string scoped_val = "v_scoped_" + std::to_string(t);

            for (int i = 0; i < kIterations; ++i) {
                i18n::add("HotKey", common_val.c_str());
                i18n::addScoped("hot_scope", "HotKey", scoped_val.c_str());

                const char* p_common = i18n::tr("HotKey");
                seen_ptrs.push_back(p_common);

                {
                    i18n::Scope hot("hot_scope");
                    const char* p_scoped = i18n::tr("HotKey");
                    seen_ptrs.push_back(p_scoped);
                }
            }

            // Vsechny drive ziskane ukazatele musi zustat platne a zacinat ocekavanym prefixem.
            for (const char* p : seen_ptrs) {
                if (p == nullptr) {
                    invalid_ptrs.fetch_add(1, std::memory_order_relaxed);
                    continue;
                }
                const bool valid = std::strncmp(p, "init_", 5) == 0 ||
                                   std::strncmp(p, "v_common_", 9) == 0 ||
                                   std::strncmp(p, "v_scoped_", 9) == 0;
                if (!valid) {
                    invalid_ptrs.fetch_add(1, std::memory_order_relaxed);
                }
            }
        });
    }

    while (ready.load(std::memory_order_acquire) < kThreads) {
        std::this_thread::yield();
    }
    start.store(true, std::memory_order_release);

    for (std::thread& worker : workers) {
        worker.join();
    }

    CHECK(invalid_ptrs.load() == 0);
    i18n::clearForTests();
}
