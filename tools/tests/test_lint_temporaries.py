"""Tests of the two-temporaries range lint (tools/lint_temporaries.py).

@component tools/tests
@purpose Accessor calls returning a value are reported, reference accessors and single copies are not.
@depends tools
"""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import lint_temporaries  # noqa: E402


class LintTemporaries(unittest.TestCase):
    def test_two_calls_of_value_accessor_are_reported(self):
        text = "int a;\nstd::vector<uint8_t> id(s.pairing().begin(), s.pairing().end());\n"
        self.assertEqual([line for line, _ in lint_temporaries.findings(text)], [2])

    def test_pointer_chain_is_reported(self):
        self.assertEqual(len(lint_temporaries.findings("f(p->q.id().begin(), p->q.id().end());")), 1)

    def test_reference_accessors_and_single_copy_are_clean(self):
        text = ("out.insert(out.end(), sealed.value().begin(), sealed.value().end());\n"
                "out.insert(out.end(), v.asBytes().begin(), v.asBytes().end());\n"
                "const Id16 pairing = s.pairing();\nstd::vector<uint8_t> id(pairing.begin(), pairing.end());\n")
        self.assertEqual(lint_temporaries.findings(text), [])

    def test_different_calls_are_not_a_range_of_one_object(self):
        self.assertEqual(lint_temporaries.findings("f(a().begin(), b().end());"), [])


if __name__ == "__main__":
    unittest.main()
