#!/usr/bin/env python3
# @component view-tests
# @purpose   Generator nezavislych QR matic pro test_qr_decode.cpp (knihovna segno, ne vlastni koder ithaca).
# @depends   -
#
# Jen pro pregenerovani tests/view/qr_decode_fixtures.h; build ani testy segno nepotrebuji.
#   python3 -m venv /tmp/qr && /tmp/qr/bin/pip install segno==1.6.6
#   /tmp/qr/bin/python tests/view/make_qr_decode_fixtures.py > tests/view/qr_decode_fixtures.h
# Pokryva vsechny urovne ECC (L, M, Q, H), rezimy Numeric, Alphanumeric a Byte (i UTF-8),
# vsech 8 masek a verze 1..20 (od verze 7 i blok informace o verzi).
import json
import random
import re

import segno

random.seed(7)
CASES = []


def add(payload, ecc, version=None, mask=None, mode=None):
    qr = segno.make_qr(payload, error=ecc, version=version, mask=mask, mode=mode, boost_error=False)
    rows = ["".join("1" if cell else "0" for cell in row) for row in qr.matrix]
    CASES.append((payload, ecc.upper(), qr.version, qr.mask, qr.mode, rows))


add("otpauth://totp/Example:alice@example.test?secret=JBSWY3DPEHPK3PXP&issuer=Example", "q")
add("otpauth://totp/Example:alice@example.test?secret=JBSWY3DPEHPK3PXP&issuer=Example", "h")
add("0123456789012345678901234567890123456789", "l", mode="numeric")
add("12345", "h", mode="numeric")
add("HELLO WORLD $%*+-./:", "q", mode="alphanumeric")
add("AC-42", "m", mode="alphanumeric")
for mask in range(8):
    add("mask test %d" % mask, "m", version=2, mask=mask)
for version in (1, 5, 7, 10, 14, 20):
    for ecc in "lmqh":
        text = "".join(random.choice("abcdefghijklmnopqrstuvwxyz0123456789") for _ in range(10 + version * 3))
        try:
            add(text, ecc, version=version)
        except segno.DataOverflowError:
            pass   # text se do teto verze s touto ECC nevejde: pripad se vynecha
add("Příliš žluťoučký kůň", "m", mode="byte")


def cpp_string(text):
    # \xNN v C++ pohlti i dalsi hex znaky: za kazdou escape sekvenci se retezec rozdeli ("\xc5" "a").
    quoted = json.dumps(text.encode("utf-8").decode("latin-1"), ensure_ascii=True).replace("\\u00", "\\x")
    return re.sub(r'(\\x[0-9a-f]{2})', r'\1""', quoted)


print("// @component view-tests")
print("// @purpose   Nezavisle QR matice (segno 1.6.6) pro test_qr_decode.cpp; generuje make_qr_decode_fixtures.py.")
print("// @depends   -")
print("#pragma once")
print("")
print("#include <string_view>")
print("")
print("namespace qr_fixtures {")
print("")
print("struct Case {")
print("    std::string_view payload;   // bajty UTF-8")
print("    char             ecc;       // 'L', 'M', 'Q', 'H'")
print("    int              version;")
print("    int              mask;")
print("    std::string_view mode;")
print("    std::string_view rows;      // radky matice za sebou, '1' = tmavy modul")
print("};")
print("")
print("inline constexpr Case kCases[] = {")
for payload, ecc, version, mask, mode, rows in CASES:
    print("    {%s, '%s', %d, %d, \"%s\"," % (cpp_string(payload), ecc, version, mask, mode))
    print("     \"" + "\"\n     \"".join(rows) + "\"},")
print("};")
print("")
print("}  // namespace qr_fixtures")
