"""Test sdileneho nacitace CFFI (ithaca._cffi_loader).

@component python-core-tests
@purpose Overeni platform_library_name, extract_cdef_between_markers, find_header, find_shared_library a take_c_buffer_bytes bez nutnosti mit sestavenou sdilenou knihovnu.
@depends python-core
"""
from __future__ import annotations

import os
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

# Pridat koren python/ do sys.path, kdyz se test spusti primo.
_PYTHON_ROOT = Path(__file__).resolve().parent.parent
if str(_PYTHON_ROOT) not in sys.path:
    sys.path.insert(0, str(_PYTHON_ROOT))

import ithaca._cffi_loader as loader


class CffiLoaderTests(unittest.TestCase):
    def test_platform_library_name(self):
        with mock.patch.object(sys, "platform", "darwin"):
            self.assertEqual(loader.platform_library_name("ap"), "libap.dylib")
        with mock.patch.object(sys, "platform", "linux"):
            self.assertEqual(loader.platform_library_name("ithaca_gui"), "libithaca_gui.so")
        with mock.patch.object(sys, "platform", "win32"):
            self.assertEqual(loader.platform_library_name("ap"), "ap.dll")
        with self.assertRaises(ValueError):
            loader.platform_library_name("")

    def test_extract_cdef_between_markers(self):
        header = (
            "ignored before\n"
            "/* BEGIN */\n"
            "#define DEMO_VERSION 123\n"
            "#ifndef DEMO_GUARD\n"
            "#define DEMO_GUARD 1\n"
            "typedef struct demo_buf { uint8_t* data; size_t size; } demo_buf;\n"
            "#endif\n"
            "DEMO_API int demo_fn(int x);\n"
            "/* END */\n"
            "ignored after\n"
        )
        cdef = loader.extract_cdef_between_markers(
            header, "/* BEGIN */", "/* END */", strip_macros=("DEMO_API",), strip_preprocessor=True
        )
        self.assertIn("#define DEMO_VERSION 123", cdef)
        self.assertIn("typedef struct demo_buf", cdef)
        self.assertIn("int demo_fn(int x);", cdef)
        self.assertNotIn("DEMO_API", cdef)
        self.assertNotIn("#ifndef", cdef)
        self.assertNotIn("#endif", cdef)
        self.assertNotIn("ignored before", cdef)
        self.assertNotIn("ignored after", cdef)

        with self.assertRaises(ValueError):
            loader.extract_cdef_between_markers(header, "/* NOPE */", "/* END */")

    def test_find_header_priority(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            env_hdr = root / "env.h"
            pkg_dir = root / "pkg"
            pkg_dir.mkdir()
            pkg_hdr = pkg_dir / "demo.h"
            repo_hdr = root / "repo_demo.h"
            for f in (env_hdr, pkg_hdr, repo_hdr):
                f.write_text("/* h */\n", encoding="utf-8")

            with mock.patch.dict(os.environ, {"DEMO_HDR_ENV": str(env_hdr)}):
                self.assertEqual(
                    loader.find_header(
                        env_var="DEMO_HDR_ENV", package_dir=pkg_dir, header_name="demo.h", repo_candidates=(repo_hdr,)
                    ),
                    env_hdr,
                )
            with mock.patch.dict(os.environ, {"DEMO_HDR_ENV": ""}):
                self.assertEqual(
                    loader.find_header(
                        env_var="DEMO_HDR_ENV", package_dir=pkg_dir, header_name="demo.h", repo_candidates=(repo_hdr,)
                    ),
                    pkg_hdr,
                )
                pkg_hdr.unlink()
                self.assertEqual(
                    loader.find_header(
                        env_var="DEMO_HDR_ENV", package_dir=pkg_dir, header_name="demo.h", repo_candidates=(repo_hdr,)
                    ),
                    repo_hdr,
                )
                repo_hdr.unlink()
                with self.assertRaises(FileNotFoundError):
                    loader.find_header(
                        env_var="DEMO_HDR_ENV", package_dir=pkg_dir, header_name="demo.h", repo_candidates=(repo_hdr,)
                    )

    def test_find_shared_library_priority(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            name = loader.platform_library_name("demo")
            override_file = root / "override.lib"
            env_file = root / "env.lib"
            pkg_dir = root / "pkg"
            search_dir = root / "build" / "demo"
            pkg_dir.mkdir()
            search_dir.mkdir(parents=True)
            pkg_file = pkg_dir / name
            search_file = search_dir / name
            for f in (override_file, env_file, pkg_file, search_file):
                f.write_bytes(b"")

            # override ma prednost pred vsim.
            with mock.patch.dict(os.environ, {"DEMO_LIB_ENV": str(env_file)}):
                self.assertEqual(
                    loader.find_shared_library(
                        stem="demo", override=override_file, env_var="DEMO_LIB_ENV", package_dir=pkg_dir, search_dirs=(search_dir,)
                    ),
                    override_file,
                )
                self.assertEqual(
                    loader.find_shared_library(
                        stem="demo", env_var="DEMO_LIB_ENV", package_dir=pkg_dir, search_dirs=(search_dir,)
                    ),
                    env_file,
                )

            with mock.patch.dict(os.environ, {"DEMO_LIB_ENV": ""}):
                self.assertEqual(
                    loader.find_shared_library(
                        stem="demo", env_var="DEMO_LIB_ENV", package_dir=pkg_dir, search_dirs=(search_dir,)
                    ),
                    pkg_file,
                )
                pkg_file.unlink()
                self.assertEqual(
                    loader.find_shared_library(
                        stem="demo", env_var="DEMO_LIB_ENV", package_dir=pkg_dir, search_dirs=(search_dir,)
                    ),
                    search_file,
                )

            with self.assertRaises(FileNotFoundError):
                loader.find_shared_library(stem="demo", override=root / "missing.so")

    def test_take_c_buffer_bytes_always_frees(self):
        class FakeBuf:
            def __init__(self, payload: bytes):
                self.data = payload
                self.size = len(payload)

        class FakeFfi:
            def __init__(self, fail: bool = False):
                self.fail = fail

            def buffer(self, data, size):
                if self.fail:
                    raise RuntimeError("copy failed")
                return data[:size]

        freed = []
        buf = FakeBuf(b"abc123")
        self.assertEqual(loader.take_c_buffer_bytes(FakeFfi(), freed.append, buf), b"abc123")
        self.assertEqual(freed, [buf])

        # Prazdny buffer -> b"", free se stale vola.
        freed.clear()
        empty = FakeBuf(b"")
        self.assertEqual(loader.take_c_buffer_bytes(FakeFfi(), freed.append, empty), b"")
        self.assertEqual(freed, [empty])

        # I pri chybe kopirovani se free zavola.
        freed.clear()
        with self.assertRaises(RuntimeError):
            loader.take_c_buffer_bytes(FakeFfi(fail=True), freed.append, buf)
        self.assertEqual(freed, [buf])


if __name__ == "__main__":
    unittest.main()
