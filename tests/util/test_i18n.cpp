// @component util-tests
// @purpose   Test mechanismu prekladu: jazyk, spolecne preklady, oblasti, chybejici preklad.
// @depends   util
#include <doctest.h>

#include <ithaca/util/i18n.h>

#include <string>
#include <thread>

using namespace ithaca::util;

TEST_CASE("i18n: klice jazyka") {
    CHECK(std::string(i18n::langKey(i18n::Lang::En)) == "en");
    CHECK(std::string(i18n::langKey(i18n::Lang::Cz)) == "cz");
    CHECK(i18n::langFromKey("cz") == i18n::Lang::Cz);
    CHECK(i18n::langFromKey("cs") == i18n::Lang::Cz);
    CHECK(i18n::langFromKey("en") == i18n::Lang::En);
    CHECK(i18n::langFromKey("xx") == i18n::Lang::En);
    CHECK(i18n::langFromKey(nullptr) == i18n::Lang::En);
}

TEST_CASE("i18n: preklad podle aktivniho jazyka, chybejici preklad vrati klic") {
    i18n::clearForTests();
    i18n::add("Save", "Ulozit");
    i18n::add("Loaded %d files", "Nacteno %d souboru");

    const char* key = "Save";
    CHECK(i18n::tr(key) == key);                       // anglictina: vraci primo klic (stejny ukazatel)
    CHECK(i18n::tr(nullptr) == nullptr);

    i18n::setLang(i18n::Lang::Cz);
    CHECK(i18n::lang() == i18n::Lang::Cz);
    CHECK(std::string(i18n::tr("Save")) == "Ulozit");
    CHECK(std::string(i18n::tr("Loaded %d files")) == "Nacteno %d souboru");
    const char* missing = "Not translated";
    CHECK(i18n::tr(missing) == missing);               // bez prekladu zustava anglictina

    i18n::add("Save", "Zapsat");                       // pozdejsi registrace prepise drivejsi
    CHECK(std::string(i18n::tr("Save")) == "Zapsat");
    i18n::add(nullptr, "x");                           // nullptr se ignoruje
    i18n::add("x", nullptr);
    i18n::clearForTests();
    CHECK(i18n::lang() == i18n::Lang::En);
}

TEST_CASE("i18n: oblast ma prednost a plati jen po dobu zivota objektu Scope") {
    i18n::clearForTests();
    i18n::add("Gain", "Zisk");
    i18n::addScoped("sampler", "Gain", "Hlasitost vzorku");
    i18n::setLang(i18n::Lang::Cz);

    CHECK(std::string(i18n::tr("Gain")) == "Zisk");
    {
        i18n::Scope sampler("sampler");
        CHECK(std::string(i18n::tr("Gain")) == "Hlasitost vzorku");
        {
            i18n::Scope other("vpiano");               // vnorena oblast bez vlastniho prekladu
            CHECK(std::string(i18n::tr("Gain")) == "Zisk");
        }
        CHECK(std::string(i18n::tr("Gain")) == "Hlasitost vzorku");   // po vnorene se vrati puvodni
    }
    CHECK(std::string(i18n::tr("Gain")) == "Zisk");
    i18n::clearForTests();
}

TEST_CASE("i18n: oblast plati jen pro vlakno, ktere ji zapnulo") {
    i18n::clearForTests();
    i18n::add("Gain", "Zisk");
    i18n::addScoped("sampler", "Gain", "Hlasitost vzorku");
    i18n::setLang(i18n::Lang::Cz);

    i18n::Scope sampler("sampler");
    std::string from_other_thread;
    std::thread other([&] { from_other_thread = i18n::tr("Gain"); });
    other.join();
    CHECK(from_other_thread == "Zisk");
    CHECK(std::string(i18n::tr("Gain")) == "Hlasitost vzorku");
    i18n::clearForTests();
}
