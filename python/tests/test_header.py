"""Testy hlavicky artefaktu.

@component artifact-python-tests
@purpose Test rozboru hlavicky, chyb s jasnym textem (verze formatu, chybejici pole), otisku obsahu a aktualnosti.
@depends artifact-python
"""
import json
import os
import re
import unittest

import ithaca_artifact as ia

MINIMAL = {"artifact": 1, "format": "ithaca-eye-fit", "version": 2, "revision": 57, "status": "draft",
           "fingerprint": "r57-00000000"}


def text_of(**changes) -> str:
    fields = dict(MINIMAL)
    for key, value in changes.items():
        if value is None:
            fields.pop(key, None)
        else:
            fields[key] = value
    return json.dumps(fields)


class HeaderTest(unittest.TestCase):
    def assert_format_error(self, text, fragment):
        with self.assertRaises(ia.ArtifactError) as caught:
            ia.parse_header(text)
        self.assertEqual(caught.exception.code, ia.FORMAT)
        self.assertIn(fragment, caught.exception.message)

    def test_minimal_header(self):
        header = ia.parse_header(text_of())
        self.assertEqual((header.format, header.version, header.revision, header.status), ("ithaca-eye-fit", 2, 57, ia.DRAFT))
        self.assertEqual((header.inputs, header.files, header.data), ([], [], {}))

    def test_full_header_and_unknown_fields_are_ignored(self):
        text = text_of(status="final", updated="2026-12-06T10:21:44Z", extra_field=[1, 2],
                       producer={"module": "eye", "module_version": "0.3.0", "app": "ithaca-editor", "lib": "0.1.0", "x": 1},
                       inputs=[{"role": "tracking", "format": "ithaca-head-tracking", "version": 1,
                                "path": "../tracking/tracking.artifact.json", "revision": 17, "fingerprint": "r17-77a0e4d2"}],
                       files=[{"name": "lid_curves", "path": "eye.r57.lid_curves.msgpack", "bytes": 48213,
                               "fingerprint": "c01a55e0", "key": "v3"}],
                       data={"frames_used": 42, "error_px": 1.8})
        header = ia.parse_header(text.encode("utf-8"))
        self.assertEqual(header.status, ia.FINAL)
        self.assertEqual(header.producer.module, "eye")
        self.assertEqual(header.inputs[0].revision, 17)
        self.assertEqual(header.files[0].key, "v3")
        self.assertEqual(header.data, {"frames_used": 42, "error_px": 1.8})

    def test_unknown_header_schema_version_is_a_clear_error(self):
        self.assert_format_error(text_of(artifact=2), "header schema version 2 is not supported (this library reads version 1)")
        self.assert_format_error(text_of(artifact=None), "missing field 'artifact' (this is not an artifact header)")

    def test_missing_and_wrong_fields(self):
        for name in ("format", "version", "revision", "status", "fingerprint"):
            self.assert_format_error(text_of(**{name: None}), "missing field '%s'" % name)
        self.assert_format_error(text_of(format=""), "field 'format' is empty")
        self.assert_format_error(text_of(format=5), "field 'format' must be a string")
        self.assert_format_error(text_of(version=0), "field 'version' must be 1 or more")
        self.assert_format_error(text_of(version=1.5), "field 'version' must be a non-negative integer")
        self.assert_format_error(text_of(version=True), "field 'version' must be a non-negative integer")
        self.assert_format_error(text_of(revision=0), "field 'revision' must be 1 or more")
        self.assert_format_error(text_of(revision=-1), "field 'revision' must be a non-negative integer")
        self.assert_format_error(text_of(status="done"), "field 'status' must be \"draft\" or \"final\", found \"done\"")
        self.assert_format_error(text_of(data=[1]), "field 'data' must be an object")
        self.assert_format_error(text_of(inputs={}), "field 'inputs' must be an array")
        self.assert_format_error(text_of(files=[1]), "items of 'files' must be objects")
        self.assert_format_error("[1, 2]", "the file is not a JSON object")
        self.assert_format_error("{ not json", "the file is not valid JSON")
        self.assert_format_error(text_of(data={"x": 1}).replace("1}", "NaN}"), "the file is not valid JSON")
        self.assert_format_error(b"\xff\xfe", "the file is not valid JSON")

    def test_every_truncation_is_a_format_error(self):
        text = text_of(data={"a": [1, 2, 3]}, files=[{"name": "a", "path": "x.r1.a.msgpack", "bytes": 1, "fingerprint": "00000000"}])
        for length in range(len(text)):
            with self.assertRaises(ia.ArtifactError) as caught:
                ia.parse_header(text[:length])
            self.assertEqual(caught.exception.code, ia.FORMAT)

    def test_attachment_path_must_be_a_plain_file_name(self):
        for bad in ("../x.msgpack", "sub/x.msgpack", "..", "", "a\\b"):
            files = [{"name": "a", "path": bad, "bytes": 1, "fingerprint": "00000000"}]
            self.assert_format_error(text_of(files=files), "has an invalid path")
        twice = [{"name": "a", "path": "x", "bytes": 1, "fingerprint": "0"}, {"name": "a", "path": "y", "bytes": 1, "fingerprint": "0"}]
        self.assert_format_error(text_of(files=twice), "attachment name 'a' is repeated")

    def test_check_type_messages(self):
        header = ia.parse_header(text_of(version=3))
        ia.check_type(header, "ithaca-eye-fit", 1, 3)
        with self.assertRaises(ia.ArtifactError) as caught:
            ia.check_type(header, "ithaca-eye-fit", 1, 2)
        self.assertEqual(str(caught.exception), "Format: artifact 'ithaca-eye-fit' has format version 3, this program reads versions 1 to 2")
        with self.assertRaises(ia.ArtifactError) as caught:
            ia.check_type(header, "ithaca-head-shape")
        self.assertEqual(caught.exception.message, "artifact has format 'ithaca-eye-fit', expected 'ithaca-head-shape'")

    def test_content_fingerprint_follows_the_specification(self):
        # Priklad z docs/protocols/artifact-header.md, oddil "Otisky".
        header = ia.Header(format="x", version=1, revision=57, data={"frames_used": 42, "error_px": 1.8})
        header.files = [ia.FileRef(name="lid_curves", path="eye.r57.lid_curves.msgpack", bytes=48213, fingerprint="c01a55e0")]
        text = b'lid_curves\nc01a55e0\n48213\n{"error_px":1.8,"frames_used":42}'
        self.assertEqual(ia.content_fingerprint(header), "r57-" + ia.hash_bytes(text))
        self.assertEqual(ia.content_fingerprint(header), "r57-e685b503")
        # Poradi priloh je poradi v hlavicce (neradi se).
        header.files.insert(0, ia.FileRef(name="z", path="eye.r57.z.png", bytes=3, fingerprint="0000000a"))
        text = b'z\n0000000a\n3\nlid_curves\nc01a55e0\n48213\n{"error_px":1.8,"frames_used":42}'
        self.assertEqual(ia.content_fingerprint(header), "r57-" + ia.hash_bytes(text))

    def test_header_text_round_trip_keeps_the_fingerprint(self):
        header = ia.Header(format="ithaca-x", version=1, revision=4, status=ia.FINAL, updated="2026-12-06T10:00:00Z",
                           data={"float": 0.1, "big": 2 ** 64 - 1, "text": "žluť\n", "nested": {"b": [], "a": {}}})
        header.fingerprint = ia.content_fingerprint(header)
        text = ia.header_text(header)
        self.assertTrue(text.startswith('{\n  "artifact": 1,\n  "format": "ithaca-x",\n  "version": 1,\n  "revision": 4,\n'))
        self.assertTrue(text.endswith("\n}\n"))
        parsed = ia.parse_header(text)
        self.assertEqual(parsed, header)
        self.assertEqual(ia.content_fingerprint(parsed), header.fingerprint)

    def test_integer_outside_64_bits_is_read_as_a_float_like_cpp(self):
        header = ia.parse_header(text_of(data={"huge": 2 ** 70}))
        self.assertIsInstance(header.data["huge"], float)

    def test_freshness(self):
        tracking = ia.Header(format="ithaca-head-tracking", version=1, revision=17, fingerprint="r17-aaaaaaaa")
        output = ia.Header(format="ithaca-head-fit", version=1, revision=3)
        output.inputs = [ia.make_input_ref("tracking", "../tracking.artifact.json", tracking)]
        self.assertEqual(ia.freshness(None, {"tracking": tracking}), ia.MISSING)
        self.assertEqual(ia.freshness(output, {"tracking": tracking}), ia.FRESH)
        newer = ia.Header(format="ithaca-head-tracking", version=1, revision=18, fingerprint="r18-bbbbbbbb")
        self.assertEqual(ia.freshness(output, {"tracking": newer}), ia.STALE)
        self.assertEqual(ia.freshness(output, {"tracking": None}), ia.STALE)
        self.assertEqual(ia.freshness(output, {}), ia.STALE)
        self.assertEqual(ia.freshness(output, {"tracking": tracking, "template": tracking}), ia.STALE)
        other = ia.Header(format="ithaca-other", version=1, revision=17, fingerprint="r17-aaaaaaaa")
        self.assertEqual(ia.freshness(output, {"tracking": other}), ia.INVALID)

    def test_library_version_matches_the_cpp_header(self):
        root = os.environ.get("ITHACA_LIB_ROOT") or os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
        with open(os.path.join(root, "include", "ithaca", "core", "version.h"), encoding="utf-8") as handle:
            text = handle.read()
        parts = [re.search(r"#define ITHACA_LIB_VERSION_%s (\d+)" % name, text).group(1) for name in ("MAJOR", "MINOR", "PATCH")]
        self.assertEqual(ia.LIB_VERSION, ".".join(parts))
        self.assertEqual(ia.__version__, ia.LIB_VERSION)


if __name__ == "__main__":
    unittest.main()
