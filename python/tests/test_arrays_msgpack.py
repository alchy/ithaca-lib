"""Testy poli numpy a zapisu MessagePacku.

@component artifact-python-tests
@purpose Test prevodu pole numpy <-> {dtype, shape, data} a bajtove presneho zapisu MessagePacku (poradi klicu, sirky cisel).
@depends artifact-python
"""
import struct
import unittest

import numpy as np

import ithaca_artifact as ia


class ArraysTest(unittest.TestCase):
    def test_every_dtype_round_trips(self):
        for name in ia.DTYPE_NAMES:
            array = np.arange(24, dtype=name).reshape(2, 3, 4)
            value = ia.array_to_json(array)
            self.assertEqual((value["dtype"], value["shape"]), (name, [2, 3, 4]))
            self.assertEqual(len(value["data"]), 24 * array.dtype.itemsize)
            back = ia.array_from_json({"dtype": name, "shape": [2, 3, 4], "data": bytes(value["data"])})
            self.assertEqual(back.dtype, np.dtype(name))
            np.testing.assert_array_equal(back, array)

    def test_data_is_row_major_little_endian(self):
        array = np.array([[1, 2], [3, 4]], dtype="uint16")
        self.assertEqual(bytes(ia.array_to_json(array)["data"]), b"\x01\x00\x02\x00\x03\x00\x04\x00")
        # Pole ve sloupcovem poradi a big-endian se prevede.
        self.assertEqual(bytes(ia.array_to_json(np.asfortranarray(array))["data"]), b"\x01\x00\x02\x00\x03\x00\x04\x00")
        self.assertEqual(bytes(ia.array_to_json(array.astype(">u2"))["data"]), b"\x01\x00\x02\x00\x03\x00\x04\x00")
        self.assertEqual(ia.array_to_json(array.astype(">u2"))["dtype"], "uint16")
        self.assertEqual(bytes(ia.array_to_json(array[:, 1])["data"]), b"\x02\x00\x04\x00")   # nesouvisly rez

    def test_empty_array_and_scalar(self):
        empty = ia.array_to_json(np.zeros((0, 3), dtype="float32"))
        self.assertEqual((empty["shape"], bytes(empty["data"])), ([0, 3], b""))
        back = ia.array_from_json({"dtype": "float32", "shape": [0, 3], "data": b""})
        self.assertEqual(back.shape, (0, 3))
        scalar = ia.array_to_json(np.array(7, dtype="int32"))
        self.assertEqual((scalar["shape"], bytes(scalar["data"])), ([], b"\x07\x00\x00\x00"))
        self.assertEqual(int(ia.array_from_json({"dtype": "int32", "shape": [], "data": b"\x07\x00\x00\x00"})), 7)

    def test_copy_gives_a_writable_array(self):
        value = {"dtype": "uint8", "shape": [3], "data": b"\x01\x02\x03"}
        self.assertFalse(ia.array_from_json(value).flags.writeable)
        writable = ia.array_from_json(value, copy=True)
        writable[0] = 9
        self.assertEqual(value["data"], b"\x01\x02\x03")

    def test_errors(self):
        for bad in (np.array([True]), np.array([1.0], dtype="float16"), np.array([1j]), np.array(["x"])):
            with self.assertRaises(ia.ArtifactError) as caught:
                ia.array_to_json(bad)
            self.assertEqual(caught.exception.code, ia.INVALID_ARGUMENT)
        for bad in ({"dtype": "float32", "shape": [2], "data": b"123"}, {"dtype": "complex64", "shape": [1], "data": b"12345678"},
                    {"dtype": "uint8", "shape": [-1], "data": b""}, {"dtype": "uint8", "shape": [1]},
                    {"dtype": "uint8", "shape": [1], "data": [1]}):
            with self.assertRaises(ia.ArtifactError) as caught:
                ia.array_from_json(bad)
            self.assertEqual(caught.exception.code, ia.FORMAT)

    def test_decode_arrays_walks_the_document(self):
        document = ia.unpackb(ia.packb({"mesh": {"positions": np.zeros((2, 3), dtype="float32")}, "list": [np.arange(3, dtype="int16")], "n": 1}))
        decoded = ia.decode_arrays(document)
        self.assertEqual(decoded["mesh"]["positions"].shape, (2, 3))
        self.assertEqual(decoded["list"][0].tolist(), [0, 1, 2])
        self.assertEqual(decoded["n"], 1)


class MsgpackTest(unittest.TestCase):
    def test_map_keys_are_sorted_by_utf8_bytes(self):
        self.assertEqual(ia.packb({"b": 1, "a": 2, "Z": 3, "é": 4}),
                         b"\x84\xa1Z\x03\xa1a\x02\xa1b\x01\xa2\xc3\xa9\x04")

    def test_integer_widths(self):
        cases = [(0, "00"), (127, "7f"), (128, "cc80"), (255, "ccff"), (256, "cd0100"), (65535, "cdffff"), (65536, "ce00010000"),
                 (2 ** 32 - 1, "ceffffffff"), (2 ** 32, "cf0000000100000000"), (2 ** 64 - 1, "cfffffffffffffffff"),
                 (-1, "ff"), (-32, "e0"), (-33, "d0df"), (-128, "d080"), (-129, "d1ff7f"), (-32768, "d18000"),
                 (-32769, "d2ffff7fff"), (-2 ** 31, "d280000000"), (-2 ** 31 - 1, "d3ffffffff7fffffff"), (-2 ** 63, "d38000000000000000")]
        for value, expected in cases:
            self.assertEqual(ia.packb(value).hex(), expected, value)
        self.assertEqual(ia.packb(np.int16(-33)).hex(), "d0df")
        for bad in (2 ** 64, -2 ** 63 - 1):
            with self.assertRaises(ia.ArtifactError):
                ia.packb(bad)

    def test_float_is_32_bit_only_when_exact(self):
        self.assertEqual(ia.packb(0.5), b"\xca" + struct.pack(">f", 0.5))
        self.assertEqual(ia.packb(1.0), b"\xca" + struct.pack(">f", 1.0))
        self.assertEqual(ia.packb(-0.0), b"\xca\x80\x00\x00\x00")
        self.assertEqual(ia.packb(3.4028234663852886e38), b"\xca\x7f\x7f\xff\xff")
        self.assertEqual(ia.packb(0.1), b"\xcb" + struct.pack(">d", 0.1))
        self.assertEqual(ia.packb(1e40), b"\xcb" + struct.pack(">d", 1e40))
        self.assertEqual(ia.packb(16777217.0), b"\xcb" + struct.pack(">d", 16777217.0))
        # NaN a nekonecno vzdy jako float 64 (podminka rozsahu u nich neplati).
        self.assertEqual(ia.packb(float("inf")), b"\xcb\x7f\xf0\x00\x00\x00\x00\x00\x00")
        self.assertEqual(ia.packb(float("-inf")), b"\xcb\xff\xf0\x00\x00\x00\x00\x00\x00")
        self.assertEqual(ia.packb(float("nan")), b"\xcb\x7f\xf8\x00\x00\x00\x00\x00\x00")
        self.assertEqual(ia.packb(np.float32(0.1)), b"\xca" + struct.pack(">f", 0.1))

    def test_strings_bytes_and_containers(self):
        self.assertEqual(ia.packb("a" * 31)[:1], b"\xbf")
        self.assertEqual(ia.packb("a" * 32)[:2], b"\xd9\x20")
        self.assertEqual(ia.packb("a" * 256)[:3], b"\xda\x01\x00")
        self.assertEqual(ia.packb(b""), b"\xc4\x00")
        self.assertEqual(ia.packb(b"x" * 255)[:2], b"\xc4\xff")
        self.assertEqual(ia.packb(bytearray(b"x" * 256))[:3], b"\xc5\x01\x00")
        self.assertEqual(ia.packb(memoryview(b"x" * 65536))[:5], b"\xc6\x00\x01\x00\x00")
        self.assertEqual(ia.packb([None, True, False]), b"\x93\xc0\xc3\xc2")
        self.assertEqual(ia.packb((1, 2)), b"\x92\x01\x02")
        self.assertEqual(ia.packb(list(range(16)))[:3], b"\xdc\x00\x10")
        self.assertEqual(ia.packb({"k%02d" % i: i for i in range(16)})[:3], b"\xde\x00\x10")

    def test_numpy_array_is_stored_as_dtype_shape_data(self):
        packed = ia.packb({"a": np.array([1, 2], dtype="uint8")})
        self.assertEqual(packed, b"\x81\xa1a\x83\xa4data\xc4\x02\x01\x02\xa5dtype\xa5uint8\xa5shape\x91\x02")

    def test_round_trip_and_errors(self):
        value = {"text": "žluť", "n": [1, -1, 2 ** 40], "f": [0.5, 0.1], "b": b"\x00\x01", "none": None, "o": {"x": {}}}
        self.assertEqual(ia.unpackb(ia.packb(value)), value)
        for bad in ({1: 2}, {"x": object()}, {"x": {2}}):
            with self.assertRaises(ia.ArtifactError) as caught:
                ia.packb(bad)
            self.assertEqual(caught.exception.code, ia.INVALID_ARGUMENT)
        packed = ia.packb(value)
        for bad in (packed[:-1], packed + b"\x00", b"", b"\xc1"):
            with self.assertRaises(ia.ArtifactError) as caught:
                ia.unpackb(bad)
            self.assertEqual(caught.exception.code, ia.FORMAT)

    def test_nesting_limit_matches_the_cpp_reader(self):
        def nested(levels):
            value = None
            for _ in range(levels):
                value = [value]
            return value
        self.assertEqual(len(ia.packb(nested(200))), 201)   # 200 vnorenych poli C++ jeste precte
        with self.assertRaises(ia.ArtifactError) as caught:
            ia.packb(nested(201))
        self.assertEqual(caught.exception.code, ia.INVALID_ARGUMENT)

    def test_large_block_is_written_without_a_copy(self):
        pieces = []
        block = np.zeros(1 << 20, dtype="uint8")
        ia.pack({"canvas": block}, pieces.append)
        big = [piece for piece in pieces if len(piece) == 1 << 20]
        self.assertEqual(len(big), 1)
        self.assertIsInstance(big[0], memoryview)   # pohled do pameti pole, ne kopie


if __name__ == "__main__":
    unittest.main()
