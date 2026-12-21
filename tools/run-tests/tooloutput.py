"""Running a tool for a test, and checking what the tool wrote.

Many test commands run a command-line tool on the test file and then judge the
test by what the tool did: its exit code, and what it wrote to its standard
error and to its standard output. The three together are the *output* of the
tool.

`run_tool_and_check_output` runs a tool for a test and judges its output in
the way that the directive of the test asks for. A directive chooses one of
three checks with its options:

- With `diag=PREFIX`, the diagnostics in the standard error must be the ones
  that the diagnostic annotations of the test file announce. The `annotations`
  module describes them.
- With `filecheck=PREFIX`, the output must satisfy the check lines of the test
  file that have the prefix. `FileCheck`, a tool of the LLVM project, defines
  what check lines are and performs the check.
- With neither option, the output must be equal to the text of an *expected
  file*, which is stored beside the test file.

The second and the third check read the output as one text, the *output text*,
which `format_tool_output` defines. The first two checks also look at the exit
code: it must be the value of the option `exit-code=N`, or a default when the
directive does not have that option.

A check gives the *problems* of a test: each problem is one reason why the test
fails, as a message for the report. A test without problems passes.

Two files of a test have the same path up to their suffix: its expected file,
with the suffix `.expected`, and the file that gets the output text of the test
when it fails, with the suffix `.actual`. That common path is the *stem* of the
two files, and the functions below take it as `expected_and_actual_file_stem`.
The stem is the name of the test, or the path of the test file when the command
of the test gives all the directives of a file the same two files.
"""

import difflib
import os
import re
import subprocess
from collections.abc import Callable
from dataclasses import dataclass
from pathlib import Path

from annotations import find_annotation_problems
from command import Outcome, RunSettings, TestResult
from directives import (
    DIAG_OPTION,
    EXIT_CODE_OPTION,
    FILECHECK_OPTION,
    NON_EXHAUSTIVE_OPTION,
    Directive,
)
from textfiles import read_text_file

#
# # How the Output of a Tool Is Checked
#
# The rules for each check are those of `slang-test`, so that a test passes
# with both test runners or fails with both, apart from the differences that
# `README.md` in this directory lists. The code of `slang-test` that this
# module follows is in `tools/slang-test/slang-test-main.cpp`: `getOutput`,
# `_validateOutput`, `_checkExpectedExitCode` and `_readTestFile`.
#
# Three of the rules are not obvious from the checks themselves:
#
# - A test with `diag=` or `filecheck=` also checks the exit code, because
#   neither check would otherwise notice that the tool failed, or that it did not
#   fail when it should have. An expected file needs no such rule: the exit code
#   is part of the text that the file holds.
# - The default for the expected exit code is the one of a failed compilation
#   with `diag=`, and the one of success with `filecheck=`. Most tests with
#   annotations are tests of error messages.
# - A test whose output fails its check leaves the output text in a file with
#   the suffix `.actual` beside the test file, so that a person can compare it
#   with the expected file, or make it the new expected file.
#


@dataclass(frozen=True)
class ToolOutput:
    """What one run of a tool produced."""

    exit_code: int

    standard_error: str
    """What the tool wrote to its standard error, as text in which each line
    ending of the platform has become a line feed."""

    standard_output: str
    """What the tool wrote to its standard output, in the same form.

    Only text survives in this form. Bytes that a tool writes to its standard
    output and that are not text, such as binary code, are not kept as they
    were."""


#
# `slangc` and the other tools that tests run share their exit codes. The three
# below are the ones that a tool returns when it works as designed, and they
# are the only ones that a test can expect. A tool returns 3 for an internal
# compiler error, which is a defect of the compiler, and a test must not make a
# defect its expected result.
#

SUCCESS_EXIT_CODE = 0
"""The exit code of a tool that succeeded."""

INVALID_COMMAND_LINE_EXIT_CODE = 1
"""The exit code of a tool that could not use its command line."""

FAILED_COMPILATION_EXIT_CODE = 2
"""The exit code of a tool for a compilation with errors."""

# A whole number, with or without a sign, as the value of an option can spell
# it.
#
_WHOLE_NUMBER = re.compile(r"[+-]?[0-9]+")

# The exit codes that a test can expect.
#
_EXPECTABLE_EXIT_CODES = (
    SUCCESS_EXIT_CODE,
    INVALID_COMMAND_LINE_EXIT_CODE,
    FAILED_COMPILATION_EXIT_CODE,
)


def run_tool(command_line: list[str], settings: RunSettings) -> ToolOutput:
    """Run a tool and wait for its output.

    `command_line` is the path of the executable followed by its arguments.

    Raises `subprocess.TimeoutExpired` when the tool takes longer than the
    settings allow; the tool has been stopped by then. Raises `OSError` when the
    tool cannot be started.
    """
    # A tool gets no standard input, so that a tool that tries to read it sees
    # the end of the input at once, instead of waiting for the person who
    # started the run to type something.
    #
    completed = subprocess.run(
        command_line,
        stdin=subprocess.DEVNULL,
        capture_output=True,
        timeout=settings.timeout_in_seconds,
    )
    return ToolOutput(
        exit_code=completed.returncode,
        standard_error=_decode_tool_text(completed.stderr),
        standard_output=_decode_tool_text(completed.stdout),
    )


def describe_command_line(command_line: list[str]) -> str:
    """Describe the command line of a test in one line, for the details of its
    result.

    The line has the executable and its arguments with a space between them.
    An argument that has a space in it is not quoted.
    """
    return "Command line: " + " ".join(command_line)


def _decode_tool_text(data: bytes) -> str:
    """Decode what a tool wrote to a pipe as text, and turn the line endings
    of the platform into line feeds."""
    # The tools write their text as UTF-8. A tool can also write bytes that are
    # not text at all, such as binary code that a test sends to the standard
    # output. We replace the bytes that are not valid UTF-8 instead of failing.
    # The result is then of no use as code, and a test can only check the text
    # that came with it.
    #
    text = data.decode("utf-8", errors="replace")

    # On Windows, the C runtime of a tool writes every line feed of its text as a
    # carriage return and a line feed. We undo that, and we leave any other
    # carriage return alone, because it was part of what the tool meant to
    # write.
    #
    if os.linesep != "\n":
        text = text.replace(os.linesep, "\n")
    return text


def format_tool_output(output: ToolOutput) -> str:
    """Format the output of a tool as its output text: the one text that
    expected files hold and that `FileCheck` reads.

    The text has this form, which is the one that `slang-test` uses:

    ```
    result code = 0
    standard error = {
    <the standard error>
    }
    standard output = {
    <the standard output>
    }
    ```
    """
    return (
        f"result code = {output.exit_code}\n"
        f"standard error = {{\n{output.standard_error}}}\n"
        f"standard output = {{\n{output.standard_output}}}\n"
    )


EMPTY_SUCCESSFUL_OUTPUT_TEXT = format_tool_output(ToolOutput(SUCCESS_EXIT_CODE, "", ""))
"""The output text of a tool that succeeds and writes nothing."""


def has_both_check_options(directive: Directive) -> bool:
    """Does a directive have both `diag=` and `filecheck=`?

    Such a directive is a mistake: only one check can run for a test.
    """
    return DIAG_OPTION in directive.options and FILECHECK_OPTION in directive.options


def run_tool_and_check_output(
    directive: Directive,
    command_line: list[str],
    expected_and_actual_file_stem: str,
    settings: RunSettings,
    adjust_output: Callable[[ToolOutput], ToolOutput] | None = None,
) -> TestResult:
    """Run a tool for a test, check its output as the directive of the test
    asks, and get the result of the test.

    `command_line` is the path of the executable followed by its arguments.
    When `adjust_output` is given, the check is applied to what that function
    returns for the output of the tool.

    The module docstring defines `expected_and_actual_file_stem`.

    The result has the outcome `NOT_CHECKED` when the directive has
    `filecheck=` and the settings have no path to `FileCheck`. Otherwise the
    outcome is `PASSED` or `FAILED`. For a test that fails, the function writes
    the output text to the file with the suffix `.actual`.

    The directive must not have both `diag=` and `filecheck=`.

    Raises `subprocess.TimeoutExpired` when the tool or `FileCheck` takes longer
    than the settings allow, and `OSError` when either cannot be started or the
    test file cannot be read.
    """
    output = run_tool(command_line, settings)
    if adjust_output is not None:
        output = adjust_output(output)

    # A test that needs `FileCheck` cannot be judged without it. We find that
    # out after the tool has run, as `slang-test` does: the tool may have
    # written a file that another test of the test file waits for, and that
    # test would otherwise fail for a reason that has nothing to do with the
    # compiler.
    #
    if FILECHECK_OPTION in directive.options and settings.filecheck_path is None:
        return TestResult(Outcome.NOT_CHECKED)

    problems = find_output_problems(
        directive, output, expected_and_actual_file_stem, settings
    )
    if not problems:
        return TestResult(Outcome.PASSED)

    # The output of a test that fails goes to a file, so that a person can
    # compare it with what the test expects.
    #
    Path(f"{expected_and_actual_file_stem}.actual").write_text(
        format_tool_output(output), encoding="utf-8", newline="\n"
    )
    return TestResult(
        Outcome.FAILED, "\n".join([describe_command_line(command_line)] + problems)
    )


def find_output_problems(
    directive: Directive,
    output: ToolOutput,
    expected_and_actual_file_stem: str,
    settings: RunSettings,
) -> list[str]:
    """Find the problems of the output of a tool, by the check that a
    directive asks for.

    The module docstring defines `expected_and_actual_file_stem`. A test
    without the expected file that the stem names uses the path of the test
    file with the suffix `.expected`, and a test without either file expects
    `EMPTY_SUCCESSFUL_OUTPUT_TEXT`.

    Returns one message for each way in which the output is not what the test
    expects. The test passes when the list is empty. With `diag=` or
    `filecheck=`, a value of the option `exit-code=` that no test may expect
    also gives a message: that problem of the directive is found here, where
    the exit code is checked, as it is in `slang-test`.

    The directive must not have both `diag=` and `filecheck=`, and with
    `filecheck=` the settings must have a path to `FileCheck`.

    Raises `OSError` when the test file or `FileCheck` cannot be read or
    started, and `subprocess.TimeoutExpired` when `FileCheck` takes longer than
    the settings allow.
    """
    options = directive.options
    assert not has_both_check_options(directive)

    # The annotations of the test file are checked against the standard error
    # alone. Most tests with annotations expect errors, so the exit code that
    # such a test expects by default is the one of a failed compilation.
    #
    if DIAG_OPTION in options:
        problems = _find_exit_code_problems(
            options,
            output.exit_code,
            default_expected_exit_code=FAILED_COMPILATION_EXIT_CODE,
        )
        problems += find_annotation_problems(
            read_text_file(Path(directive.file_path)),
            options[DIAG_OPTION],
            output.standard_error,
            is_exhaustive=NON_EXHAUSTIVE_OPTION not in options,
        )
        return problems

    # The other two checks read the output text. `FileCheck` only looks for
    # what the check lines name, so it would not notice a failed compilation,
    # and we check the exit code as well. By default the test expects success.
    #
    output_text = format_tool_output(output)
    if FILECHECK_OPTION in options:
        problems = _find_exit_code_problems(
            options, output.exit_code, default_expected_exit_code=SUCCESS_EXIT_CODE
        )
        problems += _find_filecheck_problems(
            directive.file_path, options[FILECHECK_OPTION], output_text, settings
        )
        return problems

    # An expected file holds the whole output text, exit code included.
    #
    return _find_expected_file_problems(
        directive.file_path, expected_and_actual_file_stem, output_text
    )


def _find_exit_code_problems(
    options: dict[str, str], exit_code: int, default_expected_exit_code: int
) -> list[str]:
    """Find the problem of the exit code of a tool, or of the exit code that
    the test expects.

    The exit code must be the value of the option `exit-code=N` among the
    options of a directive, or `default_expected_exit_code` when the option is
    not among them.

    Returns a list with one message, or an empty list when there is no problem.
    """
    expected_exit_code_text = options.get(
        EXIT_CODE_OPTION, str(default_expected_exit_code)
    )

    # The value of the option can be any text. `slang-test` reads it as a whole
    # number (`_getExpectedExitCode`), so we accept every spelling of a whole
    # number, such as `02`. We report a wrong value before anything else,
    # because the exit code of the tool means nothing for a test that expects
    # the wrong thing.
    #
    wrong_value_message = (
        f"The value of the option '{EXIT_CODE_OPTION}' is "
        f"'{expected_exit_code_text}', and it must be 0, 1 or 2."
    )
    if _WHOLE_NUMBER.fullmatch(expected_exit_code_text) is None:
        return [wrong_value_message]
    expected_exit_code = int(expected_exit_code_text)
    if expected_exit_code not in _EXPECTABLE_EXIT_CODES:
        return [wrong_value_message]

    if exit_code != expected_exit_code:
        return [
            f"The exit code is {exit_code}, and the test expects "
            f"{expected_exit_code}."
        ]
    return []


def _find_filecheck_problems(
    file_path: str, prefix: str, output_text: str, settings: RunSettings
) -> list[str]:
    """Find the problem that `FileCheck` has with the output text of a tool.

    `FileCheck` checks `output_text` against the check lines of the test file
    at `file_path` that have the given prefix.

    Returns a list with one message, or an empty list when `FileCheck` has no
    problem.
    """
    assert settings.filecheck_path is not None

    # `FileCheck` takes the file with the check lines as its argument, and reads
    # the text to check from its standard input.
    #
    completed = subprocess.run(
        [str(settings.filecheck_path), file_path, f"--check-prefix={prefix}"],
        input=output_text.encode("utf-8"),
        capture_output=True,
        timeout=settings.timeout_in_seconds,
    )

    # `FileCheck` exits with zero when the text satisfies the check lines. Any
    # other exit code is a failure of the test, including the one for a test file
    # that has no check line with the prefix. What `FileCheck` writes to its
    # standard error explains the failure.
    #
    if completed.returncode == 0:
        return []
    return [_decode_tool_text(completed.stderr).rstrip("\n")]


def _find_expected_file_problems(
    file_path: str, expected_and_actual_file_stem: str, output_text: str
) -> list[str]:
    """Find the problem of the output text of a tool when it is compared with
    the expected file of a test.

    Returns a list with one message, or an empty list when the two are equal.
    """
    expected_file_description, expected_text = _read_expected_file(
        file_path, expected_and_actual_file_stem
    )
    if output_text == expected_text:
        return []

    # We show the difference in the form that `diff -u` has, with the expected
    # text as the old version and the output text as the new one.
    #
    difference = difflib.unified_diff(
        expected_text.split("\n"),
        output_text.split("\n"),
        fromfile=expected_file_description,
        tofile="the output of the tool",
        lineterm="",
    )
    return ["The output is not the expected output.\n" + "\n".join(difference)]


def _read_expected_file(
    file_path: str, expected_and_actual_file_stem: str
) -> tuple[str, str]:
    """Read the expected file of a test, and get a description of the file
    and its text.

    The description is for messages: it is the path of the file, or a text
    that says that the test has no expected file. In the second case the text
    is `EMPTY_SUCCESSFUL_OUTPUT_TEXT`: such a test expects the tool to succeed
    and to write nothing.
    """
    # A directive can have an expected file of its own, named after the
    # directive. A directive without one shares the file that is named after the
    # test file, which lets several directives of a file expect the same output.
    #
    for stem in (expected_and_actual_file_stem, file_path):
        expected_file_path = f"{stem}.expected"
        if os.path.isfile(expected_file_path):
            return expected_file_path, read_text_file(Path(expected_file_path))
    return "(no expected file)", EMPTY_SUCCESSFUL_OUTPUT_TEXT
