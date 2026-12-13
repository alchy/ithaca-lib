"""Testy nad spolecnymi testovacimi soubory.

@component artifact-python-tests
@purpose Python cte sadu zapsanou C++, sada zapsana Pythonem odpovida dnesnimu modulu, obe sady jsou bajtove shodne a prikazova radka vypisuje totez co nastroj v C++.
@depends artifact-python
"""
import filecmp
import io
import os
import subprocess
import tempfile
import unittest

import numpy as np

import fixture_set
import ithaca_artifact as ia

ROOT = os.environ.get("ITHACA_LIB_ROOT") or os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
FIXTURES = os.path.join(ROOT, "tests", "fixtures", "artifact")
CPP_SET = os.path.join(FIXTURES, "cpp")
PYTHON_SET = os.path.join(FIXTURES, "python")
# Nastroj prikazove radky v C++ (nastavuje CTest); bez nej se porovnani vypisu preskoci.
CPP_TOOL = os.environ.get("ITHACA_ARTIFACT_TOOL", "")


def lf(output: bytes) -> bytes:
    """Vystup programu C++ s konci radku LF. Na Windows pise program na stdout a stderr v textovem
    rezimu (CRLF); nastroj v Pythonu se tu vola v procesu a pise do StringIO (LF)."""
    return output.replace(b"\r\n", b"\n")


def run_python_cli(command: str, path: str):
    out, err = io.StringIO(), io.StringIO()
    code = ia.run_cli([command, path], out, err)
    return code, out.getvalue(), err.getvalue()


class FixturesTest(unittest.TestCase):
    def assert_same_folders(self, left: str, right: str):
        names = sorted(os.listdir(left))
        self.assertEqual(names, sorted(os.listdir(right)))
        self.assertTrue(names)
        for name in names:
            self.assertTrue(filecmp.cmp(os.path.join(left, name), os.path.join(right, name), shallow=False), name)

    def test_python_set_in_the_repository_matches_what_the_module_writes_today(self):
        with tempfile.TemporaryDirectory(prefix="ithaca-fixtures-") as scratch:
            fresh = os.path.join(scratch, "set")
            fixture_set.generate(fresh)
            self.assert_same_folders(fresh, PYTHON_SET)

    def test_cpp_set_is_byte_identical_to_the_python_set(self):
        self.assert_same_folders(CPP_SET, PYTHON_SET)

    def test_python_validates_every_artifact_of_both_sets(self):
        for folder in (CPP_SET, PYTHON_SET):
            for name in fixture_set.HEADER_NAMES:
                path = os.path.join(folder, name)
                header = ia.validate(path)
                self.assertEqual(header.updated, fixture_set.FIXED_UPDATED)
                self.assertEqual(header.producer.lib, "fixture")
                # Text hlavicky, ktery by Python zapsal, je bajtove stejny jako soubor zapsany C++.
                with open(path, "rb") as handle:
                    self.assertEqual(ia.header_text(header).encode("utf-8"), handle.read(), path)

    def test_header_values_written_by_cpp(self):
        header = ia.read_header(os.path.join(CPP_SET, "scalars.artifact.json"))
        self.assertEqual((header.format, header.status, header.files), ("ithaca-fixture-scalars", ia.FINAL, []))
        data = header.data
        self.assertEqual(data["int_big"], 2 ** 64 - 1)
        self.assertEqual(data["int_min"], -(2 ** 63))
        self.assertEqual(data["control"], "\x01\x1f\x7f")
        self.assertEqual(data["emoji"], "\U0001F642")
        self.assertEqual(data["text"], "Příliš žluťoučký kůň \"x\" \\ /\n\t")
        self.assertEqual(data["floats"], [0.1, 0.5, -0.0, 1.8, 1e-7, 1e15, 1e16, 123456.789, 1e-5, 0.0001, 1.5e300, 5e-324,
                                          1.7976931348623157e308, 100.0, 2.5e-10, 9007199254740992.0, 0.30000000000000004,
                                          1.0 / 3.0])
        self.assertEqual(str(data["floats"][2]), "-0.0")
        self.assertEqual(data["klíč"], 1)
        canonical = ia.canonical_json(data)
        self.assertIn('"floats":[0.1,0.5,-0.0,1.8,1e-07,1e+15,1e+16,123456.789,1e-05,0.0001,1.5e+300,5e-324,'
                      '1.7976931348623157e+308,100.0,2.5e-10,9.007199254740992e+15,0.30000000000000004,0.3333333333333333]',
                      canonical)
        self.assertTrue(canonical.startswith('{"Z":0,"a":0,"control":"\\u0001\\u001f\x7f",'))
        # Stejne hodnoty hlida test v C++ (tests/artifact/test_fixtures.cpp).
        self.assertEqual(ia.hash_bytes(canonical.encode("utf-8")), "98aa9914")
        self.assertEqual(header.fingerprint, "r1-98aa9914")

    def test_attachment_written_by_cpp_all_dtypes_and_number_limits(self):
        with ia.open_artifact(os.path.join(CPP_SET, "arrays.artifact.json")) as snapshot:
            self.assertEqual((snapshot.header.status, snapshot.header.version), (ia.DRAFT, 2))
            raw = ia.read_attachment_bytes(snapshot, "all")
            body = ia.read_json_attachment(snapshot, "all", arrays=True)
        expected = fixture_set.arrays_body()
        # Python zapise stejny obsah stejnymi bajty.
        self.assertEqual(ia.packb(expected), raw)
        self.assertEqual(sorted(body), sorted(expected))
        for name in ia.DTYPE_NAMES + ("empty", "scalar"):
            self.assertEqual(body[name].dtype, expected[name].dtype, name)
            self.assertEqual(body[name].shape, expected[name].shape, name)
            np.testing.assert_array_equal(body[name], expected[name], err_msg=name)   # NaN na stejnem miste se rovna
        self.assertEqual(body["empty"].shape, (0, 3))
        self.assertEqual(body["scalar"].shape, ())
        self.assertTrue(np.signbit(body["float32"][0, 1]))
        self.assertEqual(body["ints"], expected["ints"])
        self.assertEqual(body["strings"], expected["strings"])
        self.assertEqual(body["blob"], expected["blob"])
        self.assertEqual(body["blob_empty"], b"")
        self.assertEqual(body["nested"], expected["nested"])
        self.assertEqual(body["map16"], expected["map16"])
        floats = body["floats"]
        self.assertEqual(floats[:2] + floats[3:], expected["floats"][:2] + expected["floats"][3:])
        self.assertNotEqual(floats[2], floats[2])   # NaN
        self.assertEqual(str(floats[5]), "-0.0")

    def test_unchanged_attachments_keep_the_revision_they_were_written_in(self):
        for folder in (CPP_SET, PYTHON_SET):
            with ia.open_artifact(os.path.join(folder, "multi.artifact.json")) as snapshot:
                header = snapshot.header
                self.assertEqual((header.revision, header.status), (3, ia.FINAL))
                self.assertEqual([ref.path for ref in header.files],
                                 ["multi.r1.mesh.msgpack", "multi.r3.weights.msgpack", "multi.r1.preview.png", "multi.r2.notes.txt"])
                self.assertEqual(header.files[0].key, "mesh-v1")
                self.assertEqual(ia.read_attachment_bytes(snapshot, "notes"), b"second version\n")
                weights = ia.read_json_attachment(snapshot, "weights", arrays=True)
                self.assertEqual(weights["step"], 3)
                self.assertEqual(weights["values"].tolist(), [[1.5, 1.0, 1.5], [2.0, 2.5, 3.0]])
            self.assertFalse(os.path.exists(os.path.join(folder, "multi.r1.weights.msgpack")))

    def test_inputs_with_fingerprints(self):
        for folder in (CPP_SET, PYTHON_SET):
            derived = ia.read_header(os.path.join(folder, "derived.artifact.json"))
            arrays = ia.read_header(os.path.join(folder, "arrays.artifact.json"))
            multi = ia.read_header(os.path.join(folder, "multi.artifact.json"))
            scalars = ia.read_header(os.path.join(folder, "scalars.artifact.json"))
            self.assertEqual([ref.role for ref in derived.inputs], ["arrays", "multi"])
            self.assertEqual(derived.inputs[0].fingerprint, arrays.fingerprint)
            self.assertEqual(derived.inputs[1].revision, 3)
            self.assertEqual(ia.freshness(derived, {"arrays": arrays, "multi": multi}), ia.FRESH)
            self.assertEqual(ia.freshness(derived, {"arrays": scalars, "multi": multi}), ia.INVALID)
            self.assertEqual(ia.freshness(derived, {"arrays": arrays}), ia.STALE)

    @unittest.skipUnless(CPP_TOOL, "ITHACA_ARTIFACT_TOOL is not set (the C++ tool is built by CMake)")
    def test_command_line_prints_the_same_as_the_cpp_tool(self):
        for name in fixture_set.HEADER_NAMES:
            path = os.path.join(CPP_SET, name)
            for command in ("dump", "header", "verify"):
                cpp = subprocess.run([CPP_TOOL, command, path], capture_output=True)
                code, out, err = run_python_cli(command, path)
                self.assertEqual(code, cpp.returncode, (command, name))
                self.assertEqual(out.encode("utf-8"), lf(cpp.stdout), (command, name))
                self.assertEqual(err.encode("utf-8"), lf(cpp.stderr), (command, name))
                self.assertEqual(code, 0)
        # Chybove stavy: stejny navratovy kod; u spatneho pouziti i stejny text.
        missing = os.path.join(CPP_SET, "missing.artifact.json")
        for command in ("dump", "header", "verify"):
            cpp = subprocess.run([CPP_TOOL, command, missing], capture_output=True)
            self.assertEqual(run_python_cli(command, missing)[0], cpp.returncode)
            self.assertEqual(cpp.returncode, 1)
        cpp = subprocess.run([CPP_TOOL, "explode", missing], capture_output=True)
        code, out, err = run_python_cli("explode", missing)
        self.assertEqual((code, err.encode("utf-8")), (cpp.returncode, lf(cpp.stderr)))
        cpp = subprocess.run([CPP_TOOL], capture_output=True)
        out, err = io.StringIO(), io.StringIO()
        self.assertEqual((ia.run_cli([], out, err), err.getvalue().encode("utf-8")), (cpp.returncode, lf(cpp.stderr)))

    @unittest.skipUnless(CPP_TOOL, "ITHACA_ARTIFACT_TOOL is not set (the C++ tool is built by CMake)")
    def test_cpp_agrees_on_the_fingerprint_of_thousands_of_random_numbers(self):
        # Kanonicky zapis cisla musi vyjit v C++ i v Pythonu stejne pro KAZDOU hodnotu, jinak by
        # nesedel otisk hlavicky. Nahodne bity, male (subnormalni) hodnoty, mocniny dvou a jejich
        # sousede (tam se nejkratsi zapis hleda nejhur) a hranice rozlozeni cislic.
        rng = np.random.default_rng(20261206)
        bits = rng.integers(0, 2 ** 64, size=4000, dtype=np.uint64)
        values = [float(x) for x in bits.view(np.float64) if np.isfinite(x)]
        values += [float(x) for x in rng.integers(1, 2 ** 52, size=300, dtype=np.uint64).view(np.float64)]   # subnormalni
        for exponent in range(-1074, 1024, 7):
            power = 2.0 ** exponent
            values += [power, float(np.nextafter(power, 0.0)), float(np.nextafter(power, np.inf))]
        for exponent in range(-30, 31):
            values += [10.0 ** exponent, float(np.nextafter(10.0 ** exponent, 0.0)), float(np.nextafter(10.0 ** exponent, np.inf)),
                       -(10.0 ** exponent), 9.999999999999999 * 10.0 ** exponent]
        values += [float(x) for x in rng.random(500)] + [float(x) for x in rng.normal(0.0, 1e6, 500)]
        self.assertGreater(len(values), 6000)

        with tempfile.TemporaryDirectory(prefix="ithaca-fixtures-") as scratch:
            path = os.path.join(scratch, "numbers.artifact.json")
            header = ia.Header(format="ithaca-fixture-numbers", version=1, data={"values": values})
            written = ia.write(path, header)
            cpp = subprocess.run([CPP_TOOL, "verify", path], capture_output=True, text=True)
            self.assertEqual(cpp.returncode, 0, cpp.stderr)   # C++ prepocital stejny otisk
            # A vypis hlavicky (kanonicky text vsech cisel) je bajtove stejny.
            cpp = subprocess.run([CPP_TOOL, "header", path], capture_output=True)
            code, out, err = run_python_cli("header", path)
            self.assertEqual((code, out.encode("utf-8")), (0, lf(cpp.stdout)))
            self.assertEqual(ia.read_header(path).data["values"], written.data["values"])

    def test_command_line_runs_as_a_module(self):
        import sys
        path = os.path.join(PYTHON_SET, "multi.artifact.json")
        result = subprocess.run([sys.executable, "-B", "-m", "ithaca_artifact", "verify", path], capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stdout, "OK %s: ithaca-fixture-multi v1, revision 3, final, 4 attachment(s), 237 bytes\n" % path)


if __name__ == "__main__":
    unittest.main()
