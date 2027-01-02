"""Testy cteni verejnych deklaraci a jejich popisu.

@component orchestrator/tests
@purpose Testy cteni typu, funkci, metod a polozek s popisem z C, C++ a Pythonu.
@depends orchestrator
"""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import declarations  # noqa: E402

CPP = """// @component log
// @purpose   Logger.
// @depends   -
#pragma once
#include <string>

namespace app::log {

// Nastaveni logu.
struct Options {
    std::string app;      // identifikator aplikace
    // Slozka logu.
    std::string dir = "logs";
    std::function<void(int)> hook{};
};

// Urci slozku logu.
Result<std::string> resolveDir(const Options& options,
                               bool create = true);

class Logger final : public Base {
public:
    // Otevre soubor.
    // Vlakno: hlavni.
    bool open(const std::string& path);
    Logger() : fd_{-1}, ok_(false) {}
    ~Logger();
    Logger(const Logger&) = delete;
    bool operator==(const Logger&) const;
    int level() const { return level_; }   // aktualni uroven
private:
    // skryte
    void flush();
    struct Slot { int a; };
    int level_ = 0;
};

constexpr Vec operator*(Vec a, float k) { return {a.x * k}; }

// Obdelnik.
struct Box {
    float w = 0.f;
};

}  // namespace app::log
"""

C_API = """/* Verejne API. */
#ifdef __cplusplus
extern "C" {
#endif
#define AP_MAX(a, b) ((a) > (b) ? (a) : (b))

typedef struct ap_client ap_client;

/* Vyrovnavaci pamet. */
typedef struct ap_buffer {
    uint8_t* data;   /* obsah */
    size_t size;
} ap_buffer;

typedef struct {
    int32_t (*sign)(void* ctx, const uint8_t* data);   // podpis
} ap_callbacks;

// Verze rozhrani.
AP_API uint32_t ap_api_version(void);

AP_DECLARE_THING(ap_client);

static inline int ap_twice(int x) {
    return 2 * x;
}
#ifdef __cplusplus
}
#endif
"""

PY = '''"""Sada poznamek.

@component notes
"""
from dataclasses import dataclass


# Limit delky.
def limit():
    return 1


@dataclass
class Note:
    """Jedna poznamka.

    Dalsi odstavec.
    """
    title: str          # nadpis
    text: str = ""

    def add(self,
            line: str) -> None:
        """Prida radek."""

    def _hidden(self):
        pass


class _Private:
    def run(self):
        pass


if True:
    def later():
        pass
'''


def by_name(types):
    return {t["name"]: t for t in types}


def methods(item):
    return [(m["signature"], m["purpose"]) for m in item["methods"]]


class CTypesTest(unittest.TestCase):
    def test_cpp_types_fields_methods_and_free_functions(self):
        types = by_name(declarations.c_types("src/log.h", CPP.splitlines()))
        self.assertEqual(sorted(types), ["Box", "Logger", "Options", "log"])  # privatni Slot chybi
        self.assertEqual(types["Options"]["responsibility"], "Nastaveni logu.")
        self.assertEqual(types["Options"]["fields"], [{"name": "app", "purpose": "identifikator aplikace"},
                                                      {"name": "dir", "purpose": "Slozka logu."},
                                                      {"name": "hook", "purpose": ""}])
        self.assertEqual(types["log"]["kind"], "file")
        self.assertEqual(methods(types["log"]), [
            ("Result<std::string> resolveDir(const Options& options, bool create = true)", "Urci slozku logu.")])
        self.assertEqual(methods(types["Logger"]), [
            ("bool open(const std::string& path)", "Otevre soubor. Vlakno: hlavni."),
            ("Logger()", ""),
            ("~Logger()", ""),
            ("int level() const", "aktualni uroven")])
        self.assertEqual(types["Logger"]["fields"], [])
        self.assertEqual(types["Box"]["fields"], [{"name": "w", "purpose": ""}])

    def test_c_api_with_typedef_struct_macros_and_extern_c(self):
        types = by_name(declarations.c_types("include/ap.h", C_API.splitlines()))
        self.assertEqual(sorted(types), ["ap", "ap_buffer", "ap_callbacks"])
        self.assertEqual(types["ap_buffer"]["responsibility"], "Vyrovnavaci pamet.")
        self.assertEqual(types["ap_buffer"]["fields"], [{"name": "data", "purpose": "obsah"}, {"name": "size", "purpose": ""}])
        self.assertEqual(types["ap_callbacks"]["fields"], [{"name": "sign", "purpose": "podpis"}])
        self.assertEqual(methods(types["ap"]), [("AP_API uint32_t ap_api_version(void)", "Verze rozhrani."),
                                                ("static inline int ap_twice(int x)", "")])


class PythonTypesTest(unittest.TestCase):
    def test_docstrings_comments_fields_and_private_names(self):
        types = by_name(declarations.python_types("notes/note.py", PY.splitlines()))
        self.assertEqual(sorted(types), ["Note", "note"])
        self.assertEqual(types["Note"]["responsibility"], "Jedna poznamka.")
        self.assertEqual(types["Note"]["fields"], [{"name": "title", "purpose": "nadpis"}, {"name": "text", "purpose": ""}])
        self.assertEqual(methods(types["Note"]), [("def add(self, line: str) -> None", "Prida radek.")])
        self.assertEqual(methods(types["note"]), [("def limit()", "Limit delky."), ("def later()", "")])

    def test_syntax_error_returns_none(self):
        self.assertIsNone(declarations.python_types("a.py", ["def broken(:"]))


class InterfaceTagTest(unittest.TestCase):
    def test_tags_in_any_comment_style(self):
        lines = ["    // @route GET /api/x - vypis", "# @command run [--all] – spusti", "/** @route POST /y */",
                 "@command plain - v docstringu", '@route("/dekorator")', 'text = "@route GET /z - v retezci"']
        found = declarations.interfaces(lines)
        self.assertEqual([("route", "GET /api/x", "vypis"), ("command", "run [--all]", "spusti"),
                          ("route", "POST /y", ""), ("command", "plain", "v docstringu")],
                         [(i["kind"], i["name"], i["purpose"]) for i in found])


if __name__ == "__main__":
    unittest.main()
