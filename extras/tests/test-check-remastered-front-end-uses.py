#!/usr/bin/env python3
"""Tests for the script `extras/check-remastered-front-end-uses.py`.

The tests run when this file runs:

```bash
python extras/tests/test-check-remastered-front-end-uses.py
```

Each test writes a small source tree into a temporary directory, which
stands for the root of the repository, and runs the script on the tree. The
command line of a test begins with `TREE_ARGUMENTS`, which name the same
paths in every tree, so a test differs from the others in the files that it
writes and in the options that it adds.
"""

from __future__ import annotations

import contextlib
import importlib.util
import io
import sys
import tempfile
import unittest
from pathlib import Path

REPOSITORY_ROOT = Path(__file__).resolve().parents[2]

# The script has dashes in its name, as `docs/design/coding-conventions.md`
# asks of a file name, so an `import` statement cannot name it. We load it
# as a module by its path.
#
SCRIPT_PATH = REPOSITORY_ROOT / "extras" / "check-remastered-front-end-uses.py"
SCRIPT_SPEC = importlib.util.spec_from_file_location("check_remastered_front_end_uses", SCRIPT_PATH)

# For a path that ends in `.py`, Python always returns a specification that
# has a loader. The types of `spec_from_file_location` and of the `loader`
# attribute both allow `None`, so we state what we expect before we use
# them.
#
assert SCRIPT_SPEC is not None and SCRIPT_SPEC.loader is not None
script = importlib.util.module_from_spec(SCRIPT_SPEC)

# The script's data class looks its module up by name when Python creates
# it, so the module has to be registered before its code runs.
#
sys.modules[SCRIPT_SPEC.name] = script
SCRIPT_SPEC.loader.exec_module(script)

# The command line of a test, apart from the options that the test adds.
# The checked directory is `checked`, the one include directory is `roots`,
# and the allowed paths are one file and one directory under `roots`. An
# option that a test adds after these replaces the same option among them.
#
TREE_ARGUMENTS = [
    "--checked-directory",
    "checked",
    "--include-directories",
    "roots",
    "--allowed-paths",
    "roots/allowed.h",
    "roots/allowed-directory",
]

IMPORTED_NAMES_HEADERS_ARGUMENTS = [
    "--imported-names-headers",
    "checked/names.h",
    "checked/more-names.h",
]

# What the script reports of an include directive with no path that it
# recognizes, which is the violation that takes the fewest files to produce.
#
UNRECOGNIZED_PATH_DESCRIPTION = "has an include directive with no path that the script recognizes"

# The last clause of what the script reports of an include directive that
# names a file that the rule does not allow, after the path of that file.
#
NOT_ALLOWED_CLAUSE = "which is neither a checked file nor an allowed header"


class ScriptTestCase(unittest.TestCase):
    """A test case whose tests run the script on a source tree of their own."""

    def setUp(self) -> None:
        # `main` requires a resolved root, and the path that names a
        # temporary directory can hold a symbolic link.
        #
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self._root = Path(directory.name).resolve()

        # The script refuses a command line that names a path at which
        # nothing exists, so every tree has what `TREE_ARGUMENTS` names. The
        # checked directory holds a header that a checked file can include.
        #
        self._write_file("checked/checked.h")
        self._write_file("roots/allowed.h")
        self._write_file("roots/allowed-directory/nested/allowed.h")

    def _write_file(self, path: str, text: str = "") -> None:
        """Write a text file at a path that is relative to the root of the tree."""
        file_path = self._root / path
        file_path.parent.mkdir(parents=True, exist_ok=True)
        file_path.write_text(text, encoding="utf-8")

    def _run_script(self, arguments: list[str]) -> tuple[int, list[str]]:
        """Run the script on the tree, and get its exit status and the lines
        that it printed to standard output."""
        output = io.StringIO()
        with contextlib.redirect_stdout(output):
            exit_status = script.main(arguments, repository_root=self._root)
        return exit_status, output.getvalue().splitlines()


class TestAllowedHeaders(ScriptTestCase):
    """Tests of the rule of the allowed headers."""

    def _check_directive(
        self, directive: str, file_path: str = "checked/file.cpp"
    ) -> tuple[int, list[str]]:
        """Run the script on a tree in which one file of the checked
        directory holds one include directive, on its second line."""
        self._write_file(file_path, f"// A comment\n{directive}\n")
        return self._run_script(TREE_ARGUMENTS)

    def test_allowed_file_passes(self) -> None:
        """A directive may name a file that `--allowed-paths` names."""
        self.assertEqual(self._check_directive('#include "allowed.h"'), (0, []))

    def test_file_under_allowed_directory_passes(self) -> None:
        """A directive may name a file at any depth under an allowed directory."""
        directive = "#include <allowed-directory/nested/allowed.h>"
        self.assertEqual(self._check_directive(directive), (0, []))

    def test_header_that_is_not_allowed_is_reported(self) -> None:
        """A directive breaks the rule when it names a file under an include directory that is
        neither a checked file nor an allowed header. The script reports it in a checked file at any
        depth, whether its path is from an include directory or from the directory of its file."""
        self._write_file("roots/other.h")
        report_line = f"checked/nested/file.h:2: includes `roots/other.h`, {NOT_ALLOWED_CLAUSE}"
        for directive in ('#include "other.h"', '#include "../../roots/other.h"'):
            with self.subTest(directive=directive):
                self.assertEqual(
                    self._check_directive(directive, "checked/nested/file.h"), (1, [report_line])
                )

    def test_white_space_in_a_directive_does_not_hide_it(self) -> None:
        """The script recognizes a directive that has white space before `#`,
        and between `#` and `include`."""
        report_line = f"checked/file.cpp:2: {UNRECOGNIZED_PATH_DESCRIPTION}"
        self.assertEqual(self._check_directive("  #  include MACRO"), (1, [report_line]))

    def test_quotes_search_the_directory_of_the_checked_file_first(self) -> None:
        """A path in quotes names a checked file beside the including file
        before a file of the same name under an include directory, and a path
        in angle brackets names only the latter."""
        self._write_file("roots/checked.h")
        self.assertEqual(self._check_directive('#include "checked.h"'), (0, []))

        report_line = f"checked/file.cpp:2: includes `roots/checked.h`, {NOT_ALLOWED_CLAUSE}"
        self.assertEqual(self._check_directive("#include <checked.h>"), (1, [report_line]))

    def test_checked_file_under_an_include_directory_passes(self) -> None:
        """A directive may name a checked file by a path from an include
        directory that holds the checked directory, which the command line
        here names by an absolute path."""
        self._write_file("checked/nested/file.cpp", "#include <checked/checked.h>\n")
        arguments = TREE_ARGUMENTS + ["--include-directories", str(self._root)]
        self.assertEqual(self._run_script(arguments), (0, []))

    def test_unchecked_file_of_the_checked_directory_is_reported(self) -> None:
        """A directive breaks the rule when it names a file of the checked
        directory whose lines the script does not read."""
        self._write_file("checked/other.inl")
        report_line = f"checked/file.cpp:2: includes `checked/other.inl`, {NOT_ALLOWED_CLAUSE}"
        self.assertEqual(self._check_directive('#include "other.inl"'), (1, [report_line]))

    def test_first_include_directory_wins_and_file_outside_the_root_has_absolute_path(self) -> None:
        """The script reports a file outside the root by its absolute, resolved path, and finds it
        in the first include directory before the allowed header of that name in the second."""
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        outside_header = Path(directory.name) / "allowed.h"
        outside_header.write_text("", encoding="utf-8")
        self._write_file("checked/file.cpp", "#include <allowed.h>\n")
        arguments = TREE_ARGUMENTS + ["--include-directories", str(outside_header.parent), "roots"]
        description = f"includes `{outside_header.resolve().as_posix()}`, {NOT_ALLOWED_CLAUSE}"
        self.assertEqual(self._run_script(arguments), (1, [f"checked/file.cpp:1: {description}"]))

    def test_header_in_no_searched_directory_passes(self) -> None:
        """A directive may name a header that is in none of the searched directories."""
        self.assertEqual(self._check_directive("#include <stdio.h>"), (0, []))
        self.assertEqual(self._check_directive('#include "stdio.h"'), (0, []))

    def test_directive_with_no_path_that_the_script_recognizes_is_reported(self) -> None:
        """A directive breaks the rule when no path in quotes or in angle
        brackets directly follows its word `include` or `import`."""
        report_line = f"checked/file.cpp:2: {UNRECOGNIZED_PATH_DESCRIPTION}"
        directives = [
            "#include PLATFORM_HEADER",
            "#import PLATFORM_HEADER",
            '#include /* why */ "allowed.h"',
            "#include \\",
            '#include "allowed.h',
        ]
        for directive in directives:
            with self.subTest(directive=directive):
                self.assertEqual(self._check_directive(directive), (1, [report_line]))

    def test_directive_after_a_byte_order_mark_is_reported(self) -> None:
        """A byte order mark at the start of a checked file does not hide a
        directive on the first line."""
        self._write_file("roots/other.h")
        self._write_file("checked/file.cpp", '\ufeff#include "other.h"\n')
        report_line = f"checked/file.cpp:1: includes `roots/other.h`, {NOT_ALLOWED_CLAUSE}"
        self.assertEqual(self._run_script(TREE_ARGUMENTS), (1, [report_line]))


class TestImportedNamesHeaders(ScriptTestCase):
    """Tests of the rule of the imported-names headers."""

    def setUp(self) -> None:
        super().setUp()
        header_text = "using Slang::String;\nnamespace Diagnostics = Slang::Diagnostics;\n"
        self._write_file("checked/names.h", header_text)
        self._write_file("checked/more-names.h", "using Slang::List;\n")

    def _run_script_with_headers(self) -> tuple[int, list[str]]:
        """Run the script on the tree, with the rule of the imported-names headers."""
        return self._run_script(TREE_ARGUMENTS + IMPORTED_NAMES_HEADERS_ARGUMENTS)

    def test_text_outside_the_imported_names_headers_is_reported(self) -> None:
        """The text `Slang::` breaks the rule in the code and in a comment of
        another checked file, and where `::` precedes it."""
        self._write_file("checked/file.cpp", "Slang::String text;\n\n// A list: ::Slang::List\n")
        description = (
            "has the text `Slang::` outside the imported-names headers "
            "(`checked/names.h`, `checked/more-names.h`)"
        )
        report_lines = [f"checked/file.cpp:1: {description}", f"checked/file.cpp:3: {description}"]
        self.assertEqual(self._run_script_with_headers(), (1, report_lines))

    def test_imported_names_headers_may_hold_the_text(self) -> None:
        """Each imported-names header keeps the rule whatever it holds."""
        self.assertEqual(self._run_script_with_headers(), (0, []))

    def test_longer_identifier_passes(self) -> None:
        """The text `Slang::` does not count where `Slang` is the end of a
        longer identifier."""
        self._write_file("checked/file.cpp", "Not_Slang::Name name;\n")
        self.assertEqual(self._run_script_with_headers(), (0, []))

    def test_rule_does_not_apply_without_imported_names_headers(self) -> None:
        """Without `--imported-names-headers`, every checked file may hold the text `Slang::`."""
        self._write_file("checked/file.cpp", "Slang::String text;\n")
        self.assertEqual(self._run_script(TREE_ARGUMENTS), (0, []))

    def test_line_that_breaks_both_rules_is_two_violations(self) -> None:
        """A line that breaks both rules has a line of the report for each."""
        self._write_file("checked/file.cpp", "#include MACRO // Slang::Name\n")
        description = (
            "has the text `Slang::` outside the imported-names headers "
            "(`checked/names.h`, `checked/more-names.h`)"
        )
        report_lines = [
            f"checked/file.cpp:1: {UNRECOGNIZED_PATH_DESCRIPTION}",
            f"checked/file.cpp:1: {description}",
        ]
        self.assertEqual(self._run_script_with_headers(), (1, report_lines))


class TestCheckedFilesAndReport(ScriptTestCase):
    """Tests of which files the script reads, and of the lines of its report."""

    def test_file_with_each_checked_suffix_is_checked(self) -> None:
        """A file whose name ends in `.h`, `.cpp`, or `.mm`, in either case, is a checked file."""
        report_lines = []
        for suffix in (".CPP", ".h", ".mm"):
            self._write_file(f"checked/file{suffix}", "#include MACRO\n")
            report_lines.append(f"checked/file{suffix}:1: {UNRECOGNIZED_PATH_DESCRIPTION}")
        self.assertEqual(self._run_script(TREE_ARGUMENTS), (1, report_lines))

    def test_file_with_another_suffix_is_not_checked(self) -> None:
        """A file whose name ends in anything else is not a checked file."""
        self._write_file("checked/file.md", "#include MACRO\n")
        self.assertEqual(self._run_script(TREE_ARGUMENTS), (0, []))

    def test_file_that_is_not_utf_8_is_reported(self) -> None:
        """The script reports a checked file that it cannot read, without a line number."""
        (self._root / "checked" / "file.cpp").write_bytes(b"// caf\xe9\n")
        report_line = "checked/file.cpp: is not valid UTF-8, so the script cannot read it"
        self.assertEqual(self._run_script(TREE_ARGUMENTS), (1, [report_line]))

    def test_file_reached_through_a_symbolic_link_is_reported(self) -> None:
        """The script reports a checked file that it reaches through a symbolic link, and
        does not judge the lines of the file."""
        self._write_file("roots/other.h", "#include MACRO\n")
        try:
            (self._root / "checked" / "link.h").symlink_to(self._root / "roots" / "other.h")
        except OSError:
            self.skipTest("the test cannot make a symbolic link on this machine")
        description = "is reached through a symbolic link, which the script does not read"
        self.assertEqual(self._run_script(TREE_ARGUMENTS), (1, [f"checked/link.h: {description}"]))

    def test_file_under_a_symbolic_link_to_a_directory_is_not_checked(self) -> None:
        """A file under a subdirectory that is a symbolic link is not a checked file."""
        self._write_file("roots/linked/file.cpp", "#include MACRO\n")
        link = self._root / "checked" / "linked"
        try:
            link.symlink_to(self._root / "roots" / "linked", target_is_directory=True)
        except OSError:
            self.skipTest("the test cannot make a symbolic link on this machine")
        self.assertEqual(self._run_script(TREE_ARGUMENTS), (0, []))

    def test_report_is_in_the_order_of_the_paths(self) -> None:
        """The violations of a file in a subdirectory come before those of a
        file whose path sorts after that subdirectory."""
        self._write_file("checked/a/file.cpp", "#include MACRO\n")
        self._write_file("checked/b.cpp", "#include MACRO\n")
        report_lines = [
            f"checked/a/file.cpp:1: {UNRECOGNIZED_PATH_DESCRIPTION}",
            f"checked/b.cpp:1: {UNRECOGNIZED_PATH_DESCRIPTION}",
        ]
        self.assertEqual(self._run_script(TREE_ARGUMENTS), (1, report_lines))

    def test_line_has_the_number_that_an_editor_gives_it(self) -> None:
        """A form feed ends no line, and a carriage return and the line feed
        after it end one line, so the line after them is the second."""
        (self._root / "checked" / "file.cpp").write_bytes(b"// One\f line\r\n#include MACRO\r\n")
        report_line = f"checked/file.cpp:2: {UNRECOGNIZED_PATH_DESCRIPTION}"
        self.assertEqual(self._run_script(TREE_ARGUMENTS), (1, [report_line]))


class TestCommandLine(ScriptTestCase):
    """Tests of a command line that the script refuses."""

    def test_path_that_does_not_name_what_its_option_requires_is_refused(self) -> None:
        """The script exits with status 2, and names the path, when a path
        does not name what its option requires."""
        refused_paths = [
            ("--checked-directory", "absent", "is not a directory"),
            ("--checked-directory", "checked/checked.h", "is not a directory"),
            ("--include-directories", "absent", "is not a directory"),
            ("--allowed-paths", "roots/absent.h", "does not exist"),
            ("--imported-names-headers", "checked/absent.h", "is not a checked file"),
            ("--imported-names-headers", "roots/allowed.h", "is not a checked file"),
        ]
        for option, path, reason in refused_paths:
            with self.subTest(option=option, path=path):
                errors = io.StringIO()
                with contextlib.redirect_stderr(errors):
                    with self.assertRaises(SystemExit) as raised:
                        self._run_script(TREE_ARGUMENTS + [option, path])
                self.assertEqual(raised.exception.code, 2)
                self.assertIn(f"`{self._root / path}` {reason}", errors.getvalue())


if __name__ == "__main__":
    unittest.main()
