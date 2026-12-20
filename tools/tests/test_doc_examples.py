"""Testy kontroly prikladu v dokumentaci (tools/doc_examples.py).

@component tools/tests
@purpose Testy vytahovani bloku kodu z Markdownu, direktiv doc-check a prekladu uryvku.
@depends tools
"""

import shutil
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import doc_examples  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent.parent
HAS_CXX = shutil.which("c++") is not None
HAS_CC = shutil.which("cc") is not None


def blocks_of(text):
    with tempfile.TemporaryDirectory() as directory:
        path = Path(directory) / "doc.md"
        path.write_text(text, encoding="utf-8")
        return doc_examples.extract(path)


def check(block):
    return doc_examples.check_block(block, "c++", "cc", [ROOT / "include"])


class ExtractTest(unittest.TestCase):
    def test_languages_and_lines(self):
        blocks = blocks_of("# T\n\n```cpp\nint a;\n```\n\n```text\nx\n```\n\n```python\nx = 1\n```\n")
        self.assertEqual([(b.lang, b.line) for b in blocks], [("cpp", 3), ("python", 11)])
        self.assertEqual(blocks[0].code, "int a;\n")

    def test_indented_fence_in_list(self):
        blocks = blocks_of("- bod:\n\n  ```c\n  int a;\n    int b;\n  ```\n")
        self.assertEqual(len(blocks), 1)
        self.assertEqual(blocks[0].code, "int a;\n  int b;\n")

    def test_skip_directive(self):
        blocks = blocks_of("<!-- doc-check: skip - podpisy -->\n```cpp\nResult<X> f();\n```\n")
        self.assertTrue(blocks[0].skip)
        self.assertIsNone(check(blocks[0]))

    def test_stub_directive(self):
        blocks = blocks_of("<!-- doc-check\nint value;\n-->\n\n```cpp\nvalue = 2;\n```\n")
        self.assertFalse(blocks[0].skip)
        self.assertEqual(blocks[0].stubs, ["int value;"])

    def test_comment_not_directly_before_block_is_ignored(self):
        blocks = blocks_of("<!-- doc-check: skip -->\n\nText.\n\n```cpp\nint a;\n```\n")
        self.assertFalse(blocks[0].skip)


class PythonTest(unittest.TestCase):
    def test_valid_and_invalid(self):
        good, bad = blocks_of("```python\nx = [1, 2]\n```\n\n```python\ndef f(:\n```\n")
        self.assertIsNone(check(good))
        self.assertIn("SyntaxError", check(bad))


@unittest.skipUnless(HAS_CXX and HAS_CC, "chybi prekladac c++/cc")
class CompileTest(unittest.TestCase):
    def test_whole_file(self):
        block = blocks_of("```cpp\n#include <ithaca/core/result.h>\nithaca::Status f() { return ithaca::okStatus(); }\n```\n")[0]
        self.assertIsNone(check(block))

    def test_snippet_with_stubs_and_return_value(self):
        text = ("<!-- doc-check\n#include <ithaca/core/result.h>\nusing namespace ithaca;\nextern Result<int> parsed;\n-->\n"
                "```cpp\nif (!parsed.ok()) return parsed.error();\nint value = parsed.value();\n(void)value;\n```\n")
        self.assertIsNone(check(blocks_of(text)[0]))

    def test_declarations_then_statements(self):
        text = "```cpp\nint twice(int x) {\n    return 2 * x;\n}\n\nint y = twice(2);\n(void)y;\n```\n"
        self.assertIsNone(check(blocks_of(text)[0]))

    def test_undeclared_name_fails(self):
        error = check(blocks_of("```cpp\nmissing_function(1);\n```\n")[0])
        self.assertIsNotNone(error)
        self.assertIn("missing_function", error)

    def test_c_block(self):
        good, bad = blocks_of("```c\n#include <ithaca/ap/ap_c.h>\nap_buffer b = {0};\nap_buffer_free(&b);\n```\n\n"
                              "```c\nap_buffer b = {0};\n```\n")
        self.assertIsNone(check(good))
        self.assertIsNotNone(check(bad))


if __name__ == "__main__":
    unittest.main()
