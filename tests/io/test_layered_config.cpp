// @component io-tests
// @purpose   Test vrstvene konfigurace: poradi vrstev (vychozi, uzivatel, prostredi, prikazova radka), zapis uzivatelske vrstvy, cteni cisel.
// @depends   io
#include <doctest.h>

#include <ithaca/io/flat_json.h>
#include <ithaca/io/layered_config.h>
#include <ithaca/io/mem_vfs.h>

#include <clocale>
#include <cstdlib>
#include <string>
#include <vector>

using namespace ithaca;

namespace {

const char* kDefaults = "/app/defaults.json";
const char* kUser = "/config/ithaca-editor.json";

// Nastavi nebo zrusi promennou prostredi (jen v tomto testovacim procesu).
void setEnv(const std::string& name, const char* value) {
#if defined(_WIN32)
    _putenv_s(name.c_str(), value != nullptr ? value : "");
#else
    if (value != nullptr) {
        setenv(name.c_str(), value, 1);
    } else {
        unsetenv(name.c_str());
    }
#endif
}

}  // namespace

TEST_CASE("layered_config: jmeno promenne prostredi") {
    CHECK(io::configEnvName("ITHACA_EDITOR", "bank_dir") == "ITHACA_EDITOR_BANK_DIR");
    CHECK(io::configEnvName("APP", "dsp.AGC.target-rms2") == "APP_DSP_AGC_TARGET_RMS2");
    CHECK(std::string(io::configLayerName(io::ConfigLayer::User)) == "user");
}

TEST_CASE("layered_config: vychozi hodnota -> uzivatelsky soubor -> prepsani") {
    io::MemVfs vfs;
    vfs.addText(kDefaults, "{\n  \"bank_dir\": \"ithaca-banks\",\n  \"block\": 256,\n  \"gain\": 0.5,\n  \"rt\": true\n}\n");
    vfs.addText(kUser, "{\n  \"bank_dir\": \"/Users/j/AvatarBanks\",\n  \"extra\": \"only user\"\n}\n");

    io::LayeredConfig config;
    config.setDefault("in_code", "built-in");
    config.setDefault("block", "128");   // soubor s vychozimi hodnotami ma prednost pred kodem
    REQUIRE(config.loadDefaults(vfs, kDefaults).ok());
    REQUIRE(config.loadUser(vfs, kUser).ok());

    CHECK(config.getString("bank_dir") == "/Users/j/AvatarBanks");
    CHECK(config.layerOf("bank_dir") == io::ConfigLayer::User);
    CHECK(config.getInt("block", 0) == 256);
    CHECK(config.layerOf("block") == io::ConfigLayer::Default);
    CHECK(config.getNumber("gain", 0.0) == 0.5);
    CHECK(config.getBool("rt", false));
    CHECK(config.getString("in_code") == "built-in");
    CHECK(config.getString("extra") == "only user");
    CHECK_FALSE(config.has("missing"));
    CHECK(config.layerOf("missing") == io::ConfigLayer::None);
    CHECK(config.getString("missing", "fallback") == "fallback");
    CHECK(config.getInt("missing", 7) == 7);
    CHECK(config.keys() == std::vector<std::string>{"bank_dir", "block", "extra", "gain", "in_code", "rt"});

    // Prepsani je nejsilnejsi a do souboru se nezapisuje.
    config.setOverride("bank_dir", "/tmp/banks");
    CHECK(config.getString("bank_dir") == "/tmp/banks");
    CHECK(config.layerOf("bank_dir") == io::ConfigLayer::Override);
    CHECK(vfs.text(kUser).find("/tmp/banks") == std::string::npos);
}

TEST_CASE("layered_config: prikazova radka prepise jen zname klice") {
    io::LayeredConfig config;
    config.setDefault("bank_dir", "ithaca-banks");
    config.setDefault("block", "256");
    const size_t count = config.applyArguments({"--bank-dir=/x/banks", "--block=512", "--unknown=1", "--verbose", "positional",
                                                "--=x", "-block=1"});
    CHECK(count == 2u);
    CHECK(config.getString("bank_dir") == "/x/banks");   // pomlcka v argumentu = podtrzitko v klici
    CHECK(config.getInt("block", 0) == 512);
    CHECK_FALSE(config.has("unknown"));
    CHECK(config.applyArguments({"--bank_dir=a=b"}) == 1u);
    CHECK(config.getString("bank_dir") == "a=b");         // hodnota smi obsahovat '='
}

TEST_CASE("layered_config: promenna prostredi <PREFIX>_<KLIC> prepise znamy klic") {
    const std::string prefix = "ITHACA_TEST_LAYERED_CONFIG";
    setEnv(prefix + "_BANK_DIR", "/env/banks");
    setEnv(prefix + "_EMPTY", "");
    setEnv(prefix + "_UNKNOWN", "x");

    io::MemVfs vfs;
    vfs.addText(kDefaults, "{\n  \"bank_dir\": \"ithaca-banks\",\n  \"empty\": \"default\"\n}\n");
    io::LayeredConfig config;
    REQUIRE(config.load(vfs, kDefaults, kUser, prefix).ok());   // uzivatelsky soubor neexistuje: neni to chyba
    CHECK(config.getString("bank_dir") == "/env/banks");
    CHECK(config.layerOf("bank_dir") == io::ConfigLayer::Override);
    CHECK(config.getString("empty") == "default");              // prazdna promenna se nepocita
    CHECK_FALSE(config.has("unknown"));
    CHECK(config.applyEnvironment("") == 0u);

    // Prikazova radka po prostredi: plati posledni prepsani.
    config.applyArguments({"--bank-dir=/arg/banks"});
    CHECK(config.getString("bank_dir") == "/arg/banks");

    setEnv(prefix + "_BANK_DIR", nullptr);
    setEnv(prefix + "_EMPTY", nullptr);
    setEnv(prefix + "_UNKNOWN", nullptr);
}

TEST_CASE("layered_config: setUser zapise jen uzivatelskou vrstvu, atomicky a citelne") {
    io::MemVfs vfs;
    vfs.addText(kDefaults, "{\n  \"bank_dir\": \"ithaca-banks\",\n  \"block\": 256\n}\n");
    io::LayeredConfig config;
    REQUIRE(config.load(vfs, kDefaults, kUser, "").ok());

    REQUIRE(config.setUser("bank_dir", "/Users/j/Avatar \"Banks\"").ok());
    REQUIRE(config.setUser("block", "512").ok());
    REQUIRE(config.setUser("rt", "true").ok());
    REQUIRE(config.setUser("gain", "0.125").ok());
    CHECK(config.getString("bank_dir") == "/Users/j/Avatar \"Banks\"");
    CHECK(config.layerOf("block") == io::ConfigLayer::User);

    // V souboru jsou jen uzivatelske klice; cele cislo a bool jako literal.
    CHECK(vfs.text(kUser) == "{\n  \"bank_dir\": \"/Users/j/Avatar \\\"Banks\\\"\",\n  \"block\": 512,\n  \"gain\": \"0.125\",\n  \"rt\": true\n}\n");
    CHECK(vfs.text(kDefaults).find("512") == std::string::npos);

    // Novy objekt nacte totez.
    io::LayeredConfig again;
    REQUIRE(again.load(vfs, kDefaults, kUser, "").ok());
    CHECK(again.getString("bank_dir") == "/Users/j/Avatar \"Banks\"");
    CHECK(again.getInt("block", 0) == 512);
    CHECK(again.getBool("rt", false));
    CHECK(again.getNumber("gain", 0.0) == 0.125);

    // Selhani zapisu: soubor i vrstva v pameti zustanou beze zmeny.
    const std::string before = vfs.text(kUser);
    vfs.setCommitHook([](const std::string&) { return false; });
    const Status failed = config.setUser("block", "1024");
    CHECK(failed.code == ErrorCode::Io);
    CHECK(config.getInt("block", 0) == 512);
    CHECK(vfs.text(kUser) == before);
}

TEST_CASE("layered_config: chyby") {
    io::MemVfs vfs;
    io::LayeredConfig config;
    CHECK(config.setUser("key", "value").code == ErrorCode::InvalidArgument);   // nebyl volan loadUser
    CHECK(config.loadDefaults(vfs, "/app/missing.json").code == ErrorCode::NotFound);
    CHECK(config.loadUser(vfs, "").code == ErrorCode::InvalidArgument);
    CHECK(config.load(vfs, "/app/missing.json", kUser, "").code == ErrorCode::NotFound);
    REQUIRE(config.loadUser(vfs, kUser).ok());
    CHECK(config.setUser("", "value").code == ErrorCode::InvalidArgument);
}

TEST_CASE("layered_config: cteni cisel a bool je tolerantni a nezavisi na jazyku systemu") {
    io::LayeredConfig config;
    config.setDefault("number", "0.25");
    config.setDefault("int", "-42");
    config.setDefault("text", "abc");
    config.setDefault("int_tail", "12x");
    config.setDefault("yes", "1");
    config.setDefault("no", "false");
    CHECK(config.getNumber("number", 0.0) == 0.25);
    CHECK(config.getNumber("int", 0.0) == -42.0);
    CHECK(config.getNumber("text", 1.5) == 1.5);
    CHECK(config.getInt("int", 0) == -42);
    CHECK(config.getInt("number", 9) == 9);
    CHECK(config.getInt("int_tail", 9) == 9);
    CHECK(config.getBool("yes", false));
    CHECK_FALSE(config.getBool("no", true));
    CHECK(config.getBool("text", true));

    for (const char* name : {"cs_CZ.UTF-8", "de_DE.UTF-8", "fr_FR.UTF-8"}) {
        if (std::setlocale(LC_NUMERIC, name) != nullptr) break;
    }
    CHECK(config.getNumber("number", 0.0) == 0.25);
    std::setlocale(LC_NUMERIC, "C");
}
