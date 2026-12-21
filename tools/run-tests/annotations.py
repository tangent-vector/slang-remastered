"""Diagnostic annotations: comments of a test file that state the diagnostics
that the compiler must report for the file.

The check of a test with the option `diag=PREFIX` passes when the diagnostics
that the compiler reports are the ones that the test file announces. The file announces a
diagnostic with a *diagnostic annotation*, which is a comment that starts with
the prefix and a colon:

```
int x = undefined;
//CHECK:  ^^^^^^^^^ undefined identifier
```

An annotation with carets is about its *annotated line*: the nearest line above
it that is not blank and is not part of a comment for a test. A comment for a
test is a line comment of the form `//WORD:`, which is an annotation or a test
directive, or a block comment that starts with `/*WORD:`, with all its lines.
The carets mark the columns of the annotated line where the diagnostic must be
reported, and the text after them must occur in the diagnostic. An annotation
without carets only gives the text, and a diagnostic at any location can match
it:

```
//CHECK: undefined identifier
```

A line comment cannot put a caret under the first columns of a line, because the
comment marker and the prefix are in the way. A block comment can, and each line
inside it is one annotation:

```
if (x == y);
/*CHECK:
^^ an 'if' statement with an empty body
*/
```

When it is asked for machine-readable diagnostics, the compiler writes its
diagnostics as *rows*, one on a line. It writes a row for a diagnostic, a row
for each of its notes, and rows for the spans of the diagnostic and of the
notes. The annotations are compared with the rows, so a note needs an
annotation like the diagnostic that it belongs to. The check leaves two kinds
of row out: a row whose message is empty, such as the row of a span without a
label, and the row of a span of a diagnostic that repeats an earlier row of a
diagnostic or of a note in everything but its severity.

An annotation *matches* a row when the row is reported where the carets of the
annotation are, if it has carets, and the text of the annotation occurs in the
row. The text is compared with the message of the row, with its severity
(`error`, `warning`, `note`, `span`), with its code (`E30015`), and with the
severity and the code together (`error E30015`), and it only has to occur in
one of them.

The check *pairs* each annotation with a row that it matches. A row is paired
with one annotation at most, so two annotations with the same text need two
rows. The check takes the annotations in the order of the file, and pairs each
one with the first row, in the order in which the compiler wrote the rows, that
the annotation matches and that is not paired yet. It does not try another
pairing when that one leaves an annotation without a row, so the order of the
annotations can matter. The check fails a test that has an annotation without
a row.

By default the check is *exhaustive*: every row must be paired with an
annotation. A test with the option `non-exhaustive` leaves some rows without an
annotation. Such a test fails when the compiler writes rows and every one of
them is paired with an annotation, because the test then has no need of the
option.

`find_annotation_problems` performs the whole check, and returns the *problems*
that it finds: each problem is one reason why the test fails, as a message for
the report.

`docs/diagnostics.md` is the guide to annotations for the author of a test. This
module states the rules as the check applies them, which are those of
`slang-test`.
"""

import dataclasses
import enum
import re
from dataclasses import dataclass

from textfiles import strip_spaces_and_tabs

#
# # How the Check Works
#
# The check has three steps, and one function below for each:
#
# - `parse_annotations` reads the annotations from the text of the test file.
# - `parse_diagnostic_rows` reads the rows from what the compiler wrote: its
#   machine-readable diagnostics have one row on a line, with tabs between the
#   fields of a row.
# - `find_pairing_problems` pairs each annotation with a row, and reports the
#   annotations and the rows that are left over.
#
# The rules of each step are those of `slang-test`, apart from the differences
# that `README.md` in this directory lists, so that an annotated test file
# passes with both test runners or fails with both. The three functions follow
# `parseAnnotations`, `parseMachineReadableDiagnostics` and `checkAnnotations`
# in `tools/slang-test/diagnostic-annotation-util.cpp`. Some of the rules are
# looser than a new design would make them. For example, an annotation with
# carets is matched by the line number of a row alone, and not by its file. We
# keep the rules as they are, because the test files are written against them.
#


@dataclass(frozen=True)
class CaretRange:
    """The columns of the annotated line that the carets of an annotation mark.

    Columns are counted from one, and `end_column` is the column after the last
    column that a caret marks.
    """

    annotated_line_number: int | None
    """The number of the annotated line, counted from one. It is `None` for an
    annotation that has no annotated line, because no line above it can be
    one."""

    begin_column: int
    end_column: int


@dataclass(frozen=True)
class Annotation:
    """One diagnostic annotation of a test file."""

    expected_text: str
    """The text that must occur in a row that the annotation matches. It is
    never empty."""

    caret_range: CaretRange | None
    """Where a row that the annotation matches must be reported, for an
    annotation with carets. It is `None` for an annotation without carets."""


@dataclass(frozen=True)
class DiagnosticRow:
    """One row of the machine-readable diagnostics of the compiler.

    Lines and columns are counted from one. The row is about a range of text
    that begins at `begin_line` and `begin_column`, and `end_column` is the
    column after the last column of the range on `end_line`. A range that is a
    point, between two characters, has the same column as its begin and as its
    end. A row for something without a location has zeros in all four fields.
    """

    code: str
    """The letter `E` and the number of the diagnostic, as in `E30015`, or the
    letter alone for a diagnostic without a number."""

    severity: str
    """The severity of the diagnostic, such as `error` or `warning`, for the row
    of a diagnostic itself. The row of a note has `note`, the row of a span of
    a diagnostic has `span`, and the row of a span of a note has `note-span`."""

    file_name: str
    begin_line: int
    begin_column: int
    end_line: int
    end_column: int

    message: str
    """The message of the diagnostic or of the note, or the label of the
    span."""


def find_annotation_problems(
    test_file_text: str, prefix: str, standard_error: str, is_exhaustive: bool
) -> list[str]:
    """Check a test with diagnostic annotations, and get its problems.

    `test_file_text` is the text of the test file, `prefix` is the prefix of the
    annotations of the test, and `standard_error` is what the compiler wrote to
    its standard error when it was asked for machine-readable diagnostics. Both
    texts are split into lines at their line feeds.

    Returns the messages that explain why the check fails, and an empty list when
    it passes. The messages are the problems that `find_pairing_problems`
    returns. When there are such problems and the compiler wrote rows, one more
    message follows them, as context: it lists the rows that the annotations
    are compared with.
    """
    annotations = parse_annotations(test_file_text, prefix)
    rows = parse_diagnostic_rows(standard_error)
    problems = find_pairing_problems(annotations, rows, is_exhaustive)

    # A problem names one annotation or one row. To correct a test, its author
    # needs to see every row that the annotations are compared with, so we add
    # that list once, after the problems.
    #
    if problems and rows:
        problems.append(
            "The annotations are compared with these rows of diagnostics:\n"
            + "\n".join(f"  {_describe_row(row)}" for row in rows)
        )
    return problems


#
# ## Reading the Annotations
#


class _BlockCommentContext(enum.Enum):
    """Where a line of a test file is, with regard to the block comments of
    annotations."""

    OUTSIDE_BLOCK = enum.auto()
    """The line is not inside a block comment of annotations."""

    IN_BLOCK_OF_TEST = enum.auto()
    """The line is inside a block comment with the prefix of the test."""

    IN_BLOCK_OF_OTHER_TEST = enum.auto()
    """The line is inside a block comment with the prefix of another test. A
    test file can have annotations for several tests, each with its own
    prefix."""


def parse_annotations(test_file_text: str, prefix: str) -> list[Annotation]:
    """Parse the annotations of a test file that have the prefix of a test, in
    the order of their lines."""
    line_comment_start = f"//{prefix}:"
    block_comment_start = f"/*{prefix}:"

    annotations = []

    # While we go down the file, we keep track of the line that an annotation
    # with carets would be about. There is none until we have seen such a line.
    #
    annotated_line_number = None

    # A block comment of annotations has several lines, so we also keep track of
    # whether we are inside one, and whether it is one of the test.
    #
    context = _BlockCommentContext.OUTSIDE_BLOCK

    for line_number, line in enumerate(test_file_text.split("\n"), start=1):
        stripped_line = strip_spaces_and_tabs(line)

        # Inside a block comment of another test, we only look for its end.
        #
        if context is _BlockCommentContext.IN_BLOCK_OF_OTHER_TEST:
            if stripped_line.startswith("*/"):
                context = _BlockCommentContext.OUTSIDE_BLOCK
            continue

        # Inside a block comment of the test, each line that is not blank is an
        # annotation, until the line that closes the comment. All of them are
        # about the line that was the annotated line when the comment began.
        #
        if context is _BlockCommentContext.IN_BLOCK_OF_TEST:
            if stripped_line.startswith("*/"):
                context = _BlockCommentContext.OUTSIDE_BLOCK
            elif stripped_line:
                annotation = _parse_annotation(line, 0, annotated_line_number)
                if annotation is not None:
                    annotations.append(annotation)
            continue

        # A block comment of annotations starts with `/*`, a prefix and a colon.
        #
        # For a block comment of the test, the rest of its first line is not
        # read, and the comment ends at the next line that starts with `*/`,
        # even when the first line has a `*/` of its own. For a block comment of
        # another test, a `*/` on the first line does end the comment. The two
        # rules differ in `slang-test`, and we keep both.
        #
        if stripped_line.startswith(block_comment_start):
            context = _BlockCommentContext.IN_BLOCK_OF_TEST
            continue
        if _BLOCK_ANNOTATION_START.match(stripped_line):
            if "*/" not in stripped_line:
                context = _BlockCommentContext.IN_BLOCK_OF_OTHER_TEST
            continue

        # A line comment with the prefix of the test is one annotation. Its text
        # starts after the prefix and the colon.
        #
        if stripped_line.startswith(line_comment_start):
            text_start = line.index(line_comment_start) + len(line_comment_start)
            annotation = _parse_annotation(line, text_start, annotated_line_number)
            if annotation is not None:
                annotations.append(annotation)
            continue

        # Any other line becomes the annotated line, if it can be one.
        #
        if _can_be_annotated(stripped_line):
            annotated_line_number = line_number

    return annotations


# The start of a line comment that has the form of an annotation, with any
# prefix: the comment marker, a word of letters, digits, underscores and
# hyphens, and a colon.
#
_LINE_ANNOTATION_START = re.compile(r"//[A-Za-z0-9_-]+:")

# The start of a block comment that has the form of an annotation, with any
# prefix.
#
_BLOCK_ANNOTATION_START = re.compile(r"/\*[A-Za-z0-9_-]+:")


def _can_be_annotated(stripped_line: str) -> bool:
    """Can a line that is outside every block comment of annotations, and that
    is not an annotation of the test, be the annotated line of the annotations
    below it?

    `stripped_line` is the line without the spaces and tabs at its ends. A line
    inside a block comment of annotations is never an annotated line, and this
    function does not answer for it.
    """
    if not stripped_line:
        return False

    # A comment of the form `//WORD:` is an annotation of another test, or a
    # directive of the test file. Neither can be annotated. The annotations of
    # several tests can therefore follow one line, with directives among them,
    # and all of those annotations are about that line.
    #
    return _LINE_ANNOTATION_START.match(stripped_line) is None


def _parse_annotation(
    line: str, text_start: int, annotated_line_number: int | None
) -> Annotation | None:
    """Parse the annotation that a line of a test file holds.

    `line` is the whole line, and the content of the annotation, which is its
    carets and its expected text, is the part of the line from the index
    `text_start` on. That index is zero for a line inside a
    block comment of annotations. `annotated_line_number` is the number of the
    line that an annotation with carets is about, or `None` when there is no
    such line.

    Returns `None` for an annotation without text after its carets, and for an
    annotation without carets and without text.
    """
    caret_run_start = line.find("^", text_start)

    # Without a caret, the whole content is the expected text.
    #
    if caret_run_start == -1:
        expected_text = strip_spaces_and_tabs(line[text_start:])
        caret_range = None

    # With carets, the first run of carets gives the columns, and the expected
    # text is what follows that run. A caret is in the column of the test file
    # that it marks, so its position in the line, counted from one, is that
    # column.
    #
    else:
        caret_run_end = caret_run_start
        while caret_run_end < len(line) and line[caret_run_end] == "^":
            caret_run_end += 1
        expected_text = strip_spaces_and_tabs(line[caret_run_end:])
        caret_range = CaretRange(
            annotated_line_number=annotated_line_number,
            begin_column=caret_run_start + 1,
            end_column=caret_run_end + 1,
        )

    # `slang-test` drops an annotation without text, with or without carets, and
    # so do we: carets alone do not make a check.
    #
    if not expected_text:
        return None
    return Annotation(expected_text, caret_range)


#
# ## Reading the Rows
#

# A row of the machine-readable diagnostics of the compiler: the code, the
# severity, the file name, the line and the column where the range begins, the
# line and the column where it ends, and the message, with a tab between them.
# The message is the rest of the row, and it can have tabs of its own.
#
# A row whose message is empty does not match. The compiler writes such a row for
# the primary span of a diagnostic when that span has no label, and `slang-test`
# does not count the row.
#
_DIAGNOSTIC_ROW = re.compile(
    r"(?P<code>E[^\t]*)\t(?P<severity>[^\t]*)\t(?P<file_name>[^\t]*)"
    r"\t(?P<begin_line>\d+)\t(?P<begin_column>\d+)"
    r"\t(?P<end_line>\d+)\t(?P<end_column>\d+)"
    r"\t(?P<message>.+)"
)


def parse_diagnostic_rows(standard_error: str) -> list[DiagnosticRow]:
    """Parse the rows of machine-readable diagnostics that the check counts,
    in the order in which the compiler wrote them.

    `standard_error` is what the compiler wrote to its standard error, with
    line feeds as line endings. Lines that are not rows are ignored. So are the
    two kinds of row that the annotations are not compared with: a row with an
    empty message, and a span row that repeats an earlier row.
    """
    rows = []
    for line in standard_error.split("\n"):
        fields = _DIAGNOSTIC_ROW.fullmatch(line)
        if fields is None:
            continue
        row = DiagnosticRow(
            code=fields["code"],
            severity=fields["severity"],
            file_name=fields["file_name"],
            begin_line=int(fields["begin_line"]),
            begin_column=int(fields["begin_column"]),
            end_line=int(fields["end_line"]),
            end_column=int(fields["end_column"]),
            message=fields["message"],
        )

        # Directly after the row for a diagnostic, the compiler writes a row
        # with the severity `span` for the primary span of the diagnostic. When
        # the label of that span repeats the message, the two rows differ in
        # nothing but the severity. We leave the second out, so that one
        # annotation is enough for a test that checks exhaustively.
        #
        if _is_span_row_that_repeats_earlier_row(row, rows):
            continue
        rows.append(row)
    return rows


def _is_span_row_that_repeats_earlier_row(
    row: DiagnosticRow, earlier_rows: list[DiagnosticRow]
) -> bool:
    """Does a row have the severity `span`, and differ only in its severity
    from one of the earlier rows whose severity is neither `span` nor
    `note-span`?"""
    # `slang-test` applies the same condition. The condition is wider than the
    # case that it exists for, a primary span that repeats the diagnostic in
    # the row before it: the row that is repeated can be any earlier row, and
    # it can be the row of a note. The condition is also narrower than one
    # might expect: a row with the severity `note-span` that repeats its note
    # is not left out.
    #
    if row.severity != "span":
        return False
    for earlier_row in earlier_rows:
        if earlier_row.severity in ("span", "note-span"):
            continue
        if dataclasses.replace(earlier_row, severity="span") == row:
            return True
    return False


#
# ## Pairing Annotations and Rows
#


def find_pairing_problems(
    annotations: list[Annotation], rows: list[DiagnosticRow], is_exhaustive: bool
) -> list[str]:
    """Find the problems that are left when each annotation, in the order of
    the list, is paired with the first row that it matches and that is not
    paired yet.

    Returns one message for each annotation that is left without a row.

    When `is_exhaustive` is true, the result also has one message for each row
    that is left without an annotation. When it is false, the result also has
    one message if there are rows and every one of them is paired with an
    annotation.
    """
    problems = []

    # A row is paired with one annotation at most, so that a test with two
    # annotations for the same message requires the compiler to report it
    # twice. We take the annotations in the order of the file, and pair each
    # one with the first row that it matches and that is not paired yet.
    #
    unpaired_rows = list(rows)
    for annotation in annotations:
        row = _find_matching_row(annotation, unpaired_rows)
        if row is not None:
            unpaired_rows.remove(row)
            continue

        # The annotation is left without a row. We say whether it matches no
        # row at all, or only rows that earlier annotations are paired with,
        # because the author of the test corrects the two cases differently.
        #
        description = _describe_annotation(annotation)
        if _find_matching_row(annotation, rows) is None:
            problems.append(
                f"The annotation {description} matches no row of diagnostics."
            )
        else:
            problems.append(
                f"Every row of diagnostics that the annotation {description} "
                "matches is paired with an earlier annotation. Each annotation "
                "needs a row of its own."
            )

    # An exhaustive check requires an annotation for every row. Again we say
    # whether no annotation matches the row, or only annotations that are
    # paired with other rows. An annotation that matches a row that is left
    # over is always paired: it had that row to take when its turn came.
    #
    if is_exhaustive:
        for row in unpaired_rows:
            description = _describe_row(row)
            if not any(_matches(annotation, row) for annotation in annotations):
                problems.append(
                    f"No annotation matches the row of diagnostics {description}."
                )
            else:
                problems.append(
                    "Every annotation that matches the row of diagnostics "
                    f"{description} is paired with another row. Each row needs "
                    "an annotation of its own."
                )
        return problems

    # A check that is not exhaustive exists for a test that cannot annotate
    # everything. When every row has an annotation, the test could check
    # exhaustively, and it would then notice a diagnostic that a later change of
    # the compiler adds. We report the option as a mistake in that case.
    #
    # A compilation that reports nothing at all is exempt, although the same
    # reasoning applies to it: this is the rule of `slang-test`, and we keep it.
    #
    if rows and not unpaired_rows:
        problems.append(
            "Every row of diagnostics is paired with an annotation, so the test "
            "does not need the option 'non-exhaustive'. Remove the option."
        )
    return problems


def _find_matching_row(
    annotation: Annotation, rows: list[DiagnosticRow]
) -> DiagnosticRow | None:
    """Find the first of the given rows that an annotation matches, or `None`
    when it matches none of them."""
    for row in rows:
        if _matches(annotation, row):
            return row
    return None


def _matches(annotation: Annotation, row: DiagnosticRow) -> bool:
    """Does an annotation match a row, in its location and in its text?"""
    if annotation.caret_range is not None:
        if not _is_reported_at(row, annotation.caret_range):
            return False

    # The text of the annotation can be part of the message, or part of the
    # severity and the code, written with a space between them. That last form
    # also covers a text that is part of the severity alone or of the code alone.
    #
    if annotation.expected_text in row.message:
        return True
    return annotation.expected_text in f"{row.severity} {row.code}"


def _is_reported_at(row: DiagnosticRow, caret_range: CaretRange) -> bool:
    """Does the range of a row begin on the line of a caret range, and begin
    and end at its columns?

    A row whose range is a point also counts when the caret range is a single
    caret at that point.
    """
    # An annotation without an annotated line matches no row. `slang-test`
    # gives such an annotation the line zero and compares it like any other.
    # The result is the same: the compiler writes the line zero only for a row
    # without a location, whose column is zero as well, and the column of a
    # caret is at least one.
    #
    if caret_range.annotated_line_number is None:
        return False
    if row.begin_line != caret_range.annotated_line_number:
        return False
    if row.begin_column != caret_range.begin_column:
        return False

    # We compare the end column without the line where the range ends, as
    # `slang-test` does. Carets are on one line, so an annotation is only
    # reliable for a range that ends on the line where it begins.
    #
    if row.end_column == caret_range.end_column:
        return True

    # The compiler reports some diagnostics at a point, with the same column as
    # the begin and the end: for example a missing token, which has no text to
    # cover. A single caret stands for such a point.
    #
    is_point = row.end_column == row.begin_column
    is_single_caret = caret_range.end_column == caret_range.begin_column + 1
    return is_point and is_single_caret


def _describe_annotation(annotation: Annotation) -> str:
    """Describe an annotation for a message."""
    # An annotation without carets has only its text.
    #
    caret_range = annotation.caret_range
    if caret_range is None:
        return f"'{annotation.expected_text}'"
    columns = _describe_columns(caret_range.begin_column, caret_range.end_column)

    # An annotation with carets and without an annotated line has columns and
    # no line. We say so, because the author of the test has to move it.
    #
    if caret_range.annotated_line_number is None:
        return (
            f"'{annotation.expected_text}' at {columns}, which has no line above "
            "it that it could be about"
        )

    # Any other annotation with carets has a line and columns.
    #
    return (
        f"'{annotation.expected_text}' at line "
        f"{caret_range.annotated_line_number}, {columns}"
    )


def _describe_row(row: DiagnosticRow) -> str:
    """Describe a row for a message."""
    text = f"{row.severity} {row.code}: {row.message}"

    # The columns of a range that ends on a later line are not a range of
    # columns of one line, so we give the place where such a range begins, and
    # the line where it ends.
    #
    if row.end_line != row.begin_line:
        return (
            f"at line {row.begin_line}, column {row.begin_column}, to line "
            f"{row.end_line}: {text}"
        )
    columns = _describe_columns(row.begin_column, row.end_column)
    return f"at line {row.begin_line}, {columns}: {text}"


def _describe_columns(begin_column: int, end_column: int) -> str:
    """Describe a range of columns of one line for a message, by its first and
    its last column.

    `end_column` is the column after the last column of the range, or the
    first column for a range that is a point.
    """
    # A range of one column, and a range that is a point, are described by
    # their one column.
    #
    last_column = end_column - 1
    if last_column <= begin_column:
        return f"column {begin_column}"
    return f"columns {begin_column}-{last_column}"
