"""Tests of the `annotations` module."""

import dataclasses
import unittest

from annotations import (
    Annotation,
    CaretRange,
    DiagnosticRow,
    find_annotation_problems,
    find_pairing_problems,
    parse_annotations,
    parse_diagnostic_rows,
)


def _make_row_text(
    message: str,
    line: int = 1,
    begin_column: int = 1,
    end_column: int = 2,
    severity: str = "error",
    code: str = "E30015",
) -> str:
    """Make the text of one row of machine-readable diagnostics, as the compiler
    writes it for a range that begins and ends on the same line of `a.slang`."""
    fields = [code, severity, "a.slang", line, begin_column, line, end_column, message]
    return "\t".join(str(field) for field in fields) + "\n"


def _make_row(
    message: str,
    line: int = 1,
    begin_column: int = 1,
    end_column: int = 2,
    severity: str = "error",
    code: str = "E30015",
) -> DiagnosticRow:
    """Make a row for a range that begins and ends on the same line of
    `a.slang`."""
    return DiagnosticRow(
        code=code,
        severity=severity,
        file_name="a.slang",
        begin_line=line,
        begin_column=begin_column,
        end_line=line,
        end_column=end_column,
        message=message,
    )


class ParsingAnnotations(unittest.TestCase):
    """`parse_annotations` finds the annotations of a test, with the line and
    the columns that the carets of each of them mark."""

    def test_carets_give_the_columns_of_the_annotated_line(self):
        text = "\n".join(
            [
                "int x = undefined;",
                "//CHECK:  ^^^^^^^^^ undefined identifier",
            ]
        )
        self.assertEqual(
            parse_annotations(text, "CHECK"),
            [
                Annotation(
                    "undefined identifier",
                    CaretRange(annotated_line_number=1, begin_column=11, end_column=20),
                )
            ],
        )

    def test_annotation_without_carets_has_no_caret_range(self):
        self.assertEqual(
            parse_annotations("//CHECK: undefined identifier", "CHECK"),
            [Annotation("undefined identifier", None)],
        )

    def test_annotation_can_be_indented(self):
        text = "    int x = y;\n    //CHECK:^ undefined"
        (annotation,) = parse_annotations(text, "CHECK")
        self.assertEqual(
            annotation.caret_range,
            CaretRange(annotated_line_number=1, begin_column=13, end_column=14),
        )

    def test_several_annotations_are_about_the_same_line(self):
        text = "\n".join(
            [
                "f(a, b);",
                "//CHECK: ^ first",
                "//CHECK:    ^ second",
            ]
        )
        first, second = parse_annotations(text, "CHECK")
        self.assertEqual(first.caret_range.annotated_line_number, 1)
        self.assertEqual(second.caret_range.annotated_line_number, 1)

    def test_blank_lines_and_annotation_like_comments_are_not_annotated_lines(self):
        text = "\n".join(
            [
                "f(a, b);",
                "",
                "//OTHER: ^ for another test",
                "//TEST:SIMPLE(diag=CHECK):",
                "//CHECK: ^ for the test",
            ]
        )
        (annotation,) = parse_annotations(text, "CHECK")
        self.assertEqual(annotation.caret_range.annotated_line_number, 1)

    def test_ordinary_comment_is_an_annotated_line(self):
        text = "f(a, b);\n// an ordinary comment\n//CHECK: ^ for the test"
        (annotation,) = parse_annotations(text, "CHECK")
        self.assertEqual(annotation.caret_range.annotated_line_number, 2)

    def test_annotation_above_every_other_line_has_no_annotated_line(self):
        (annotation,) = parse_annotations("//CHECK: ^ nothing above", "CHECK")
        self.assertIsNone(annotation.caret_range.annotated_line_number)

    def test_prefix_must_be_followed_by_a_colon(self):
        self.assertEqual(parse_annotations("//CHECK-NEXT: ^ text", "CHECK"), [])
        self.assertEqual(parse_annotations("//CHECKED ^ text", "CHECK"), [])

    def test_annotation_without_text_is_dropped(self):
        self.assertEqual(
            parse_annotations("int x;\n//CHECK: ^^^\n//CHECK:", "CHECK"), []
        )

    def test_block_comment_holds_one_annotation_on_each_line(self):
        text = "\n".join(
            [
                "if (x == y);",
                "/*CHECK:",
                "^^ an 'if' statement",
                "",
                "           ^ with an empty body",
                "anywhere in the output",
                "*/",
                "next();",
                "//CHECK: ^ later",
            ]
        )
        self.assertEqual(
            parse_annotations(text, "CHECK"),
            [
                Annotation(
                    "an 'if' statement",
                    CaretRange(annotated_line_number=1, begin_column=1, end_column=3),
                ),
                Annotation(
                    "with an empty body",
                    CaretRange(annotated_line_number=1, begin_column=12, end_column=13),
                ),
                Annotation("anywhere in the output", None),
                Annotation(
                    "later",
                    CaretRange(annotated_line_number=8, begin_column=10, end_column=11),
                ),
            ],
        )

    def test_block_comment_of_the_test_does_not_end_on_its_first_line(self):
        text = "\n".join(
            [
                "f();",
                "/*CHECK: ^ not read */",
                "^ first",
                "*/",
            ]
        )
        self.assertEqual(
            parse_annotations(text, "CHECK"),
            [
                Annotation(
                    "first",
                    CaretRange(annotated_line_number=1, begin_column=1, end_column=2),
                )
            ],
        )

    def test_block_comment_of_another_test_is_skipped(self):
        text = "\n".join(
            [
                "f();",
                "/*OTHER:",
                "^ for another test",
                "//CHECK: ^ inside the block of the other test",
                "*/",
                "/*OTHER: ^ on one line */",
                "//CHECK: ^ for the test",
            ]
        )
        self.assertEqual(
            parse_annotations(text, "CHECK"),
            [
                Annotation(
                    "for the test",
                    CaretRange(annotated_line_number=1, begin_column=10, end_column=11),
                )
            ],
        )

    def test_only_the_first_run_of_carets_counts(self):
        (annotation,) = parse_annotations("x;\n//CHECK: ^^ a^b ^ c", "CHECK")
        self.assertEqual(
            annotation.caret_range,
            CaretRange(annotated_line_number=1, begin_column=10, end_column=12),
        )
        self.assertEqual(annotation.expected_text, "a^b ^ c")


class ParsingDiagnosticRows(unittest.TestCase):
    """`parse_diagnostic_rows` finds the rows in the standard error of the
    compiler, and leaves out the rows that the check does not count."""

    def test_line_of_the_format_becomes_a_row(self):
        standard_error = "E30015\terror\ta.slang\t3\t5\t3\t9\tundefined identifier\n"
        self.assertEqual(
            parse_diagnostic_rows(standard_error),
            [
                DiagnosticRow(
                    code="E30015",
                    severity="error",
                    file_name="a.slang",
                    begin_line=3,
                    begin_column=5,
                    end_line=3,
                    end_column=9,
                    message="undefined identifier",
                )
            ],
        )

    def test_message_can_have_tabs(self):
        (row,) = parse_diagnostic_rows(_make_row_text("one\ttwo"))
        self.assertEqual(row.message, "one\ttwo")

    def test_lines_of_another_format_are_ignored(self):
        standard_error = "".join(
            [
                "note: some other text\n",
                "error[E30015]: a diagnostic in the readable form\n",
                "E30015\terror\ttoo few fields\n",
                "\n",
                _make_row_text("the only row"),
            ]
        )
        self.assertEqual(
            [row.message for row in parse_diagnostic_rows(standard_error)],
            ["the only row"],
        )

    def test_row_with_an_empty_message_is_left_out(self):
        standard_error = (
            _make_row_text("message") + "E30015\tspan\ta.slang\t1\t1\t1\t2\t\n"
        )
        self.assertEqual(
            [row.severity for row in parse_diagnostic_rows(standard_error)], ["error"]
        )

    def test_span_row_that_repeats_its_diagnostic_is_left_out(self):
        standard_error = _make_row_text("same") + _make_row_text(
            "same", severity="span"
        )
        self.assertEqual(
            [row.severity for row in parse_diagnostic_rows(standard_error)], ["error"]
        )

    def test_span_row_with_its_own_label_or_location_is_kept(self):
        standard_error = (
            _make_row_text("message")
            + _make_row_text("label", severity="span")
            + _make_row_text("message", begin_column=7, end_column=9, severity="span")
        )
        self.assertEqual(
            [row.severity for row in parse_diagnostic_rows(standard_error)],
            ["error", "span", "span"],
        )

    def test_span_row_that_repeats_another_span_row_is_kept(self):
        standard_error = _make_row_text("same", severity="span") * 2
        self.assertEqual(len(parse_diagnostic_rows(standard_error)), 2)

    def test_span_row_that_repeats_a_note_is_left_out(self):
        standard_error = _make_row_text("same", severity="note") + _make_row_text(
            "same", severity="span"
        )
        self.assertEqual(
            [row.severity for row in parse_diagnostic_rows(standard_error)], ["note"]
        )

    def test_note_span_row_that_repeats_its_note_is_kept(self):
        standard_error = _make_row_text("same", severity="note") + _make_row_text(
            "same", severity="note-span"
        )
        self.assertEqual(
            [row.severity for row in parse_diagnostic_rows(standard_error)],
            ["note", "note-span"],
        )


class MatchingText(unittest.TestCase):
    """An annotation without carets matches a row by its text alone."""

    def _find_problems(self, expected_text: str, row: DiagnosticRow) -> list[str]:
        """Find the problems of an exhaustive check of one annotation without
        carets against one row."""
        return find_pairing_problems(
            [Annotation(expected_text, None)], [row], is_exhaustive=True
        )

    def test_text_can_be_part_of_the_message(self):
        row = _make_row("undefined identifier 'y'")
        self.assertEqual(self._find_problems("identifier 'y'", row), [])
        self.assertNotEqual(self._find_problems("identifier 'z'", row), [])

    def test_text_can_be_the_severity_the_code_or_both(self):
        row = _make_row("message", severity="warning", code="E20101")
        for expected_text in ("warning", "E20101", "warning E20101", "ning E201"):
            with self.subTest(expected_text=expected_text):
                self.assertEqual(self._find_problems(expected_text, row), [])

    def test_text_is_not_matched_against_the_code_before_the_severity(self):
        row = _make_row("message", severity="warning", code="E20101")
        self.assertNotEqual(self._find_problems("E20101 warning", row), [])

    def test_text_that_occurs_nowhere_in_the_row_does_not_match(self):
        row = _make_row("message", severity="warning", code="E20101")
        self.assertNotEqual(self._find_problems("error", row), [])


class MatchingLocations(unittest.TestCase):
    """An annotation with carets matches a row by its location as well as by
    its text."""

    def _find_problems(self, caret_range: CaretRange, row: DiagnosticRow) -> list[str]:
        """Find the problems of an exhaustive check of one annotation with the
        text `message` and the given caret range against one row."""
        return find_pairing_problems(
            [Annotation("message", caret_range)], [row], is_exhaustive=True
        )

    def test_line_and_both_columns_must_be_equal(self):
        row = _make_row("message", line=3, begin_column=5, end_column=9)
        matching_range = CaretRange(
            annotated_line_number=3, begin_column=5, end_column=9
        )
        self.assertEqual(self._find_problems(matching_range, row), [])
        for other_range in (
            CaretRange(annotated_line_number=4, begin_column=5, end_column=9),
            CaretRange(annotated_line_number=3, begin_column=4, end_column=9),
            CaretRange(annotated_line_number=3, begin_column=5, end_column=8),
        ):
            with self.subTest(other_range=other_range):
                self.assertNotEqual(self._find_problems(other_range, row), [])

    def test_single_caret_matches_a_row_at_a_point(self):
        point = _make_row("message", line=3, begin_column=5, end_column=5)
        single_caret = CaretRange(annotated_line_number=3, begin_column=5, end_column=6)
        self.assertEqual(self._find_problems(single_caret, point), [])
        for other_range in (
            CaretRange(annotated_line_number=3, begin_column=5, end_column=7),
            CaretRange(annotated_line_number=3, begin_column=4, end_column=5),
        ):
            with self.subTest(other_range=other_range):
                self.assertNotEqual(self._find_problems(other_range, point), [])

    def test_end_line_of_a_row_is_not_compared(self):
        row = dataclasses.replace(
            _make_row("message", line=3, begin_column=5, end_column=9), end_line=4
        )
        caret_range = CaretRange(annotated_line_number=3, begin_column=5, end_column=9)
        self.assertEqual(self._find_problems(caret_range, row), [])

    def test_row_for_a_range_of_several_lines_is_described_by_both_lines(self):
        row = dataclasses.replace(
            _make_row("another text", line=3, begin_column=5, end_column=2),
            end_line=4,
        )
        (problem,) = find_pairing_problems([], [row], is_exhaustive=True)
        self.assertIn("at line 3, column 5, to line 4", problem)

    def test_annotation_with_carets_needs_the_text_too(self):
        row = _make_row("another text", line=3, begin_column=5, end_column=9)
        caret_range = CaretRange(annotated_line_number=3, begin_column=5, end_column=9)
        self.assertNotEqual(self._find_problems(caret_range, row), [])

    def test_annotation_without_annotated_line_matches_no_row(self):
        caret_range = CaretRange(
            annotated_line_number=None, begin_column=10, end_column=11
        )
        for row in (
            _make_row("message", line=0, begin_column=0, end_column=0),
            _make_row("message", line=0, begin_column=10, end_column=11),
            _make_row("message", line=1, begin_column=10, end_column=11),
        ):
            with self.subTest(row=row):
                unpaired_annotation, unpaired_row = self._find_problems(
                    caret_range, row
                )
                self.assertIn("no line above it", unpaired_annotation)
                self.assertIn("No annotation matches", unpaired_row)


class PairingAnnotationsAndRows(unittest.TestCase):
    """`find_pairing_problems` pairs annotations with rows one to one, and
    applies the rule for the rows that are left over."""

    def test_row_is_paired_with_only_one_annotation(self):
        annotations = [Annotation("message", None), Annotation("message", None)]
        once = [_make_row("message")]
        twice = [_make_row("message"), _make_row("message")]
        (problem,) = find_pairing_problems(annotations, once, is_exhaustive=True)
        self.assertIn("is paired with an earlier annotation", problem)
        self.assertEqual(
            find_pairing_problems(annotations, twice, is_exhaustive=True), []
        )

    def test_annotation_is_paired_with_only_one_row(self):
        annotations = [Annotation("message", None)]
        rows = [_make_row("message"), _make_row("message")]
        (problem,) = find_pairing_problems(annotations, rows, is_exhaustive=True)
        self.assertIn("is paired with another row", problem)

    def test_annotation_is_paired_with_the_first_row_that_it_matches(self):
        # The first annotation is paired with the first row, although it also
        # matches the second, which leaves no row for the second annotation.
        #
        annotations = [Annotation("message", None), Annotation("at the start", None)]
        rows = [_make_row("message at the start"), _make_row("message")]
        (problem,) = find_pairing_problems(annotations, rows, is_exhaustive=False)
        self.assertIn("'at the start'", problem)
        self.assertIn("is paired with an earlier annotation", problem)

    def test_exhaustive_check_fails_for_a_row_without_an_annotation(self):
        annotations = [Annotation("first", None)]
        rows = [_make_row("first"), _make_row("second")]
        (problem,) = find_pairing_problems(annotations, rows, is_exhaustive=True)
        self.assertIn("second", problem)

    def test_check_that_is_not_exhaustive_passes_with_a_row_left_over(self):
        annotations = [Annotation("first", None)]
        rows = [_make_row("first"), _make_row("second")]
        self.assertEqual(
            find_pairing_problems(annotations, rows, is_exhaustive=False), []
        )

    def test_check_that_is_not_exhaustive_fails_when_every_row_is_paired(self):
        annotations = [Annotation("first", None)]
        rows = [_make_row("first")]
        (problem,) = find_pairing_problems(annotations, rows, is_exhaustive=False)
        self.assertIn("non-exhaustive", problem)

    def test_either_check_passes_without_rows_and_annotations(self):
        self.assertEqual(find_pairing_problems([], [], is_exhaustive=True), [])
        self.assertEqual(find_pairing_problems([], [], is_exhaustive=False), [])


class WholeCheck(unittest.TestCase):
    """`find_annotation_problems` checks the standard error of the compiler
    against the text of a test file."""

    _TEST_FILE_TEXT = "\n".join(
        [
            "//TEST:SIMPLE(diag=CHECK):",
            "int x = undefined;",
            "//CHECK:  ^^^^^^^^^ undefined identifier",
        ]
    )

    def test_check_passes_for_the_announced_diagnostic(self):
        standard_error = _make_row_text(
            "undefined identifier 'undefined'", line=2, begin_column=11, end_column=20
        )
        self.assertEqual(
            find_annotation_problems(
                self._TEST_FILE_TEXT, "CHECK", standard_error, is_exhaustive=True
            ),
            [],
        )

    def test_check_fails_for_a_diagnostic_at_other_columns(self):
        standard_error = _make_row_text(
            "undefined identifier 'undefined'", line=2, begin_column=12, end_column=20
        )

        # The failure has three messages: one for the annotation that matches
        # no row, one for the row that no annotation matches, and the list of
        # the rows that the check counts.
        #
        unpaired_annotation, unpaired_row, counted_rows = find_annotation_problems(
            self._TEST_FILE_TEXT, "CHECK", standard_error, is_exhaustive=True
        )
        self.assertIn("matches no row of diagnostics", unpaired_annotation)
        self.assertIn("line 2, columns 11-19", unpaired_annotation)
        self.assertIn("No annotation matches", unpaired_row)
        self.assertIn("line 2, columns 12-19", unpaired_row)
        self.assertIn("The annotations are compared with", counted_rows)
        self.assertIn("line 2, columns 12-19", counted_rows)


if __name__ == "__main__":
    unittest.main()
