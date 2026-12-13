// @component io-tests
// @purpose   Test IFileHandle: pozicovane cteni, soubeh vlaken, postupne cteni, soubor vetsi nez 4 GB.
// @depends   io
#include <doctest.h>

#include "io_test_dir.h"

#include <ithaca/io/file_handle.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

using namespace ithaca;

namespace {

// Soubor s bajty 0..255 opakovane (1024 B).
std::string makePatternFile(const test_support::TempDir& dir) {
    const std::string path = dir.file("pattern.bin");
    std::ofstream out(path, std::ios::binary);
    for (int i = 0; i < 1024; ++i) out.put(static_cast<char>(i & 0xFF));
    return path;
}

}  // namespace

TEST_CASE("file_handle: otevreni, velikost a presne cteni od pozice") {
    test_support::TempDir dir("fh");
    const auto handle = io::openFileHandle(makePatternFile(dir));
    REQUIRE(handle != nullptr);
    CHECK(handle->size() == 1024u);
    uint8_t buffer[16];
    REQUIRE(handle->readAt(256, buffer, 16));
    for (int i = 0; i < 16; ++i) CHECK(buffer[i] == static_cast<uint8_t>(i));
}

TEST_CASE("file_handle: cteni pres konec souboru je chyba, nulova delka je v poradku") {
    test_support::TempDir dir("fh");
    const auto handle = io::openFileHandle(makePatternFile(dir));
    REQUIRE(handle != nullptr);
    uint8_t buffer[16];
    CHECK_FALSE(handle->readAt(1020, buffer, 16));   // jen 4 B dostupne
    CHECK_FALSE(handle->readAt(2000, buffer, 16));   // cele za koncem
    CHECK(handle->readAt(0, buffer, 0));
    CHECK(handle->readAt(512, buffer, 0));
}

TEST_CASE("file_handle: neexistujici soubor a slozka vraci nullptr s textem chyby") {
    test_support::TempDir dir("fh");
    std::string err;
    CHECK(io::openFileHandle(dir.file("neni.bin"), &err) == nullptr);
    CHECK(err.find("neni.bin") != std::string::npos);
    err.clear();
    CHECK(io::openFileHandle(dir.str(), &err) == nullptr);   // slozka neni soubor
    CHECK_FALSE(err.empty());
    CHECK(io::openFileHandle(dir.file("neni.bin")) == nullptr);   // err je nepovinny
}

TEST_CASE("file_handle: soubezne cteni ze 4 vlaken bez zamku") {
    test_support::TempDir dir("fh");
    const auto handle = io::openFileHandle(makePatternFile(dir));
    REQUIRE(handle != nullptr);
    std::atomic<int> errors{0};
    std::vector<std::thread> threads;
    for (int t = 0; t < 4; ++t) {
        threads.emplace_back([&, t] {
            uint8_t buffer[32];
            for (int round = 0; round < 500; ++round) {
                const uint64_t offset = static_cast<uint64_t>((t * 131 + round * 37) % 992);
                if (!handle->readAt(offset, buffer, 32)) {
                    errors++;
                    continue;
                }
                for (int i = 0; i < 32; ++i) {
                    if (buffer[i] != static_cast<uint8_t>((offset + static_cast<uint64_t>(i)) & 0xFF)) {
                        errors++;
                        break;
                    }
                }
            }
        });
    }
    for (std::thread& thread : threads) thread.join();
    CHECK(errors.load() == 0);
}

TEST_CASE("file_handle: SequentialReader precte cely soubor po castech") {
    test_support::TempDir dir("fh");
    const auto handle = io::openFileHandle(makePatternFile(dir));
    REQUIRE(handle != nullptr);
    io::SequentialReader reader(handle);
    std::vector<uint8_t> all;
    uint8_t block[100];
    int blocks = 0;
    while (const size_t got = reader.read(block, sizeof block)) {
        all.insert(all.end(), block, block + got);
        ++blocks;
    }
    CHECK_FALSE(reader.failed());
    CHECK(blocks == 11);   // 10 x 100 + 24
    CHECK(reader.position() == 1024u);
    CHECK(reader.remaining() == 0u);
    REQUIRE(all.size() == 1024u);
    for (size_t i = 0; i < all.size(); ++i) {
        if (all[i] != static_cast<uint8_t>(i & 0xFF)) FAIL("spatny bajt na pozici " << i);
    }
}

TEST_CASE("file_handle: nahrazeny soubor - stary handle cte dal puvodni data") {
    test_support::TempDir dir("fh");
    const std::string target = dir.file("cil.txt");
    const std::string fresh = dir.file("novy.txt");
    std::ofstream(target, std::ios::binary) << "stary obsah";
    std::ofstream(fresh, std::ios::binary) << "NOVY";

    const auto old_handle = io::openFileHandle(target);
    REQUIRE(old_handle != nullptr);
    std::string err;
    REQUIRE(io::replaceFile(fresh, target, &err));
    CHECK_FALSE(std::filesystem::exists(fresh));

    char old_text[11];
    REQUIRE(old_handle->readAt(0, old_text, 11));
    CHECK(std::string(old_text, 11) == "stary obsah");

    const auto new_handle = io::openFileHandle(target);
    REQUIRE(new_handle != nullptr);
    CHECK(new_handle->size() == 4u);

    CHECK_FALSE(io::replaceFile(dir.file("neni"), target, &err));   // zdroj neexistuje
    CHECK_FALSE(err.empty());
}

TEST_CASE("file_handle: nahrazeni pocka, kdyz ma cil kratce otevreny cizi ctenar") {
    // Ctenar, ktery soubor neotevrel pres openFileHandle (std::ifstream, jiny program, Python),
    // na Windows nahrazeni po dobu cteni blokuje. replaceFile proto kratce zkousi znovu;
    // jinde projde hned.
    test_support::TempDir dir("fh");
    const std::string target = dir.file("cil.txt");
    const std::string fresh = dir.file("novy.txt");
    std::ofstream(target, std::ios::binary) << "stary obsah";
    std::ofstream(fresh, std::ios::binary) << "NOVY";

    std::ifstream foreign_reader(target, std::ios::binary);
    REQUIRE(foreign_reader.is_open());
    std::thread closer([&foreign_reader] {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        foreign_reader.close();
    });
    std::string err;
    const bool replaced = io::replaceFile(fresh, target, &err);
    closer.join();
    CAPTURE(err);
    REQUIRE(replaced);

    const auto new_handle = io::openFileHandle(target);
    REQUIRE(new_handle != nullptr);
    CHECK(new_handle->size() == 4u);
}

#if !defined(_WIN32)
// Ridky soubor: 5 GB "dira" a par bajtu na konci. Na APFS / ext4 zabere jen par kB a vznikne
// okamzite. Na Windows by se zapsalo 5 GB nul, proto se tam test nepreklada.
TEST_CASE("file_handle: pozice za hranici 4 GB (64bitove offsety)") {
    test_support::TempDir dir("fh-big");
    const std::string path = dir.file("velky.bin");
    const uint64_t far = 5ull * 1024 * 1024 * 1024;
    {
        std::ofstream out(path, std::ios::binary);
        out << "zacatek";
        out.seekp(static_cast<std::streamoff>(far));
        out << "konec";
        REQUIRE(out.good());
    }
    const auto handle = io::openFileHandle(path);
    REQUIRE(handle != nullptr);
    CHECK(handle->size() == far + 5);
    char text[5];
    REQUIRE(handle->readAt(far, text, 5));
    CHECK(std::string(text, 5) == "konec");
    uint8_t hole[4] = {1, 1, 1, 1};
    REQUIRE(handle->readAt(far - 4, hole, 4));   // dira se cte jako nuly
    CHECK((hole[0] == 0 && hole[3] == 0));
    CHECK_FALSE(handle->readAt(far + 2, text, 5));
}
#endif
