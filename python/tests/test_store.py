"""Testy zapisu a cteni artefaktu.

@component artifact-python-tests
@purpose Test atomickeho zapisu (poradi, selhani, uklid, nezmenena priloha), konzistentniho cteni a uplne kontroly.
@depends artifact-python
"""
import os
import tempfile
import unittest
from unittest import mock

import numpy as np

import ithaca_artifact as ia
from ithaca_artifact import store


def step_header(counter: int, status: str = ia.DRAFT) -> ia.Header:
    header = ia.Header(format="ithaca-step", version=1, status=status)
    header.producer.module = "test"
    header.data = {"counter": counter}
    return header


def points(counter: int):
    return ia.json_attachment("points", {"points": np.full((4, 2), counter, dtype="float32")})


class StoreTest(unittest.TestCase):
    def setUp(self):
        self._scratch = tempfile.TemporaryDirectory(prefix="ithaca-artifact-test-")
        self.folder = self._scratch.name
        self.path = os.path.join(self.folder, "step.artifact.json")

    def tearDown(self):
        self._scratch.cleanup()

    def names(self):
        return sorted(os.listdir(self.folder))

    # -- zapis a cteni tam a zpet ------------------------------------------------------------

    def test_round_trip_with_attachments(self):
        written = ia.write(self.path, step_header(1), [points(1), ia.bytes_attachment("image", ".png", b"\x89PNG....")])
        self.assertEqual(written.revision, 1)
        self.assertEqual(written.producer.lib, ia.LIB_VERSION)
        self.assertRegex(written.updated, r"^\d{4}-\d\d-\d\dT\d\d:\d\d:\d\dZ$")
        self.assertRegex(written.fingerprint, r"^r1-[0-9a-f]{8}$")
        self.assertEqual([ref.path for ref in written.files], ["step.r1.points.msgpack", "step.r1.image.png"])
        self.assertEqual(self.names(), ["step.artifact.json", "step.r1.image.png", "step.r1.points.msgpack"])

        self.assertEqual(ia.read_header(self.path), written)
        with ia.open_artifact(self.path) as snapshot:
            self.assertEqual(snapshot.header, written)
            body = ia.read_json_attachment(snapshot, "points", arrays=True)
            self.assertEqual(body["points"].dtype, np.dtype("float32"))
            np.testing.assert_array_equal(body["points"], np.full((4, 2), 1, dtype="float32"))
            self.assertEqual(ia.read_attachment_bytes(snapshot, "image"), b"\x89PNG....")
            raw = ia.read_json_attachment(snapshot, "points")
            self.assertEqual(raw["points"]["dtype"], "float32")
            self.assertEqual(raw["points"]["shape"], [4, 2])
            with self.assertRaises(ia.ArtifactError) as caught:
                ia.read_json_attachment(snapshot, "image")
            self.assertEqual(caught.exception.code, ia.UNSUPPORTED)
            with self.assertRaises(ia.ArtifactError) as caught:
                ia.read_attachment_bytes(snapshot, "missing")
            self.assertEqual(caught.exception.code, ia.NOT_FOUND)
        self.assertEqual(ia.validate(self.path, "ithaca-step").revision, 1)

    def test_input_header_is_not_modified_and_can_be_reused(self):
        header = step_header(1)
        ia.write(self.path, header)
        self.assertEqual((header.revision, header.fingerprint, header.updated, header.files), (0, "", "", []))
        self.assertEqual(ia.write(self.path, header).revision, 2)

    def test_header_named_plain_json_and_bare_file_name(self):
        path = os.path.join(self.folder, "eye.json")
        written = ia.write(path, step_header(1), [points(1)])
        self.assertEqual(written.files[0].path, "eye.r1.points.msgpack")
        previous = os.getcwd()
        os.chdir(self.folder)
        try:
            ia.write("bare.artifact.json", step_header(1), [points(1)])
            self.assertTrue(os.path.isfile("bare.r1.points.msgpack"))
            with ia.open_artifact("bare.artifact.json") as snapshot:
                self.assertEqual(len(snapshot.files), 1)
        finally:
            os.chdir(previous)

    # -- poradi zapisu a selhani ---------------------------------------------------------------

    def test_write_order_attachments_then_header_then_cleanup(self):
        ia.write(self.path, step_header(1), [points(1)])
        ia.write(self.path, step_header(2), [points(2)])
        log = []
        real_replace, real_remove = os.replace, os.remove

        def replace(source, target):
            log.append("commit " + os.path.basename(target))
            real_replace(source, target)

        def remove(path):
            log.append("remove " + os.path.basename(path))
            real_remove(path)

        with mock.patch.object(store.os, "replace", replace), mock.patch.object(store.os, "remove", remove):
            ia.write(self.path, step_header(3), [points(3), ia.bytes_attachment("image", ".png", b"abc")])
        self.assertEqual(log, ["commit step.r3.points.msgpack", "commit step.r3.image.png", "commit step.artifact.json",
                               "remove step.r1.points.msgpack"])
        # Zustava nova a predchozi revize.
        self.assertEqual(self.names(), ["step.artifact.json", "step.r2.points.msgpack", "step.r3.image.png", "step.r3.points.msgpack"])

    def test_failed_header_commit_keeps_the_previous_revision(self):
        before = ia.write(self.path, step_header(1), [points(1)])
        real_replace = os.replace

        def failing(source, target):
            if target.endswith(".artifact.json"):
                raise OSError("disk full")
            real_replace(source, target)

        with mock.patch.object(store.os, "replace", failing):
            with self.assertRaises(ia.ArtifactError) as caught:
                ia.write(self.path, step_header(2), [points(2)])
        self.assertEqual(caught.exception.code, ia.IO)
        self.assertEqual(ia.validate(self.path), before)
        self.assertNotIn("step.artifact.json.tmp", self.names())
        # Osirela priloha revize 2 nevadi: dalsi zapis dostane cislo 3 a uklidi ji.
        self.assertIn("step.r2.points.msgpack", self.names())
        after = ia.write(self.path, step_header(3), [points(3)])
        self.assertEqual(after.revision, 3)
        self.assertEqual(self.names(), ["step.artifact.json", "step.r1.points.msgpack", "step.r3.points.msgpack"])

    def test_failed_attachment_keeps_the_previous_revision(self):
        before = ia.write(self.path, step_header(1), [points(1)])

        def broken(writer):
            writer.write(b"half")
            raise ia.ArtifactError(ia.IO, "source vanished")

        with self.assertRaises(ia.ArtifactError) as caught:
            ia.write(self.path, step_header(2), [points(2), ia.Attachment("extra", ".bin", broken)])
        self.assertEqual(caught.exception.message, "attachment 'extra': source vanished")
        self.assertEqual(ia.validate(self.path), before)
        self.assertFalse(any(name.endswith(".tmp") for name in self.names()))

    def test_damaged_header_does_not_block_writing(self):
        ia.write(self.path, step_header(1), [points(1)])
        ia.write(self.path, step_header(2), [points(2)])
        with open(self.path, "w") as handle:
            handle.write("{ broken")
        written = ia.write(self.path, step_header(3), [points(3)])
        self.assertEqual(written.revision, 3)   # odvozeno ze jmen priloh ve slozce
        ia.validate(self.path)

    # -- nezmenena priloha -------------------------------------------------------------------

    def test_unchanged_attachment_is_not_rewritten(self):
        first = ia.write(self.path, step_header(1), [points(7)])
        second = ia.write(self.path, step_header(2), [points(7)])
        self.assertEqual(second.revision, 2)
        self.assertEqual(second.files[0].path, "step.r1.points.msgpack")
        self.assertEqual(second.files[0].fingerprint, first.files[0].fingerprint)
        self.assertNotEqual(second.fingerprint, first.fingerprint)   # revize a data se zmenily
        self.assertEqual(self.names(), ["step.artifact.json", "step.r1.points.msgpack"])
        third = ia.write(self.path, step_header(3), [points(8)])
        self.assertEqual(third.files[0].path, "step.r3.points.msgpack")

    def test_same_content_key_skips_the_write_function(self):
        calls = []

        def content(writer):
            calls.append(1)
            writer.write(b"canvas")

        ia.write(self.path, step_header(1), [ia.Attachment("canvas", ".bin", content, key="v1")])
        second = ia.write(self.path, step_header(2), [ia.Attachment("canvas", ".bin", content, key="v1")])
        self.assertEqual(len(calls), 1)
        self.assertEqual((second.files[0].path, second.files[0].key), ("step.r1.canvas.bin", "v1"))
        third = ia.write(self.path, step_header(3), [ia.Attachment("canvas", ".bin", content, key="v2")])
        self.assertEqual(len(calls), 2)
        # Stejny obsah pod novym klicem: soubor zustava, klic v hlavicce je novy.
        self.assertEqual((third.files[0].path, third.files[0].key), ("step.r1.canvas.bin", "v2"))

    # -- kontrola vstupu ---------------------------------------------------------------------

    def test_invalid_arguments_are_rejected_before_anything_is_written(self):
        def bad(header, attachments=()):
            with self.assertRaises(ia.ArtifactError) as caught:
                ia.write(self.path, header, attachments)
            self.assertEqual(caught.exception.code, ia.INVALID_ARGUMENT)
            return caught.exception.message

        self.assertIn("format is empty", bad(ia.Header(version=1)))
        self.assertIn("version must be 1 or more", bad(ia.Header(format="x", version=0)))
        self.assertIn("must be a JSON object", bad(ia.Header(format="x", version=1, data=[1])))
        self.assertIn("NaN and infinity", bad(ia.Header(format="x", version=1, data={"x": float("nan")})))
        self.assertIn("is not a string", bad(ia.Header(format="x", version=1, data={1: 2})))
        self.assertIn("too large for the header", bad(ia.Header(format="x", version=1, data={"x": "a" * 600000})))
        self.assertIn("invalid attachment name", bad(step_header(1), [ia.bytes_attachment("a/b", ".bin", b"")]))
        self.assertIn("invalid attachment name", bad(step_header(1), [ia.bytes_attachment("", ".bin", b"")]))
        self.assertIn("invalid attachment extension", bad(step_header(1), [ia.bytes_attachment("a", "bin", b"")]))
        self.assertIn("is repeated", bad(step_header(1), [points(1), points(2)]))
        self.assertIn("has no write function", bad(step_header(1), [ia.Attachment("a", ".bin", None)]))
        self.assertEqual(self.names(), [])

    def test_numpy_scalars_in_data_are_stored_as_plain_numbers(self):
        header = step_header(1)
        header.data = {"count": np.int64(5), "error": np.float32(0.5)}
        written = ia.write(self.path, header)
        self.assertEqual(written.data, {"count": 5, "error": 0.5})
        self.assertEqual(ia.validate(self.path).data, {"count": 5, "error": 0.5})

    # -- cteni a kontrola ---------------------------------------------------------------------

    def test_errors_of_reading(self):
        with self.assertRaises(ia.ArtifactError) as caught:
            ia.read_header(self.path)
        self.assertEqual(caught.exception.code, ia.NOT_FOUND)
        ia.write(self.path, step_header(1), [points(1)])
        os.remove(os.path.join(self.folder, "step.r1.points.msgpack"))
        with self.assertRaises(ia.ArtifactError) as caught:
            ia.open_artifact(self.path)
        self.assertEqual(caught.exception.code, ia.NOT_FOUND)
        self.assertIn("step.r1.points.msgpack", caught.exception.message)
        with open(self.path, "wb") as handle:
            handle.write(b" " * (ia.HEADER_SIZE_LIMIT + 1))
        with self.assertRaises(ia.ArtifactError) as caught:
            ia.read_header(self.path)
        self.assertIn("artifact header is too large", caught.exception.message)

    def test_validate_detects_damage(self):
        ia.write(self.path, step_header(1), [points(1)])
        attachment = os.path.join(self.folder, "step.r1.points.msgpack")
        with open(attachment, "r+b") as handle:
            handle.seek(-1, os.SEEK_END)
            handle.write(b"\x7f")
        with self.assertRaises(ia.ArtifactError) as caught:
            ia.validate(self.path)
        self.assertIn("is damaged: fingerprint", caught.exception.message)
        with open(attachment, "ab") as handle:
            handle.write(b"x")
        with self.assertRaises(ia.ArtifactError) as caught:
            ia.open_artifact(self.path)
        self.assertIn("the header says", caught.exception.message)

    def test_validate_detects_a_changed_header(self):
        ia.write(self.path, step_header(1))
        with open(self.path, encoding="utf-8") as handle:
            text = handle.read()
        with open(self.path, "w", encoding="utf-8") as handle:
            handle.write(text.replace('"counter": 1', '"counter": 2'))
        with self.assertRaises(ia.ArtifactError) as caught:
            ia.validate(self.path)
        self.assertIn("artifact header was changed after writing", caught.exception.message)
        with self.assertRaises(ia.ArtifactError) as caught:
            ia.validate(self.path, "ithaca-other")
        self.assertIn("expected 'ithaca-other'", caught.exception.message)

    def test_reader_retries_when_the_writer_cleaned_up_its_revision(self):
        ia.write(self.path, step_header(1), [points(1)])
        real_read_header = store.read_header
        state = {"calls": 0}

        def read_then_write_twice(path):
            header = real_read_header(path)
            state["calls"] += 1
            if state["calls"] == 1:
                # Zapisovatel postoupi o dve revize presne mezi ctenim hlavicky a priloh.
                ia.write(self.path, step_header(2), [points(2)])
                ia.write(self.path, step_header(3), [points(3)])
            return header

        with mock.patch.object(store, "read_header", read_then_write_twice):
            with ia.open_artifact(self.path) as snapshot:
                self.assertEqual(snapshot.header.revision, 3)
                body = ia.read_json_attachment(snapshot, "points", arrays=True)
                self.assertTrue(np.all(body["points"] == 3))

    def test_open_snapshot_survives_later_writes(self):
        ia.write(self.path, step_header(1), [points(1)])
        with ia.open_artifact(self.path) as snapshot:
            for counter in (2, 3, 4):
                ia.write(self.path, step_header(counter), [points(counter)])
            if os.name != "nt":   # na Windows otevreny soubor smazat nejde, uklid ho necha
                self.assertNotIn("step.r1.points.msgpack", self.names())
            body = ia.read_json_attachment(snapshot, "points", arrays=True)
            self.assertTrue(np.all(body["points"] == 1))


if __name__ == "__main__":
    unittest.main()
