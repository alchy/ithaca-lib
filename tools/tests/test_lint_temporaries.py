"""Tests of the two-temporaries range lint (tools/lint_temporaries.py).

@component tools/tests
@purpose Ranges over two equal call chains are reported in every covered form unless every call is an allowed accessor; single copies and mismatched pairs are not.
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

    def test_call_with_arguments_is_reported(self):
        self.assertEqual(len(lint_temporaries.findings("f(s.part(1, g(2)).begin(), s.part(1, g(2)).end());")), 1)

    def test_chained_calls_are_reported(self):
        self.assertEqual(len(lint_temporaries.findings("f(a.b().c().begin(), a.b().c().end());")), 1)
        self.assertEqual(len(lint_temporaries.findings("f(a->b(x).c().begin(), a->b(x).c().end());")), 1)

    def test_std_begin_end_is_reported(self):
        self.assertEqual(len(lint_temporaries.findings("f(std::begin(s.id()), std::end(s.id()));")), 1)
        self.assertEqual(len(lint_temporaries.findings("f(std::cbegin(s.id()), std::cend(s.id()));")), 1)

    def test_c_r_variants_with_matching_end_are_reported(self):
        for prefix in ("c", "r", "cr"):
            with self.subTest(prefix=prefix):
                text = f"f(s.id().{prefix}begin(), s.id().{prefix}end());"
                self.assertEqual(len(lint_temporaries.findings(text)), 1)

    def test_mismatched_variants_are_not_a_range(self):
        self.assertEqual(lint_temporaries.findings("f(s.id().begin(), s.id().rend());"), [])
        self.assertEqual(lint_temporaries.findings("f(std::begin(s.id()), std::cend(s.id()));"), [])

    def test_whitespace_around_operators_is_reported(self):
        text = "f(s . id ( ) . begin ( ) ,\n  s.id().end());\nf(p -> q() .begin(),p->q().end());"
        self.assertEqual([line for line, _ in lint_temporaries.findings(text)], [1, 3])

    def test_different_arguments_are_not_a_range_of_one_object(self):
        self.assertEqual(lint_temporaries.findings("f(s.part(1).begin(), s.part(2).end());"), [])

    def test_chain_of_allowed_accessors_is_clean(self):
        self.assertEqual(lint_temporaries.findings("f(r.value().view().begin(), r.value().view().end());"), [])
        self.assertEqual(lint_temporaries.findings("f(std::begin(j.at(\"k\")), std::end(j.at(\"k\")));"), [])
        self.assertEqual(lint_temporaries.findings("f(j.at(g(1)).at(0).begin(), j.at(g(1)).at(0).end());"), [])

    def test_allowed_accessor_after_a_by_value_call_is_reported(self):
        # every top-level call must be allowed: value(), view() and at() of a returned copy dangle
        for text in ("f(r.load().value().begin(), r.load().value().end());",
                     "f(x.load().value().begin(), x.load().value().end());",
                     "f(s.secret().view().begin(), s.secret().view().end());",
                     "f(std::begin(parse(t).at(0)), std::end(parse(t).at(0)));"):
            with self.subTest(text=text):
                self.assertEqual(len(lint_temporaries.findings(text)), 1)

    def test_long_token_runs_are_fast(self):
        import time
        start = time.monotonic()
        for text in ("a" * 20000, "a." * 10000 + "b", "f()." * 5000 + "x", "a::" * 10000 + "b"):
            self.assertEqual(lint_temporaries.findings(text), [])
        self.assertLess(time.monotonic() - start, 5.0)


if __name__ == "__main__":
    unittest.main()
