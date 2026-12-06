"""Testy kanonickeho JSON a otisku.

@component artifact-python-tests
@purpose Test kanonickeho zapisu cisel a JSON, otisku CRC-32 a prevodu hodnot na ciste typy JSON.
@depends artifact-python
"""
import os
import tempfile
import unittest

import numpy as np

import ithaca_artifact as ia

# Stejna tabulka je v tests/io/test_hash.cpp - obe implementace musi dat stejny text.
NUMBER_CASES = [
    (0.0, "0.0"), (-0.0, "-0.0"), (1.0, "1.0"), (-1.0, "-1.0"), (0.1, "0.1"), (0.5, "0.5"), (1.8, "1.8"),
    (100.0, "100.0"), (123456.789, "123456.789"), (1e15, "1e+15"), (999999999999999.0, "999999999999999.0"),
    (1e16, "1e+16"), (1.5e20, "1.5e+20"), (0.001, "0.001"), (0.0001, "0.0001"), (0.00001, "1e-05"),
    (1e-7, "1e-07"), (2.5e-10, "2.5e-10"), (1.5e300, "1.5e+300"), (5e-324, "5e-324"),
    (1.7976931348623157e308, "1.7976931348623157e+308"), (0.30000000000000004, "0.30000000000000004"),
    (1.0 / 3.0, "0.3333333333333333"), (9007199254740992.0, "9.007199254740992e+15"), (123456789012345.6, "123456789012345.6"),
    (float("inf"), "null"), (float("-inf"), "null"), (float("nan"), "null"),
]


class CanonicalTest(unittest.TestCase):
    def test_number_table(self):
        for value, expected in NUMBER_CASES:
            self.assertEqual(ia.canonical_number(value), expected, repr(value))

    def test_number_reads_back_to_the_same_value(self):
        rng = np.random.default_rng(7)
        for bits in rng.integers(0, 2 ** 64, size=3000, dtype=np.uint64):
            value = float(np.array([bits], dtype=np.uint64).view(np.float64)[0])
            if value != value or value in (float("inf"), float("-inf")):
                continue
            self.assertEqual(float(ia.canonical_number(value)), value)

    def test_json_one_line_and_sorted_by_utf8_bytes(self):
        value = {"b": [1, 2.5, None, True, False], "a": {}, "Z": [], "é": "x", "aa": {"k": "v"}}
        self.assertEqual(ia.canonical_json(value), '{"Z":[],"a":{},"aa":{"k":"v"},"b":[1,2.5,null,true,false],"é":"x"}')

    def test_json_string_escapes(self):
        self.assertEqual(ia.canonical_json('a"b\\c\n\r\t\b\f\x01\x1f\x7f/žluť🙂'),
                         '"a\\"b\\\\c\\n\\r\\t\\b\\f\\u0001\\u001f\x7f/žluť🙂"')

    def test_json_indented(self):
        value = {"b": [1, {"c": []}], "a": {}}
        self.assertEqual(ia.canonical_json(value, 2), '{\n  "a": {},\n  "b": [\n    1,\n    {\n      "c": []\n    }\n  ]\n}')

    def test_integers_at_64_bit_limits(self):
        self.assertEqual(ia.canonical_json([2 ** 64 - 1, -(2 ** 63)]), "[18446744073709551615,-9223372036854775808]")
        for bad in (2 ** 64, -(2 ** 63) - 1):
            with self.assertRaises(ia.ArtifactError) as caught:
                ia.canonical_json(bad)
            self.assertEqual(caught.exception.code, ia.INVALID_ARGUMENT)

    def test_numpy_scalars_become_plain_numbers(self):
        self.assertEqual(ia.canonical_json({"i": np.int32(5), "f": np.float64(0.5), "g": np.float32(0.5)}), '{"f":0.5,"g":0.5,"i":5}')
        self.assertIs(type(ia.normalize_json(np.int64(3))), int)

    def test_normalize_rejects_what_cpp_cannot_read(self):
        for bad in ({1: "x"}, {"x": float("nan")}, [float("inf")], {"x": b"bytes"}, {"x": object()}, "\ud800"):
            with self.assertRaises(ia.ArtifactError) as caught:
                ia.normalize_json(bad)
            self.assertEqual(caught.exception.code, ia.INVALID_ARGUMENT)

    def test_non_finite_is_null_in_canonical_text(self):
        self.assertEqual(ia.canonical_json([float("nan"), float("inf")]), "[null,null]")

    def test_hash(self):
        self.assertEqual(ia.hash_bytes(b""), "00000000")
        self.assertEqual(ia.hash_bytes(b"123456789"), "cbf43926")   # znama kontrolni hodnota CRC-32
        self.assertEqual(ia.hash_hex(0xAB), "000000ab")
        self.assertEqual(ia.hash_json({"a": 1}), ia.hash_bytes(b'{"a":1}'))

    def test_hash_file(self):
        with tempfile.TemporaryDirectory() as folder:
            path = os.path.join(folder, "big.bin")
            data = bytes(range(256)) * 9000   # vic nez jeden blok 1 MiB
            with open(path, "wb") as handle:
                handle.write(data)
            self.assertEqual(ia.hash_file(path), ia.hash_bytes(data))
            with self.assertRaises(ia.ArtifactError) as caught:
                ia.hash_file(os.path.join(folder, "missing.bin"))
            self.assertEqual(caught.exception.code, ia.NOT_FOUND)


if __name__ == "__main__":
    unittest.main()
