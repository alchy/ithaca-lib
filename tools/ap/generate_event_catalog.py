"""Generator tabulky katalogu udalosti logu ap pro C++.

@component tools
@purpose Ze strojove citelneho katalogu tests/fixtures/ap/log-events.json vyrobi vycet EventId a tabulku katalogu pro komponentu ap_events.
@depends -

Pouziti (z korene ithaca-lib, staci standardni knihovna Pythonu):
    python tools/ap/generate_event_catalog.py            zapise oba soubory
    python tools/ap/generate_event_catalog.py --check    nic nezapisuje; overi, ze ulozene soubory odpovidaji katalogu

Zdroj pravdy je katalog (docs/protocols/ap-log-events.md, strojove log-events.json, ktery vyrabi
tools/ap/generate.py). Tento skript se pousti po kazde zmene katalogu; vystup se commituje.
Shodu hlida test test_ap_events_catalog_generated (--check) a test_ap_events_catalog (tabulka
prelozena do knihovny proti log-events.json).
"""

import argparse
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
CATALOG = ROOT / "tests" / "fixtures" / "ap" / "log-events.json"
HEADER = ROOT / "include" / "ithaca" / "ap" / "events" / "event_id.h"
TABLE = ROOT / "src" / "ap" / "events" / "event_catalog_table.inc"

SEVERITIES = {"DEBUG": "Debug", "INFO": "Info", "WARNING": "Warning", "ERROR": "Error"}
FIELD_TYPES = {
    "text": "Text", "integer": "Integer", "boolean": "Boolean", "seconds": "Seconds",
    "id16": "Id16", "id32": "Id32", "fingerprint": "Fingerprint",
}
NOTICE = "GENEROVANO nastrojem tools/ap/generate_event_catalog.py z tests/fixtures/ap/log-events.json - NEUPRAVOVAT RUCNE."


def identifier(name):
    """control_connect_failed -> ControlConnectFailed"""
    return "".join(part.capitalize() for part in name.split("_"))


def literal(text):
    if not all(0x20 <= ord(char) < 0x7F and char not in '"\\' for char in text):
        raise ValueError("katalog obsahuje text, ktery neni prosty ASCII: %r" % text)
    return '"%s"' % text


def render_header(catalog):
    events = catalog["events"]
    lines = [
        "// @component ap_events",
        "// @purpose   Vycet udalosti logu ap (EventId) v poradi katalogu docs/protocols/ap-log-events.md.",
        "// @depends   -",
        "// @thread    any",
        "//",
        "// " + NOTICE,
        "#pragma once",
        "",
        "#include <cstddef>",
        "#include <cstdint>",
        "",
        "namespace ithaca::ap::events {",
        "",
        "// Udalost katalogu. Hodnota = poradi v katalogu (od 0).",
        "enum class EventId : uint16_t {",
    ]
    for index, event in enumerate(events):
        lines.append("    %s = %d,   // %s" % (identifier(event["event"]), index, event["event"]))
    lines += [
        "};",
        "",
        "// Pocet udalosti katalogu.",
        "inline constexpr size_t kEventCount = %d;" % len(events),
        "",
        "// Nejdelsi mozna zprava katalogu v bajtech UTF-8 (pole na nejvetsich delkach).",
        "inline constexpr size_t kEventMessageMaxBytes = %d;" % catalog["maximum_message_bytes"],
        "",
        "}  // namespace ithaca::ap::events",
        "",
    ]
    return "\n".join(lines)


def render_table(catalog):
    enums = catalog["enums"]
    enum_names = list(enums)
    lines = [
        "// " + NOTICE,
        "// Vklada ho jen src/ap/events/event.cpp (typy EnumRow, FieldRow a EventRow jsou definovane tam).",
        "",
    ]
    for name in enum_names:
        values = ", ".join(literal(value) for value in enums[name])
        lines.append("constexpr const char* kEnumValues_%s[] = {%s};" % (name, values))
    lines += ["", "constexpr EnumRow kEnumRows[] = {"]
    for name in enum_names:
        lines.append("    {%s, kEnumValues_%s, %d}," % (literal(name), name, len(enums[name])))
    lines += ["};", ""]
    for index, event in enumerate(catalog["events"]):
        fields = []
        for field in event["fields"]:
            kind = field["type"]
            if kind.startswith("enum:"):
                fields.append("{%s, FieldType::Enum, %d}" % (literal(field["name"]), enum_names.index(kind[5:])))
            else:
                fields.append("{%s, FieldType::%s, -1}" % (literal(field["name"]), FIELD_TYPES[kind]))
        if fields:
            lines.append("constexpr FieldRow kEventFields_%d[] = {%s};" % (index, ", ".join(fields)))
        else:
            # Pole nulove delky MSVC odmita (C2466): udalost bez poli ma prazdny ukazatel, pocet 0.
            lines.append("constexpr const FieldRow* kEventFields_%d = nullptr;" % index)
    lines += ["", "constexpr EventRow kEventRows[] = {"]
    for index, event in enumerate(catalog["events"]):
        lines.append("    {%s, log::Severity::%s, %s, kEventFields_%d, %d}," % (
            literal(event["event"]), SEVERITIES[event["level"]], literal(event["channel"]), index,
            len(event["fields"])))
    lines += ["};", ""]
    return "\n".join(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="nic nezapisuje, jen overi ulozene soubory")
    arguments = parser.parse_args()

    catalog = json.loads(CATALOG.read_text(encoding="utf-8"))
    names = [identifier(event["event"]) for event in catalog["events"]]
    if len(set(names)) != len(names):
        print("CHYBA: dve udalosti katalogu daji stejny identifikator C++", file=sys.stderr)
        return 1
    outputs = {HEADER: render_header(catalog), TABLE: render_table(catalog)}

    failed = False
    for path, text in outputs.items():
        relative = path.relative_to(ROOT).as_posix()
        if arguments.check:
            stored = path.read_text(encoding="utf-8").replace("\r\n", "\n") if path.exists() else None
            if stored != text:
                print("CHYBA: %s neodpovida katalogu; spust tools/ap/generate_event_catalog.py" % relative,
                      file=sys.stderr)
                failed = True
        else:
            path.write_text(text, encoding="utf-8", newline="\n")
            print("zapsano: %s" % relative)
    if arguments.check and not failed:
        print("OK: tabulka katalogu udalosti odpovida log-events.json (%d udalosti)" % len(names))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
