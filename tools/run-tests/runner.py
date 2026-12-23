"""The program `run-tests`: finding the tests of the test suite, or the tests
under another directory, running them, and reporting which of them pass.

`main` is the whole program. `README.md` in this directory is the guide for a
person who runs it.
"""

import argparse
import collections
import concurrent.futures
import math
import os
import re
import subprocess
import sys
import traceback
from pathlib import Path

import slangc
from command import Outcome, RunSettings, TestCommandFunction, TestResult
from directives import (
    DIAG_OPTION,
    FILECHECK_OPTION,
    ID_OPTION,
    WAIT_OPTION,
    Directive,
    DirectiveError,
    parse_directives,
)
from manifest import (
    DISPOSITIONS_OF_FILES_LEFT_OUT,
    ManifestError,
    is_left_out,
    read_manifest,
)
from textfiles import read_text_file, split_like_slang_test, strip_spaces_and_tabs
from tooloutput import (
    SUCCESS_EXIT_CODE,
    describe_command_line,
    format_tool_output,
    has_both_check_options,
    run_tool,
)

#
# # How a Run Is Organized
#
# A run has six steps:
#
# - Find the *test directory* of the run (`find_test_directory`), which is the
#   directory that the run takes its test files from.
# - Ask `slangc` which front end it has (`ask_slangc_for_front_end_name`).
# - Find the test files (`find_test_files`), without those that the run leaves
#   out because of the manifest (the `manifest` module).
# - Parse the directives of each file (the `directives` module). Each directive
#   is one test.
# - Run each test (`run_tests_of_file`), by handing its directive to the
#   function for its command. The `command` module defines what such a function
#   is, the `slangc` module holds the functions of the commands that run
#   `slangc`, and the `tooloutput` module holds what commands share: running a
#   tool and checking its output, for which it uses the `annotations` module.
# - Report the front end, the outcome of each test, and the totals (`Report`).
#
# The whole run has the root of the repository as its working directory. The
# paths of the test files are relative to it, the tools that a test starts
# inherit it, and the arguments of a directive name files relative to it.
#
# The unit of parallel work is the test file. The tests of one file run one
# after another, because a test can read a file that an earlier test of the same
# file writes. The tests of different files run at the same time. That is only
# correct when no test reads or writes a file that a test of another test file
# writes. Nothing checks that property; it is a rule for the people who write
# tests, and `slang-test` depends on the same rule.
#

REPOSITORY_ROOT = Path(__file__).resolve().parents[2]
"""The root of the repository that this program is part of."""

DEFAULT_TEST_DIRECTORY = "tests"
"""The path of the directory of the test suite, relative to the root of the
repository. That directory is the test directory of a run whose command line
names none."""

TEST_FILE_SUFFIXES = (
    ".slang.md",
    ".slang",
    ".hlsl",
    ".fx",
    ".glsl",
    ".vert",
    ".frag",
    ".geom",
    ".tesc",
    ".tese",
    ".comp",
    ".internal",
    ".ahit",
    ".chit",
    ".miss",
    ".rgen",
    ".c",
    ".cpp",
    ".cu",
)
"""The ends of the names of test files: a file under the test directory of a
run is a test file of the run when its name ends with one of them. A test file
without a directive has no tests.

The list is the one of `endsWithAllowedExtension` in
`tools/slang-test/slang-test-main.cpp`, so that both test runners read the same
files. A change to one list needs the same change to the other."""

DEFAULT_BIN_DIRECTORY = "build/Release/bin"
"""The directory of the executables that a run tests when its command line does
not name one, relative to the root of the repository."""

DEFAULT_MANIFEST_PATH = f"{DEFAULT_TEST_DIRECTORY}/manifest.tsv"
"""The manifest that a run uses when its command line does not name one, if the
file exists.

It is the manifest of the test suite, whichever test directory the run has. A
row of a manifest names a test file by its path relative to the root of the
repository, so a manifest is not tied to one test directory."""

COMMAND_FUNCTIONS: dict[str, TestCommandFunction] = {**slangc.COMMAND_FUNCTIONS}
"""The test commands that `run-tests` implements: the function for each
command, by the name of the command. To add the commands of another module, add
its `COMMAND_FUNCTIONS` to this dictionary."""

#
# The exit codes of `run-tests`.
#

_NO_TEST_FAILED_EXIT_CODE = 0
_TEST_FAILED_EXIT_CODE = 1
_RUN_NOT_COMPLETED_EXIT_CODE = 2


def main(arguments: list[str]) -> int:
    """Run the tests that a command line selects, and print the report.

    `arguments` are the arguments of the command line, without the name of the
    program. Returns the exit code of the program: 0 when no test failed, 1 when
    a test failed, and 2 when the run could not start or could not finish.

    The function makes the root of the repository the working directory, so a
    relative path in `arguments` is relative to that root. It also changes
    `sys.stdout` for the rest of the process, so that a character that the
    encoding of the stream cannot represent is printed as a question mark;
    `sys.stdout` must be a stream that has the method `reconfigure`.

    Raises `SystemExit` with the code 2 for a command line that it cannot use.
    """
    command_line_options = _parse_command_line(arguments)
    os.chdir(REPOSITORY_ROOT)

    # The details of a failed test can have any character in them, and the
    # encoding of the standard output cannot always represent it. A character
    # that it cannot represent is printed as a question mark.
    #
    sys.stdout.reconfigure(errors="replace")

    # An exception that reaches this point is not the result of a test. It is
    # an error of the machine, such as a test file that cannot be read or a
    # tool that cannot be started, or a defect of this program. We end the run
    # with an exit code of its own, so that a caller can tell a run that did
    # not finish from a run in which tests failed.
    #
    try:
        return _run_selected_tests(command_line_options)
    except Exception:
        traceback.print_exc()
        return _RUN_NOT_COMPLETED_EXIT_CODE


def _run_selected_tests(command_line_options: argparse.Namespace) -> int:
    """Run the tests that the options of a command line select, and print the
    report.

    Returns the exit code of the program. The working directory must be the
    root of the repository.

    Raises an exception for an error that is not the result of a test, such as
    an `OSError` for a test file that cannot be read.
    """
    # `RunSettings` requires the absolute path of each executable, so that the
    # file that the run checks below is the program that its tests start. We
    # make the directory of the executables absolute before we build the path
    # of an executable from it: from a relative directory `pathlib` builds a
    # relative path, and from the directory `.` a file name alone.
    #
    bin_directory = _get_absolute_path(command_line_options.bin_dir)

    # A run without a compiler cannot test anything, so we stop before the first
    # test instead of failing every test.
    #
    slangc_path = bin_directory / get_executable_name("slangc")
    if not slangc_path.is_file():
        print(
            f"error: there is no file '{slangc_path}'. Build the compiler, or "
            "name the directory of its executables with --bin-dir.",
            file=sys.stderr,
        )
        return _RUN_NOT_COMPLETED_EXIT_CODE

    # We make the path of `FileCheck` absolute for the same reason.
    #
    filecheck_path = command_line_options.filecheck
    if filecheck_path is not None:
        filecheck_path = _get_absolute_path(filecheck_path)

    # A run without `FileCheck` can still test something. A path to `FileCheck`
    # that names no file is a mistake of the person who started the run, though,
    # and we report it instead of reporting the tests that need `FileCheck` as
    # not checked.
    #
    if filecheck_path is not None and not filecheck_path.is_file():
        print(
            f"error: there is no FileCheck executable at '{filecheck_path}'.",
            file=sys.stderr,
        )
        return _RUN_NOT_COMPLETED_EXIT_CODE

    settings = RunSettings(
        slangc_path=slangc_path,
        filecheck_path=filecheck_path,
        timeout_in_seconds=command_line_options.timeout,
    )

    # A manifest that cannot be read, or that is malformed, would make us test
    # the wrong set of files, so the run does not start with one.
    #
    try:
        dispositions = _read_dispositions(command_line_options.manifest)
    except (OSError, ManifestError) as error:
        print(f"error: {error}", file=sys.stderr)
        return _RUN_NOT_COMPLETED_EXIT_CODE

    # A path that is not the path of a test directory is a mistake of the
    # person who started the run, such as a mistyped name, and we report it.
    # A run that went on would look for test files where there are none, or
    # would give them paths that no manifest and no expected file holds.
    #
    test_directory = find_test_directory(command_line_options.test_dir)
    if test_directory is None:
        print(
            f"error: '{command_line_options.test_dir}' is not the path of a test "
            "directory. --test-dir takes a directory under the root of the "
            "repository, by its path relative to that root, without '..', and with "
            "each name in the case that the file system lists.",
            file=sys.stderr,
        )
        return _RUN_NOT_COMPLETED_EXIT_CODE

    # The build makes a `slangc` for each front end of the compiler, in two
    # directories, and `--bin-dir` can name either of them, or any other
    # directory. The path of a directory does not establish the front end of
    # its `slangc`, so we ask the `slangc` of the run for the name before the
    # first test. A run whose `slangc` gives no name stops here, with or
    # without `--expect-front-end`, because its report could not say which
    # front end its results are for.
    #
    try:
        front_end_name = ask_slangc_for_front_end_name(settings)
    except FrontEndNameError as error:
        print(f"error: {error}", file=sys.stderr)
        return _RUN_NOT_COMPLETED_EXIT_CODE

    # A command line that has `--expect-front-end` is meant for one front end,
    # and its run stops here when `slangc` reports another. Without the option,
    # a run tests whichever front end `slangc` reports.
    #
    expected_front_end_name = command_line_options.expect_front_end
    if (
        expected_front_end_name is not None
        and front_end_name != expected_front_end_name
    ):
        print(
            f"error: '{slangc_path}' reports the front end '{front_end_name}', and "
            f"--expect-front-end names '{expected_front_end_name}'.",
            file=sys.stderr,
        )
        return _RUN_NOT_COMPLETED_EXIT_CODE

    # The report begins with the name, so that it says which front end the
    # results after it are for.
    #
    report = Report(is_verbose=command_line_options.verbose)
    report.print_front_end(slangc_path, front_end_name)

    selected_files = find_test_files(test_directory, command_line_options.prefixes)
    tested_files = [
        file_path
        for file_path in selected_files
        if not is_left_out(dispositions, file_path)
    ]

    # We hand the files to a pool of threads. A thread spends its time waiting
    # for the tools that it starts, so threads are enough to keep every processor
    # busy. `map` gives the results in the order of the files, which keeps the
    # report in the same order from one run to the next.
    #
    with concurrent.futures.ThreadPoolExecutor(command_line_options.jobs) as pool:
        results_of_files = pool.map(
            lambda file_path: run_tests_of_file(file_path, settings), tested_files
        )
        try:
            for results in results_of_files:
                for test_name, result in results:
                    report.count_and_print_result(test_name, result)

        # When the run cannot finish, the pool would still start the tests of
        # every file that is left before it lets the exception pass. We tell it
        # not to start them.
        #
        except BaseException:
            pool.shutdown(wait=False, cancel_futures=True)
            raise

    report.print_totals(left_out_file_count=len(selected_files) - len(tested_files))
    if report.has_failures():
        return _TEST_FAILED_EXIT_CODE
    return _NO_TEST_FAILED_EXIT_CODE


def _get_absolute_path(path: str | Path) -> Path:
    """Get an absolute path that names the same file as `path` names when the
    function is called.

    The function follows no symbolic link, and the file need not exist.
    """
    # `Path.absolute` only puts in front of a path what the path lacks, as the
    # platform itself would, so its result names the same file. We do not call
    # `os.path.abspath` for every path, because it also removes each `..`
    # component with the component before it, and the result can then name
    # another file on a POSIX platform, which follows a symbolic link before it
    # applies `..`.
    #
    path_from_pathlib = Path(path).absolute()
    if path_from_pathlib.is_absolute():
        return path_from_pathlib

    # Only a path of Windows gets here: before Python 3.12, `Path.absolute`
    # leaves a path that names a drive and no root, such as `D:bin`, as it is.
    # `os.path.abspath` makes such a path absolute, and its removal of `..` is
    # how Windows itself reads a path, so the result names the same file.
    #
    return Path(os.path.abspath(path))


def get_executable_name(tool_name: str) -> str:
    """Get the file name of the executable of a tool on this platform."""
    if os.name == "nt":
        return f"{tool_name}.exe"
    return tool_name


def _parse_command_line(arguments: list[str]) -> argparse.Namespace:
    """Parse the arguments of the command line of `run-tests` into its options.

    Raises `SystemExit` with the code 2, after printing a message, for
    arguments that are not a valid command line.
    """
    parser = argparse.ArgumentParser(
        prog="python tools/run-tests/run-tests.py",
        description="Run the tests of the test suite, or the tests under another "
        "directory, and report which of them pass.",
        epilog="A relative path is relative to the root of the repository.",
    )
    parser.add_argument(
        "prefixes",
        metavar="prefix",
        nargs="*",
        help="run only the test files whose paths start with one of the prefixes, "
        "for example tests/diagnostics/",
    )
    parser.add_argument(
        "--bin-dir",
        metavar="DIR",
        default=DEFAULT_BIN_DIRECTORY,
        help="the directory of the executables to test (default: %(default)s)",
    )
    parser.add_argument(
        "--expect-front-end",
        metavar="NAME",
        help="the name of the front end that the slangc to test must report, such "
        "as remastered. Without it, a run tests whichever front end that slangc "
        "reports.",
    )
    parser.add_argument(
        "--filecheck",
        metavar="PATH",
        type=Path,
        help="the FileCheck executable of LLVM. Without it, the tests that need "
        "FileCheck are not checked.",
    )
    parser.add_argument(
        "--test-dir",
        metavar="DIR",
        default=DEFAULT_TEST_DIRECTORY,
        help="the test directory, which the run takes its test files from: a "
        "directory under the root of the repository, by its path relative to that "
        "root (default: %(default)s)",
    )
    parser.add_argument(
        "--manifest",
        metavar="PATH",
        help="the test manifest, which says which test files are left out "
        f"(default: {DEFAULT_MANIFEST_PATH}, if that file exists)",
    )
    parser.add_argument(
        "--jobs",
        metavar="N",
        type=_parse_positive_integer,
        default=os.cpu_count(),
        help="the number of test files to work on at the same time "
        "(default: the number of processors)",
    )
    parser.add_argument(
        "--timeout",
        metavar="SECONDS",
        type=_parse_positive_number,
        default=300,
        help="how long one run of a tool may take (default: %(default)s)",
    )
    parser.add_argument(
        "-v",
        "--verbose",
        action="store_true",
        help="report every test, and not only the tests that fail",
    )
    return parser.parse_args(arguments)


def _parse_positive_integer(text: str) -> int:
    """Parse the value of a command-line option that must be a whole number
    greater than zero.

    Raises `argparse.ArgumentTypeError` for any other text.
    """
    error = argparse.ArgumentTypeError(
        f"'{text}' is not a whole number greater than zero"
    )

    # Only a text of the digits 0 to 9 is a whole number that is not negative.
    #
    if _DIGITS.fullmatch(text) is None:
        raise error

    # Of those numbers, only zero is not greater than zero.
    #
    value = int(text)
    if value == 0:
        raise error
    return value


# A text that has one or more of the digits 0 to 9, and nothing else.
#
_DIGITS = re.compile(r"[0-9]+")


def _parse_positive_number(text: str) -> float:
    """Parse the value of a command-line option that must be a finite number
    greater than zero.

    Raises `argparse.ArgumentTypeError` for any other text.
    """
    error = argparse.ArgumentTypeError(f"'{text}' is not a number greater than zero")
    try:
        value = float(text)
    except ValueError:
        raise error from None

    # `float` also accepts the texts `nan` and `inf`, whose values are not
    # finite numbers.
    #
    if not math.isfinite(value):
        raise error
    if value <= 0:
        raise error
    return value


def _read_dispositions(manifest_path: str | None) -> dict[str, str]:
    """Read the dispositions of the manifest that a run uses.

    `manifest_path` is the value of the option `--manifest`, or `None` when the
    command line does not have the option. Returns an empty dictionary when the
    run uses no manifest.

    Raises `OSError` when the manifest cannot be read, and `ManifestError` when
    it is malformed.
    """
    # A manifest that the command line names must exist, and reading it fails
    # when it does not. The default manifest is only used when it is there, so
    # that a run also works in a checkout that has none.
    #
    if manifest_path is not None:
        return read_manifest(Path(manifest_path))
    if os.path.isfile(DEFAULT_MANIFEST_PATH):
        return read_manifest(Path(DEFAULT_MANIFEST_PATH))
    return {}


# The argument that makes `slangc` print the name of its front end, and compile
# nothing. `printFrontEndNameIfRequested` in `source/slangc/main.cpp` implements
# and documents it.
#
_PRINT_FRONT_END_ARGUMENT = "-print-front-end"

# The whole standard output of a `slangc` that prints the name of its front
# end: the name, which is not empty, and a line feed. The pattern does not
# check the form of a name. `FrontEndDesc::name` in
# `source/slang/slang-front-end.h` states that form, and we do not state it a
# second time here.
#
_FRONT_END_NAME_LINE = re.compile(r"(.+)\n")


class FrontEndNameError(Exception):
    """The error that `ask_slangc_for_front_end_name` reports when it gets no
    name of a front end from a `slangc`."""


def ask_slangc_for_front_end_name(settings: RunSettings) -> str:
    """Ask the `slangc` of a run for the name of its front end.

    The build makes a `slangc` for each front end of the compiler, as
    `source/slang-remastered/slang-remastered.md` describes. With the argument
    `-print-front-end`, each of them prints the name of its front end, such as
    `legacy`, and its exit code is 0. A `slangc` that does not know the
    argument reports an unknown option instead, and its exit code is not 0.

    This function runs the `slangc` of the run, `settings.slangc_path`, with
    that argument, and returns the name: the one line of the standard output of
    the `slangc`, as `run_tool` gives that output, without the line feed and
    otherwise unchanged. The function does not compare the name with the names
    that the project gives its front ends, and what the `slangc` writes to its
    standard error does not change the result.

    Raises `FrontEndNameError` when `slangc` takes longer than
    `settings.timeout_in_seconds`, when its exit code is not 0, or when its
    standard output is anything but one line that is not empty and that ends
    with a line feed. Raises `OSError` when `slangc` cannot be started.
    """
    command_line = [str(settings.slangc_path), _PRINT_FRONT_END_ARGUMENT]
    message_start = (
        f"'{settings.slangc_path}' with the argument {_PRINT_FRONT_END_ARGUMENT}"
    )

    # `run_tool` stops a `slangc` that takes longer than the settings allow. We
    # take the name only from a `slangc` that finishes, and do not look at what
    # a stopped `slangc` wrote. Our error names the `slangc`, the argument and
    # the time, as the `subprocess.TimeoutExpired` does, and replaces it. A
    # `slangc` that cannot be started is an error of the machine, as any tool
    # that cannot be started is, and we let its `OSError` pass to the caller.
    #
    try:
        output = run_tool(command_line, settings)
    except subprocess.TimeoutExpired as expired:
        message = f"{message_start} did not finish within {expired.timeout} seconds."
        raise FrontEndNameError(message) from None

    # Both checks of the output report the same error.
    #
    error = FrontEndNameError(
        f"{message_start} did not print the name of its front end. It gave this "
        f"output:\n{format_tool_output(output)}"
    )

    # We take the name only from a `slangc` that succeeds. A `slangc` that
    # fails can also write one line to its standard output, such as the message
    # of an internal compiler error, and that line is not the name.
    #
    if output.exit_code != SUCCESS_EXIT_CODE:
        raise error

    # The standard output must then be the name and a line feed. We do not
    # guess at a name in a standard output of any other form.
    #
    name_line = _FRONT_END_NAME_LINE.fullmatch(output.standard_output)
    if name_line is None:
        raise error
    return name_line.group(1)


def find_test_directory(path: str) -> str | None:
    """Find the test directory that has a given path.

    The test directory of a run is a directory under the root of the
    repository, which must be the working directory. Its path has one form:
    the names of the directories from that root down to the test directory
    itself, each as the file system lists the name, with forward slashes
    between them, as in `tests/a`. A link to a directory counts as a
    directory, under the name of the link.

    `path` can be another way of writing that path: with `.` components, with
    extra slashes, and with backslashes that the platform reads as slashes, as
    in `./tests//a/`. Returns the path in its one form, or `None` when `path`
    is not the path of a test directory. The empty path and `.` are not, and
    neither is an absolute path, a path with a `..` component, or a path with a
    name that the file system lists otherwise, as in another case.

    Raises `OSError` when a directory on the way cannot be listed.
    """
    # The path of a test file is relative to the root of the repository, with
    # every name as the file system lists it, and three things are written to
    # match that path as text: a row of a manifest, a prefix of the command
    # line, which is compared with the start of the path, and an expected file
    # of a test whose `slangc` prints the path. The path of a test file begins
    # with the path of its test directory, so it has that form only when the
    # path of its test directory has it.
    #
    # `Path.parts` leaves out each `.` component and each extra slash, so a path
    # without a part is the empty path, or names the root of the repository.
    # That root cannot be a test directory: `$dirname` in a directive stands for
    # the directory part of the path of its test file, and the path of a test
    # file in the root has none.
    #
    components = Path(path).parts
    if not components:
        return None

    # We look for each component among the names of the directories that the
    # file system lists in the directory of the components before it. Asking
    # the file system whether `path` names a directory is not enough: a file
    # system that ignores case, as on Windows, also finds a directory by a name
    # in another case. We refuse such a name, `..`, and the first part of an
    # absolute path, none of which is listed. Turning such a path into the one
    # form takes a file system's rule for which paths name the same directory.
    #
    directory = Path()
    for component in components:
        listed_directory_names = [
            entry.name for entry in os.scandir(directory) if entry.is_dir()
        ]
        if component not in listed_directory_names:
            return None
        directory /= component
    return directory.as_posix()


def find_test_files(test_directory: str, prefixes: list[str]) -> list[str]:
    """Find the test files under a test directory.

    Returns their paths, sorted as strings. The paths are relative to the root
    of the repository, which must be the working directory, and have forward
    slashes. When `prefixes` is not empty, the result only has the paths that
    start with one of the prefixes. A prefix can have backslashes in the place
    of forward slashes.

    `test_directory` is the path of the test directory, as `find_test_directory`
    returns it, so each name in a returned path is as the file system lists it.
    """
    # The paths of the result begin with `test_directory`, so they have each
    # name as the file system lists it only when `test_directory` has.
    #
    assert find_test_directory(test_directory) == test_directory

    prefixes = [prefix.replace("\\", "/") for prefix in prefixes]

    files = []
    for directory, _, names in os.walk(test_directory):
        for name in names:
            # On Windows, the directories that `os.walk` gives have backslashes.
            #
            file_path = f"{directory}/{name}".replace("\\", "/")

            # A test file has one of the suffixes, and the run is about it when
            # there are no prefixes or its path starts with one of them.
            #
            if not file_path.endswith(TEST_FILE_SUFFIXES):
                continue
            if prefixes and not file_path.startswith(tuple(prefixes)):
                continue
            files.append(file_path)
    return sorted(files)


def run_tests_of_file(
    file_path: str, settings: RunSettings
) -> list[tuple[str, TestResult]]:
    """Run each test of a test file, unless the test cannot run.

    Returns the name and the result of each test of the file, in the order of
    the directives of the file. For a file whose directives cannot be parsed,
    the result is one failed test with the name of the file.

    Raises `OSError` when the file cannot be read. An exception that the
    function of a command raises also leaves this function, unless it is a
    `subprocess.TimeoutExpired`, which fails the test.
    """
    try:
        directives = parse_directives(file_path, read_text_file(Path(file_path)))
    except DirectiveError as error:
        return [(file_path, TestResult(Outcome.FAILED, str(error)))]

    # A directive with the option `id=` marks a test that makes something for
    # other tests of its file, such as a compiled module, and the tests that
    # need it name the id in the option `wait=`. We run the tests with an id
    # before the others, in the order of the file, so that a test that waits
    # runs after every test that it waits for, wherever in the file its
    # directive is.
    #
    # A test that waits runs whatever became of the tests that it waits for,
    # including a test that failed, that was not run, or that is disabled.
    # `slang-test` does the same.
    #
    directives_with_id = [d for d in directives if _get_id(d) is not None]
    other_directives = [d for d in directives if _get_id(d) is None]
    results_by_index = {}
    for directive in directives_with_id + other_directives:
        result = find_result_without_running(directive, directives)
        if result is None:
            result = run_test(directive, settings)
        results_by_index[directive.index] = result

    return [(d.test_name, results_by_index[d.index]) for d in directives]


def find_result_without_running(
    directive: Directive, directives_of_file: list[Directive]
) -> TestResult | None:
    """Find the result of a test that does not run.

    `directives_of_file` are all the directives of the test file, which some
    rules about a single directive depend on.

    Returns `None` for a test that can run. Otherwise the function returns a
    result with one of three outcomes:

    - `DISABLED` for a directive that is disabled
    - `FAILED` for a directive with a problem that `find_directive_problem`
      finds
    - `NOT_RUN` for a directive whose command `run-tests` does not implement
    """
    if not directive.is_enabled:
        return TestResult(Outcome.DISABLED)

    # We look for a problem of the directive before we look at its command,
    # because `slang-test` looks for such a problem without regard to the
    # command of the directive.
    #
    problem = find_directive_problem(directive, directives_of_file)
    if problem is not None:
        return TestResult(Outcome.FAILED, problem)

    # A command that we do not implement is not an error of the test. We report
    # the test as not run, so that the report shows what the run did not cover.
    #
    if directive.command not in COMMAND_FUNCTIONS:
        return TestResult(
            Outcome.NOT_RUN,
            not_run_reason=(
                f"run-tests does not implement the command {directive.command}"
            ),
        )

    return None


def run_test(directive: Directive, settings: RunSettings) -> TestResult:
    """Run the test of a directive, and get its result.

    The directive must be one for which `find_result_without_running` returns
    `None`. A test whose tool takes longer than the settings allow fails.
    """
    command_function = COMMAND_FUNCTIONS[directive.command]
    try:
        return command_function(directive, settings)
    except subprocess.TimeoutExpired as error:
        return TestResult(
            Outcome.FAILED,
            f"{describe_command_line(error.cmd)}\n"
            f"The tool did not finish within {error.timeout} seconds.",
        )


def find_directive_problem(
    directive: Directive, directives_of_file: list[Directive]
) -> str | None:
    """Find the problem of a directive that makes its test fail without being
    run.

    `directive` must be enabled, and `directives_of_file` are all the directives
    of its test file.

    Returns the message for the problem, or `None` when the directive has no
    such problem. The function looks for four problems, and returns the first
    that it finds in this order:

    - The directive has both `filecheck=` and `diag=`
    - The directive has both `id=` and `wait=`
    - The option `wait=` names an id that no directive of the file has
    - The expected file that is named after the directive exists, and the
      options of the directives of the file rule out that a test reads it

    The rules are those of `slang-test`, which applies them without regard to
    the command of a directive, to every test that it does not ignore for
    another reason (`_hasBothFileCheckAndDiag`, `_getWaitError` and
    `_findUnusedExpectedFile` in `tools/slang-test/slang-test-main.cpp`). A
    directive therefore fails for two checks that exclude each other even when
    its command runs no check. The value of the option `exit-code=` is not
    looked at here: `tooloutput.find_output_problems` reports a wrong value
    when it checks the exit code.
    """
    assert directive.is_enabled

    # With both options, only the annotations would be checked, and the check
    # lines for `FileCheck` would never be read. An author who writes both
    # believes that both checks happen.
    #
    if has_both_check_options(directive):
        return (
            "The options 'filecheck=' and 'diag=' cannot be used on the same "
            "directive, because only one check can run. Use one directive for "
            "each of them."
        )

    # A test with an id runs before the tests that wait, so it cannot wait
    # itself.
    #
    ids_waited_for = _get_ids_waited_for(directive)
    if ids_waited_for and _get_id(directive) is not None:
        return "A directive cannot have both the option 'id=' and the option 'wait='."

    # An id that no directive of the file has is most likely a misspelled name,
    # and the test would then run without the thing that it needs. The id of a
    # disabled directive counts: its author named a directive that exists.
    #
    ids_of_file = {_get_id(d) for d in directives_of_file} - {None}
    for id_waited_for in ids_waited_for:
        if id_waited_for not in ids_of_file:
            return (
                f"The option 'wait={id_waited_for}' names an id that no directive of "
                "the test file has."
            )

    # An expected file that no test reads misleads the people who find it.
    #
    ruled_out_expected_file = _find_expected_file_that_options_rule_out(
        directive, directives_of_file
    )
    if ruled_out_expected_file is not None:
        return (
            f"The file '{ruled_out_expected_file}' is never read, because the "
            "directive has the option 'filecheck=' or 'diag='. Remove the file, or "
            "remove the option."
        )

    return None


def _get_id(directive: Directive) -> str | None:
    """Get the id that the option `id=` gives to the test of a directive.

    Returns `None` for a directive without the option, and for an option with
    an empty value, which `slang-test` also takes to give no id.
    """
    return directive.options.get(ID_OPTION) or None


def _get_ids_waited_for(directive: Directive) -> list[str]:
    """Get the ids that the option `wait=` of a directive names.

    The ids are separated by `+`. The list is empty for a directive without the
    option, and for an option with an empty value. An id in the list can be
    empty, as in `wait=a++b`. No test has an empty id, so a directive that
    waits for one has a mistake.
    """
    ids = split_like_slang_test(directive.options.get(WAIT_OPTION, ""), "+")
    return [strip_spaces_and_tabs(id_waited_for) for id_waited_for in ids]


def _find_expected_file_that_options_rule_out(
    directive: Directive, directives_of_file: list[Directive]
) -> str | None:
    """Find the expected file that is named after a directive, when the options
    of the directives of the file rule out that any test reads it.

    Returns the path of the file, or `None` when there is no such file, or when
    the options do not rule out that a test reads it. `directive` must be
    enabled.

    Consider a test file `a.slang` with two directives:

    ```
    //TEST:SIMPLE(filecheck=CHECK): -target spirv
    //TEST:SIMPLE(diag=CHECK): -target spirv -DERROR
    ```

    Neither test reads an expected file, so `a.slang.1.expected`, which is named
    after the second directive, would be unused if it existed.
    """
    if _may_read_expected_file(directive):
        return None
    expected_file_path = f"{directive.test_name}.expected"
    if not os.path.isfile(expected_file_path):
        return None

    # The expected file that is named after the first directive has the name of
    # the test file alone, and that file is also the one that the other
    # directives of the file share when they have no expected file of their
    # own. We take it to be in use when such a directive exists.
    #
    if directive.index == 0:
        for other_directive in directives_of_file[1:]:
            if not _may_read_expected_file(other_directive):
                continue
            if not os.path.isfile(f"{other_directive.test_name}.expected"):
                return None

    return expected_file_path


def _may_read_expected_file(directive: Directive) -> bool:
    """Is a directive enabled, and without the options `filecheck=` and
    `diag=`?

    The test of such a directive is checked against an expected file, if its
    command checks the output of a tool at all. The answer does not depend on
    the command, so it is also true for a command that never reads an expected
    file, such as `COMPILE`. `slang-test` decides in the same way
    (`_readsExpectedFile`), and so both test runners report an expected file
    that the options rule out in the same cases.
    """
    if not directive.is_enabled:
        return False
    options = directive.options
    return FILECHECK_OPTION not in options and DIAG_OPTION not in options


class Report:
    """The report of a run: a line that names the `slangc` of the run and the
    front end that the `slangc` reports, a line for each test that needs one,
    and the totals."""

    def __init__(self, is_verbose: bool):
        """Start an empty report.

        A report that is verbose has a line for every test. Otherwise it only
        has lines for the tests that failed.
        """
        self._is_verbose = is_verbose
        self._counts = collections.Counter()
        self._not_run_reasons = collections.Counter()

    def print_front_end(self, slangc_path: Path, front_end_name: str) -> None:
        """Print the line that the report begins with: the `slangc` that the
        run tests, and the name of the front end that the `slangc` reports."""
        # We flush after the line, so that a person who watches a long run sees
        # at once which front end the run tests.
        #
        print(f"{slangc_path} reports the front end '{front_end_name}'.", flush=True)

    def count_and_print_result(self, test_name: str, result: TestResult) -> None:
        """Count the result of a test, and print the lines that the report has
        for the test, if it has any."""
        self._counts[result.outcome] += 1
        if result.outcome is Outcome.NOT_RUN:
            self._not_run_reasons[result.not_run_reason] += 1

        # A failed test is in capitals, so that it stands out among the lines
        # of a verbose report. We flush after it, so that a person who watches
        # a long run sees the failure as soon as the report gets to it.
        #
        if result.outcome is Outcome.FAILED:
            print(f"FAILED {test_name}")
            print(_indent(_truncate_details(result.failure_details)), flush=True)
            return

        # Only a verbose report has a line for a test with another outcome.
        #
        if not self._is_verbose:
            return
        if result.outcome is Outcome.NOT_RUN:
            print(f"{result.outcome.value} {test_name}: {result.not_run_reason}")
        else:
            print(f"{result.outcome.value} {test_name}")

    def has_failures(self) -> bool:
        """Did any test of the run fail?"""
        return self._counts[Outcome.FAILED] != 0

    def print_totals(self, left_out_file_count: int) -> None:
        """Print the totals of the run.

        `left_out_file_count` is the number of test files that the run left out
        because of the manifest.
        """
        print()
        print(", ".join(f"{self._counts[o]} {o.value}" for o in Outcome))

        # The tests that were not run are the part of the suite that this run
        # says nothing about, so we say why for each group of them.
        #
        for reason, count in self._not_run_reasons.most_common():
            print(f"  {count} {Outcome.NOT_RUN.value}: {reason}")
        if self._counts[Outcome.NOT_CHECKED]:
            print(
                f"  {self._counts[Outcome.NOT_CHECKED]} {Outcome.NOT_CHECKED.value}: "
                "the tests need FileCheck, and the command line does not say "
                "where FileCheck is"
            )
        if left_out_file_count:
            dispositions = " or ".join(f"'{d}'" for d in DISPOSITIONS_OF_FILES_LEFT_OUT)
            print(
                f"{left_out_file_count} test files left out, because the manifest "
                f"gives them the disposition {dispositions}"
            )


# The number of lines of the details of a failed test that the report shows.
# The details of a test with an expected file hold a listing of differences,
# which can be as long as the output of the compiler. The report stays readable
# with the start of it, and the file with the suffix `.actual` has the whole
# output.
#
_MAX_DETAIL_LINES = 100


def _truncate_details(details: str) -> str:
    """Truncate the details of a failed test to `_MAX_DETAIL_LINES` lines,
    followed by a line that gives the number of lines that are not shown."""
    lines = details.split("\n")
    if len(lines) <= _MAX_DETAIL_LINES:
        return details
    omitted_line_count = len(lines) - _MAX_DETAIL_LINES
    return "\n".join(
        lines[:_MAX_DETAIL_LINES] + [f"... ({omitted_line_count} more lines)"]
    )


def _indent(text: str) -> str:
    """Indent each line of a text by four spaces."""
    return "\n".join(f"    {line}" for line in text.split("\n"))
