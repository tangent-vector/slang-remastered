"""Tests of the `tooloutput` module.

The tests that run a tool run the Python interpreter as that tool. No test runs
`FileCheck`, because a checkout does not have it.
"""

import subprocess
import sys
import unittest
from pathlib import Path

from command import Outcome, RunSettings
from directives import Directive, parse_directives
from fixtures import SETTINGS, TemporaryDirectoryTestCase
from tooloutput import (
    EMPTY_SUCCESSFUL_OUTPUT_TEXT,
    ToolOutput,
    find_output_problems,
    format_tool_output,
    run_tool,
    run_tool_and_check_output,
)


class FormattingOutput(unittest.TestCase):
    """`format_tool_output` gives the text that expected files hold."""

    def test_form_of_the_text(self):
        output = ToolOutput(
            exit_code=2, standard_error="an error\n", standard_output="code\n"
        )
        self.assertEqual(
            format_tool_output(output),
            "result code = 2\n"
            "standard error = {\n"
            "an error\n"
            "}\n"
            "standard output = {\n"
            "code\n"
            "}\n",
        )

    def test_text_for_a_tool_that_succeeds_and_writes_nothing(self):
        self.assertEqual(
            EMPTY_SUCCESSFUL_OUTPUT_TEXT,
            "result code = 0\nstandard error = {\n}\nstandard output = {\n}\n",
        )


def _make_python_command_line(program: str) -> list[str]:
    """Make the command line that runs a Python program as the tool of a
    test."""
    return [sys.executable, "-c", program]


class RunningATool(unittest.TestCase):
    """`run_tool` collects the three parts of the output of a tool."""

    def test_output_has_the_exit_code_and_both_streams(self):
        output = run_tool(
            _make_python_command_line(
                "import sys; print('out'); print('err', file=sys.stderr); sys.exit(2)"
            ),
            SETTINGS,
        )
        self.assertEqual(output, ToolOutput(2, "err\n", "out\n"))

    def test_tool_that_takes_too_long_is_stopped(self):
        settings = RunSettings(
            slangc_path=Path("slangc"), filecheck_path=None, timeout_in_seconds=0.5
        )
        with self.assertRaises(subprocess.TimeoutExpired):
            run_tool(_make_python_command_line("import time; time.sleep(60)"), settings)


class RunningAToolAndCheckingItsOutput(TemporaryDirectoryTestCase):
    """`run_tool_and_check_output` gives the result of a test from what a tool
    does, and leaves the output of a failed test in a file."""

    def _parse_directive(self, line: str) -> Directive:
        """Parse the directive that a line holds, as the only directive of a
        test file `a.slang`, which the function writes first."""
        file_path = self._write_file("a.slang", line)
        (directive,) = parse_directives(file_path, line)
        return directive

    def test_test_passes_when_the_output_is_the_expected_output(self):
        directive = self._parse_directive("//TEST:SIMPLE:")
        result = run_tool_and_check_output(
            directive, _make_python_command_line("pass"), directive.test_name, SETTINGS
        )
        self.assertEqual(result.outcome, Outcome.PASSED)
        self.assertFalse(Path(self._get_path("a.slang.actual")).exists())

    def test_failed_test_names_the_command_line_and_leaves_an_actual_file(self):
        directive = self._parse_directive("//TEST:SIMPLE:")
        command_line = _make_python_command_line("print('unexpected')")
        result = run_tool_and_check_output(
            directive, command_line, directive.test_name, SETTINGS
        )
        self.assertEqual(result.outcome, Outcome.FAILED)
        self.assertTrue(result.failure_details.startswith("Command line: "))
        self.assertEqual(
            Path(self._get_path("a.slang.actual")).read_text(encoding="utf-8"),
            format_tool_output(ToolOutput(0, "", "unexpected\n")),
        )

    def test_check_is_applied_to_the_adjusted_output(self):
        directive = self._parse_directive("//TEST:SIMPLE:")
        result = run_tool_and_check_output(
            directive,
            _make_python_command_line("print('unexpected')"),
            directive.test_name,
            SETTINGS,
            adjust_output=lambda output: ToolOutput(0, "", ""),
        )
        self.assertEqual(result.outcome, Outcome.PASSED)

    def test_test_that_lacks_filecheck_is_not_checked_after_its_tool_has_run(self):
        directive = self._parse_directive("//TEST:SIMPLE(filecheck=CHECK):")
        marker_path = self._get_path("marker")
        result = run_tool_and_check_output(
            directive,
            _make_python_command_line(f"open({marker_path!r}, 'w').close()"),
            directive.test_name,
            SETTINGS,
        )
        self.assertEqual(result.outcome, Outcome.NOT_CHECKED)
        self.assertTrue(Path(marker_path).exists())


class CheckingOutput(TemporaryDirectoryTestCase):
    """`find_output_problems` checks an output against an expected file or
    against diagnostic annotations, as the options of a directive say."""

    def _find_problems(
        self, test_file_text: str, output: ToolOutput, index: int = 0
    ) -> list[str]:
        """Find the problems of an output for the directive at `index` of a
        test file with the given text, which the function writes to `a.slang`
        first."""
        file_path = self._write_file("a.slang", test_file_text)
        directive = parse_directives(file_path, test_file_text)[index]
        return find_output_problems(directive, output, directive.test_name, SETTINGS)

    def test_test_without_an_expected_file_expects_success_and_no_output(self):
        self.assertEqual(
            self._find_problems("//TEST:SIMPLE:", ToolOutput(0, "", "")), []
        )
        for other_output in (ToolOutput(0, "", "x\n"), ToolOutput(1, "", "")):
            with self.subTest(other_output=other_output):
                self.assertNotEqual(
                    self._find_problems("//TEST:SIMPLE:", other_output), []
                )

    def test_output_must_be_equal_to_the_expected_file(self):
        output = ToolOutput(2, "an error\n", "")
        self._write_file("a.slang.expected", format_tool_output(output))
        self.assertEqual(self._find_problems("//TEST:SIMPLE:", output), [])
        self.assertNotEqual(
            self._find_problems("//TEST:SIMPLE:", ToolOutput(2, "an error \n", "")), []
        )

    def test_line_endings_of_the_expected_file_do_not_matter(self):
        output = ToolOutput(0, "", "code\n")
        self._write_file(
            "a.slang.expected", format_tool_output(output).replace("\n", "\r\n")
        )
        self.assertEqual(self._find_problems("//TEST:SIMPLE:", output), [])

    def test_directive_reads_its_own_expected_file_before_the_shared_one(self):
        text = "//TEST:SIMPLE:\n//TEST:SIMPLE: -DX\n//TEST:SIMPLE: -DY\n"
        shared = ToolOutput(0, "", "shared\n")
        own = ToolOutput(0, "", "own\n")
        self._write_file("a.slang.expected", format_tool_output(shared))
        self._write_file("a.slang.1.expected", format_tool_output(own))
        self.assertEqual(self._find_problems(text, own, index=1), [])
        self.assertNotEqual(self._find_problems(text, shared, index=1), [])
        self.assertEqual(self._find_problems(text, shared, index=2), [])

    def test_diagnostic_test_expects_the_exit_code_of_a_failed_compilation(self):
        text = "//TEST:SIMPLE(diag=CHECK):\nint x = y;\n//CHECK:^ undefined"
        row = "E30015\terror\ta.slang\t2\t9\t2\t10\tundefined identifier 'y'\n"
        self.assertEqual(self._find_problems(text, ToolOutput(2, row, "")), [])
        (problem,) = self._find_problems(text, ToolOutput(0, row, ""))
        self.assertIn("exit code", problem)

    def test_option_gives_the_expected_exit_code(self):
        text = "//TEST:SIMPLE(diag=CHECK,exit-code=0):\nint x = y;\n//CHECK:^ unused"
        row = "E30015\twarning\ta.slang\t2\t9\t2\t10\tunused variable 'y'\n"
        self.assertEqual(self._find_problems(text, ToolOutput(0, row, "")), [])
        self.assertNotEqual(self._find_problems(text, ToolOutput(2, row, "")), [])

    def test_exit_code_option_must_be_0_1_or_2(self):
        for value in ("3", "4", "-1", "two", ""):
            with self.subTest(value=value):
                text = f"//TEST:SIMPLE(diag=CHECK,exit-code={value}):\n"
                (problem,) = self._find_problems(text, ToolOutput(3, "", ""))
                self.assertIn("must be 0, 1 or 2", problem)

    def test_diagnostic_test_does_not_read_an_expected_file(self):
        text = "//TEST:SIMPLE(diag=CHECK):\n"
        self._write_file("a.slang.expected", "anything")
        self.assertEqual(self._find_problems(text, ToolOutput(2, "", "")), [])


if __name__ == "__main__":
    unittest.main()
