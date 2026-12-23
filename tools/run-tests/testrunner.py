"""Tests of the `runner` module. None of them runs the compiler."""

import contextlib
import io
import os
import subprocess
import unittest
from pathlib import Path
from unittest import mock

import runner
from command import Outcome, TestResult
from directives import parse_directives
from fixtures import SETTINGS, TemporaryDirectoryTestCase
from tooloutput import ToolOutput


class AskingSlangcForTheNameOfItsFrontEnd(unittest.TestCase):
    """`ask_slangc_for_front_end_name` returns the name that `slangc` prints,
    and raises `FrontEndNameError` when it gets no name from `slangc`."""

    def _ask_slangc(self, output: ToolOutput) -> str:
        """Ask for the name of the front end of a `slangc` whose output is
        `output`.

        No tool runs: the function that would run `slangc` returns `output`.
        """
        with mock.patch.object(runner, "run_tool", return_value=output):
            return runner.ask_slangc_for_front_end_name(SETTINGS)

    def test_slangc_gets_the_argument_that_asks_for_the_name(self):
        output = ToolOutput(0, "", "legacy\n")
        with mock.patch.object(runner, "run_tool", return_value=output) as run_tool:
            runner.ask_slangc_for_front_end_name(SETTINGS)
        run_tool.assert_called_once_with(
            [str(SETTINGS.slangc_path), "-print-front-end"], SETTINGS
        )

    def test_name_is_the_line_that_slangc_prints(self):
        self.assertEqual(
            self._ask_slangc(ToolOutput(0, "", "remastered\n")), "remastered"
        )

    def test_line_that_a_failing_slangc_prints_is_not_a_name(self):
        with self.assertRaises(runner.FrontEndNameError) as raised:
            self._ask_slangc(ToolOutput(1, "", "legacy\n"))
        self.assertIn("legacy", str(raised.exception))

    def test_no_name_from_a_slangc_that_takes_too_long(self):
        expired = subprocess.TimeoutExpired(cmd=["slangc"], timeout=1)
        with mock.patch.object(runner, "run_tool", side_effect=expired):
            with self.assertRaises(runner.FrontEndNameError):
                runner.ask_slangc_for_front_end_name(SETTINGS)

    def test_only_one_line_with_text_and_a_line_feed_is_a_name(self):
        for standard_output in ("", "\n", "legacy", "legacy\nremastered\n"):
            with self.subTest(standard_output=standard_output):
                with self.assertRaises(runner.FrontEndNameError):
                    self._ask_slangc(ToolOutput(0, "", standard_output))


class FindingTestFiles(TemporaryDirectoryTestCase):
    """`find_test_files` finds the files under a test directory whose names end
    with a suffix of a test file, and applies the prefixes of the command
    line."""

    def setUp(self):
        super().setUp()

        # `find_test_files` requires the root of the repository as its working
        # directory.
        #
        original_directory = os.getcwd()
        self.addCleanup(os.chdir, original_directory)
        os.chdir(self._directory)

        for name in (
            "tests/b/two.slang",
            "tests/a/one.slang",
            "tests/a/one.slang.expected",
            "tests/a/shader.hlsl",
            "tests/a/notes.txt",
            "tests/abc/three.slang",
        ):
            self._write_file(name)

    def test_files_with_a_suffix_of_a_test_file_are_found_in_sorted_order(self):
        self.assertEqual(
            runner.find_test_files("tests", []),
            [
                "tests/a/one.slang",
                "tests/a/shader.hlsl",
                "tests/abc/three.slang",
                "tests/b/two.slang",
            ],
        )

    def test_prefixes_select_files_by_the_start_of_their_paths(self):
        self.assertEqual(
            runner.find_test_files("tests", ["tests/a"]),
            ["tests/a/one.slang", "tests/a/shader.hlsl", "tests/abc/three.slang"],
        )
        self.assertEqual(
            runner.find_test_files("tests", ["tests/a/", "tests\\b\\two"]),
            ["tests/a/one.slang", "tests/a/shader.hlsl", "tests/b/two.slang"],
        )
        self.assertEqual(runner.find_test_files("tests", ["tests/c"]), [])

    def test_only_the_files_under_the_test_directory_are_found(self):
        self.assertEqual(runner.find_test_files("tests/b", []), ["tests/b/two.slang"])

    def test_prefixes_are_not_relative_to_the_test_directory(self):
        self.assertEqual(
            runner.find_test_files("tests/b", ["tests/b/t"]), ["tests/b/two.slang"]
        )
        self.assertEqual(runner.find_test_files("tests/b", ["two"]), [])


class RunningTheTestsOfAFile(TemporaryDirectoryTestCase):
    """`run_tests_of_file` gives each directive of a file its outcome, and
    runs the tests in the order that `id=` and `wait=` call for."""

    def setUp(self):
        super().setUp()

        # The tests use a command of their own, which passes and records the
        # order in which its tests run.
        #
        self._run_order = []

        def run_recorded(directive, settings):
            self._run_order.append(directive.index)
            return TestResult(Outcome.PASSED)

        patch = mock.patch.dict(runner.COMMAND_FUNCTIONS, {"RECORDED": run_recorded})
        patch.start()
        self.addCleanup(patch.stop)

    def _get_results(self, text: str) -> list[TestResult]:
        """Run the tests of a test file with the given text, and get the
        results that `run_tests_of_file` returns, without the names of the
        tests."""
        file_path = self._write_file("a.slang", text)
        return [result for _, result in runner.run_tests_of_file(file_path, SETTINGS)]

    def test_results_have_the_names_of_the_tests_in_the_order_of_the_file(self):
        # The third test runs first, because it has an id. Its result is the
        # third nevertheless.
        #
        file_path = self._write_file(
            "a.slang",
            "//TEST:RECORDED(wait=module):\n"
            "//DISABLE_TEST:RECORDED:\n"
            "//TEST:RECORDED(id=module):\n",
        )
        results = runner.run_tests_of_file(file_path, SETTINGS)
        self.assertEqual(
            [(name, result.outcome) for name, result in results],
            [
                (file_path, Outcome.PASSED),
                (f"{file_path}.1", Outcome.DISABLED),
                (f"{file_path}.2", Outcome.PASSED),
            ],
        )
        self.assertEqual(self._run_order, [2, 0])

    def test_outcomes_of_enabled_and_disabled_directives_and_unimplemented_commands(
        self,
    ):
        results = self._get_results(
            "//TEST:RECORDED:\n//DISABLE_TEST:RECORDED:\n//TEST:UNKNOWN_COMMAND:\n"
        )
        self.assertEqual(
            [result.outcome for result in results],
            [Outcome.PASSED, Outcome.DISABLED, Outcome.NOT_RUN],
        )
        self.assertIn("UNKNOWN_COMMAND", results[2].not_run_reason)

    def test_disabled_directive_of_an_unimplemented_command_is_disabled(self):
        (result,) = self._get_results("//DISABLE_TEST:UNKNOWN_COMMAND:\n")
        self.assertEqual(result.outcome, Outcome.DISABLED)

    def test_directive_with_a_problem_fails_even_for_an_unimplemented_command(self):
        (result,) = self._get_results("//TEST:UNKNOWN_COMMAND(filecheck=A,diag=B):\n")
        self.assertEqual(result.outcome, Outcome.FAILED)

    def test_tests_with_an_id_run_first(self):
        self._get_results(
            "//TEST:RECORDED(wait=module):\n"
            "//TEST:RECORDED:\n"
            "//TEST:RECORDED(id=module):\n"
            "//TEST:RECORDED(id=other):\n"
        )
        self.assertEqual(self._run_order, [2, 3, 0, 1])

    def test_test_that_waits_for_a_disabled_test_runs(self):
        results = self._get_results(
            "//TEST:RECORDED(wait=module):\n//DISABLE_TEST:RECORDED(id=module):\n"
        )
        self.assertEqual(
            [result.outcome for result in results], [Outcome.PASSED, Outcome.DISABLED]
        )

    def test_file_that_cannot_be_parsed_is_one_failed_test(self):
        file_path = self._write_file(
            "a.slang", "//TEST:RECORDED:\n//DISABLED_TEST:RECORDED:\n"
        )
        ((name, result),) = runner.run_tests_of_file(file_path, SETTINGS)
        self.assertEqual(name, file_path)
        self.assertEqual(result.outcome, Outcome.FAILED)
        self.assertIn("DISABLED_TEST", result.failure_details)
        self.assertEqual(self._run_order, [])

    def test_file_without_directives_has_no_tests(self):
        file_path = self._write_file("b.slang", "void main() {}\n")
        self.assertEqual(runner.run_tests_of_file(file_path, SETTINGS), [])

    def test_tool_that_takes_too_long_fails_the_test(self):
        def run_forever(directive, settings):
            raise subprocess.TimeoutExpired(cmd=["slangc", "a.slang"], timeout=1)

        with mock.patch.dict(runner.COMMAND_FUNCTIONS, {"RECORDED": run_forever}):
            (result,) = self._get_results("//TEST:RECORDED:\n")
        self.assertEqual(result.outcome, Outcome.FAILED)
        self.assertIn("slangc a.slang", result.failure_details)

    def test_directive_with_a_problem_fails_without_running(self):
        (result,) = self._get_results("//TEST:RECORDED(filecheck=A,diag=B):\n")
        self.assertEqual(result.outcome, Outcome.FAILED)
        self.assertEqual(self._run_order, [])


class FindingProblemsOfADirective(TemporaryDirectoryTestCase):
    """`find_directive_problem` finds the problems of an enabled directive
    that make its test fail without being run."""

    def _find_problems(self, text: str) -> list[str | None]:
        """Find the problem of each enabled directive of a test file with the
        given text."""
        file_path = self._write_file("a.slang", text)
        directives = parse_directives(file_path, text)
        return [
            runner.find_directive_problem(directive, directives)
            for directive in directives
            if directive.is_enabled
        ]

    def test_directive_with_one_check_has_no_problem(self):
        self.assertEqual(
            self._find_problems(
                "//TEST:SIMPLE(filecheck=CHECK):\n//TEST:SIMPLE(diag=CHECK):\n"
            ),
            [None, None],
        )

    def test_both_checks_on_one_directive_are_a_problem(self):
        (problem,) = self._find_problems("//TEST:SIMPLE(filecheck=A,diag=B):\n")
        self.assertIn("filecheck=", problem)

    def test_waiting_for_ids_of_the_file_is_no_problem(self):
        # The second id belongs to a disabled directive, and it counts.
        #
        self.assertEqual(
            self._find_problems(
                "//TEST:SIMPLE(wait=one+two):\n"
                "//TEST:COMPILE(id=one):\n"
                "//DISABLE_TEST:COMPILE(id=two):\n"
            ),
            [None, None],
        )

    def test_waiting_for_an_id_that_no_directive_has_is_a_problem(self):
        first, second = self._find_problems(
            "//TEST:SIMPLE(wait=one+three):\n//TEST:COMPILE(id=one):\n"
        )
        self.assertIn("wait=three", first)
        self.assertIsNone(second)

    def test_empty_name_in_wait_is_a_problem_unless_it_is_the_last(self):
        first, second, *_ = self._find_problems(
            "//TEST:SIMPLE(wait=one++two):\n"
            "//TEST:SIMPLE(wait=one+two+):\n"
            "//TEST:COMPILE(id=one):\n"
            "//TEST:COMPILE(id=two):\n"
        )
        self.assertIn("wait=", first)
        self.assertIsNone(second)

    def test_empty_id_is_no_id(self):
        self.assertEqual(
            self._find_problems(
                "//TEST:SIMPLE(id=,wait=one):\n//TEST:COMPILE(id=one):\n"
            ),
            [None, None],
        )

    def test_id_and_wait_on_one_directive_are_a_problem(self):
        first, second = self._find_problems(
            "//TEST:COMPILE(id=one):\n//TEST:COMPILE(id=two,wait=one):\n"
        )
        self.assertIsNone(first)
        self.assertIn("both", second)

    def test_expected_file_of_a_directive_that_does_not_read_it_is_a_problem(self):
        text = (
            "//TEST:SIMPLE:\n"
            "//TEST:SIMPLE(filecheck=CHECK):\n"
            "//TEST:SIMPLE(diag=CHECK):\n"
        )
        self._write_file("a.slang.expected")
        self._write_file("a.slang.2.expected")
        first, second, third = self._find_problems(text)
        self.assertIsNone(first)
        self.assertIsNone(second)
        self.assertIn("a.slang.2.expected", third)

    def test_shared_expected_file_that_another_directive_reads_is_no_problem(self):
        # The second directive has no expected file of its own, so it reads the
        # file that is named after the first directive.
        #
        text = "//TEST:SIMPLE(filecheck=CHECK):\n//TEST:SIMPLE:\n"
        self._write_file("a.slang.expected")
        self.assertEqual(self._find_problems(text), [None, None])

    def test_shared_expected_file_that_no_directive_reads_is_a_problem(self):
        # Each second directive below leaves the shared file unread: the first
        # because it has an expected file of its own, which this test writes,
        # the second because its test is checked against annotations, and the
        # third because it is disabled.
        #
        self._write_file("a.slang.expected")
        self._write_file("a.slang.1.expected")
        for second_directive in (
            "//TEST:SIMPLE:",
            "//TEST:SIMPLE(diag=CHECK):",
            "//DISABLE_TEST:SIMPLE:",
        ):
            with self.subTest(second_directive=second_directive):
                first, *_ = self._find_problems(
                    f"//TEST:SIMPLE(filecheck=CHECK):\n{second_directive}\n"
                )
                self.assertIn("a.slang.expected", first)


class ReportingResults(unittest.TestCase):
    """A `Report` prints the line that names the `slangc` of the run and its
    front end, a line for each test that needs one, and the totals of the
    run."""

    def _capture_report(self, is_verbose: bool) -> str:
        """Capture what a report prints for one test of each outcome, with two
        tests that were not run, and for its totals."""
        printed = io.StringIO()
        with contextlib.redirect_stdout(printed):
            report = runner.Report(is_verbose)
            for test_name, result in (
                ("tests/a.slang", TestResult(Outcome.PASSED)),
                (
                    "tests/b.slang",
                    TestResult(Outcome.FAILED, "first line\nsecond line"),
                ),
                (
                    "tests/c.slang",
                    TestResult(Outcome.NOT_RUN, not_run_reason="no such command"),
                ),
                (
                    "tests/c.slang.1",
                    TestResult(Outcome.NOT_RUN, not_run_reason="no such command"),
                ),
                ("tests/d.slang", TestResult(Outcome.DISABLED)),
                ("tests/e.slang", TestResult(Outcome.NOT_CHECKED)),
            ):
                report.count_and_print_result(test_name, result)
            report.print_totals(left_out_file_count=3)
        return printed.getvalue()

    def test_first_line_names_the_slangc_and_its_front_end(self):
        printed = io.StringIO()
        with contextlib.redirect_stdout(printed):
            runner.Report(is_verbose=False).print_front_end(Path("slangc"), "legacy")
        self.assertEqual(printed.getvalue(), "slangc reports the front end 'legacy'.\n")

    def test_first_line_is_flushed(self):
        # The stream records which of its methods the report calls.
        #
        printed = mock.Mock(wraps=io.StringIO())
        with contextlib.redirect_stdout(printed):
            runner.Report(is_verbose=False).print_front_end(
                SETTINGS.slangc_path, "legacy"
            )
        printed.flush.assert_called()

    def test_report_names_the_failed_tests_and_gives_the_totals(self):
        self.assertEqual(
            self._capture_report(is_verbose=False),
            "FAILED tests/b.slang\n"
            "    first line\n"
            "    second line\n"
            "\n"
            "1 passed, 1 failed, 2 not run, 1 not checked, 1 disabled\n"
            "  2 not run: no such command\n"
            "  1 not checked: the tests need FileCheck, and the command line does "
            "not say where FileCheck is\n"
            "3 test files left out, because the manifest gives them the disposition "
            "'deferred' or 'drop'\n",
        )

    def test_verbose_report_names_every_test(self):
        self.assertEqual(
            self._capture_report(is_verbose=True).split("\n\n")[0],
            "passed tests/a.slang\n"
            "FAILED tests/b.slang\n"
            "    first line\n"
            "    second line\n"
            "not run tests/c.slang: no such command\n"
            "not run tests/c.slang.1: no such command\n"
            "disabled tests/d.slang\n"
            "not checked tests/e.slang",
        )

    def test_report_has_failures_only_after_a_failed_test(self):
        with contextlib.redirect_stdout(io.StringIO()):
            report = runner.Report(is_verbose=False)
            report.count_and_print_result("tests/a.slang", TestResult(Outcome.PASSED))
            report.count_and_print_result(
                "tests/c.slang",
                TestResult(Outcome.NOT_RUN, not_run_reason="no such command"),
            )
            self.assertFalse(report.has_failures())
            report.count_and_print_result(
                "tests/b.slang", TestResult(Outcome.FAILED, "details")
            )
            self.assertTrue(report.has_failures())

    def test_long_details_are_truncated(self):
        details = "\n".join(f"line {number}" for number in range(1, 151))
        printed = io.StringIO()
        with contextlib.redirect_stdout(printed):
            report = runner.Report(is_verbose=False)
            report.count_and_print_result(
                "tests/b.slang", TestResult(Outcome.FAILED, details)
            )
        lines = printed.getvalue().split("\n")
        self.assertEqual(lines[100], "    line 100")
        self.assertEqual(lines[101], "    ... (50 more lines)")


class MakingAPathAbsolute(unittest.TestCase):
    """`_get_absolute_path` returns an absolute path that names the same file
    as the path that it gets."""

    def test_components_of_a_relative_path_are_kept(self):
        # Removing `a/..` as text can change which file the path names on a
        # POSIX platform, which follows a symbolic link `a` before it applies
        # `..`. A test cannot make a symbolic link on every platform, so we
        # check that the function keeps the components of a path that
        # `Path.absolute` makes absolute.
        #
        self.assertEqual(
            runner._get_absolute_path("a/../b"), Path(os.getcwd(), "a", "..", "b")
        )

    def test_path_that_pathlib_leaves_relative_is_made_absolute(self):
        # Before Python 3.12, `Path.absolute` leaves a path of Windows that
        # names a drive and no root, such as `D:bin`, relative. The test has it
        # leave every path as it is, so that the test does not depend on the
        # platform or on the version of Python.
        #
        with mock.patch.object(Path, "absolute", lambda path: path):
            absolute_path = runner._get_absolute_path("b")
        self.assertEqual(absolute_path, Path(os.getcwd(), "b"))


class RunningTheTestsThatACommandLineSelects(TemporaryDirectoryTestCase):
    """`main` returns 0 for a run without a failed test, 1 for a run with one,
    and 2 for a run that could not start or could not finish. The settings of a
    run hold the absolute paths of its `slangc` and of its `FileCheck`. The
    report of a run that starts begins with the line that names its `slangc` and
    the front end that the `slangc` reports. The test directory of a run is the
    one whose path `--test-dir` gives, or `tests`, and a run does not start
    when `--test-dir` does not give the path of a test directory."""

    def setUp(self):
        super().setUp()

        # `main` changes the working directory.
        #
        original_directory = os.getcwd()
        self.addCleanup(os.chdir, original_directory)

        # A run works from the root of the repository, and does not start unless
        # its test directory is there. The run of each test gets the directory
        # of the test in the place of that root, with a directory `tests` in it,
        # so that the run does not depend on what the checkout has.
        #
        patch = mock.patch.object(runner, "REPOSITORY_ROOT", self._directory)
        patch.start()
        self.addCleanup(patch.stop)
        (self._directory / "tests").mkdir()

        # The run of each test has one test file, which does not exist: the
        # tests replace `run_tests_of_file`, which would read it. The
        # replacement of `find_test_files` below gives a run that file whatever
        # its test directory is, and tells a test what that test directory was.
        #
        patch = mock.patch.object(
            runner, "find_test_files", return_value=["tests/a.slang"]
        )
        self._find_test_files = patch.start()
        self.addCleanup(patch.stop)

        # No test of the class has a `slangc` that can be run, so the tests
        # replace the function that would ask it for the name of its front end.
        # A test can change what the replacement does, and can read from the
        # replacement the settings that the run called it with.
        #
        patch = mock.patch.object(
            runner, "ask_slangc_for_front_end_name", return_value="legacy"
        )
        self._ask_slangc_for_front_end_name = patch.start()
        self.addCleanup(patch.stop)

    def _call_main(self, arguments: list[str]) -> ToolOutput:
        """Call `main` with the given arguments.

        Returns the exit code of the run, and what the run wrote to its
        standard error and to its standard output, as the output of a tool. A
        command line that `main` cannot use counts as a run with the exit code
        that `main` raises `SystemExit` with.
        """
        # `main` changes a setting of the standard output, which only a stream
        # of the type that Python gives a program has. We give it such a stream
        # of our own, so that the setting of the real one stays as it is.
        #
        standard_output = io.TextIOWrapper(io.BytesIO(), encoding="utf-8")
        standard_error = io.StringIO()
        with (
            contextlib.redirect_stdout(standard_output),
            contextlib.redirect_stderr(standard_error),
        ):
            try:
                exit_code = runner.main(arguments)
            except SystemExit as error:
                exit_code = error.code

        # The stream wrote each line feed as the line ending of the platform,
        # and reading the stream from its start turns each one back.
        #
        standard_output.seek(0)
        return ToolOutput(
            exit_code=exit_code,
            standard_error=standard_error.getvalue(),
            standard_output=standard_output.read(),
        )

    def _run_one_file(
        self,
        results_of_file: list | Exception,
        further_arguments: tuple[str, ...] = (),
    ) -> ToolOutput:
        """Call `main` for a run whose one test file has the given results,
        or cannot be tested because of the given exception.

        `further_arguments` follow the options `--bin-dir` and `--manifest` on
        the command line. Returns what `_call_main` returns.
        """
        # The run gets a directory with a file that has the name of the
        # compiler, and a manifest without rows, so that it does not depend on
        # what the checkout has.
        #
        self._write_file(runner.get_executable_name("slangc"))
        manifest_path = self._write_file("manifest.tsv", "path\tdisposition\treasons\n")
        arguments = ["--bin-dir", str(self._directory), "--manifest", manifest_path]
        arguments += further_arguments

        with mock.patch.object(
            runner, "run_tests_of_file", side_effect=[results_of_file]
        ):
            return self._call_main(arguments)

    def test_run_without_a_failed_test(self):
        output = self._run_one_file(
            [
                ("tests/a.slang", TestResult(Outcome.PASSED)),
                (
                    "tests/a.slang.1",
                    TestResult(Outcome.NOT_RUN, not_run_reason="no such command"),
                ),
            ]
        )
        self.assertEqual(output.exit_code, 0)

    def test_run_with_a_failed_test(self):
        output = self._run_one_file(
            [("tests/a.slang", TestResult(Outcome.FAILED, "details"))]
        )
        self.assertEqual(output.exit_code, 1)

    def test_run_that_cannot_finish(self):
        output = self._run_one_file(OSError("the file is gone"))
        self.assertEqual(output.exit_code, 2)
        self.assertIn("the file is gone", output.standard_error)

    def test_run_without_a_compiler(self):
        output = self._call_main(["--bin-dir", self._get_path("missing")])
        self.assertEqual(output.exit_code, 2)
        self.assertIn("slangc", output.standard_error)

    def test_slangc_of_a_relative_bin_dir_has_an_absolute_path(self):
        # The run gets the directory of the test as its working directory, in
        # the place of the root of the repository, so that `--bin-dir .` names
        # the directory that holds its `slangc`. Its one test file has no tests.
        #
        slangc_path = self._write_file(runner.get_executable_name("slangc"))
        with mock.patch.object(runner, "run_tests_of_file", return_value=[]):
            output = self._call_main(["--bin-dir", "."])
        self.assertEqual(output.exit_code, 0)

        # The settings of the run must hold an absolute path that names the file
        # in the directory of the test. The run builds that path from the
        # working directory as the platform reports it, which can spell the
        # directory of the test in another way, as when the temporary directory
        # is behind a symbolic link, so we compare the files and not the texts
        # of the paths.
        #
        settings = self._ask_slangc_for_front_end_name.call_args.args[0]
        self.assertTrue(settings.slangc_path.is_absolute())
        self.assertTrue(settings.slangc_path.samefile(slangc_path))

        # The report must name the `slangc` by the absolute path of the
        # settings, and not by the relative path of the command line.
        #
        self.assertEqual(
            output.standard_output.split("\n")[0],
            f"{settings.slangc_path} reports the front end 'legacy'.",
        )

    def test_filecheck_path_that_is_a_file_name_alone_becomes_absolute(self):
        # The run gets the directory of the test as its working directory, in
        # the place of the root of the repository, so that `--filecheck
        # FileCheck` names the file that the test writes there.
        #
        filecheck_path = self._write_file("FileCheck")
        output = self._run_one_file([], ("--filecheck", "FileCheck"))
        self.assertEqual(output.exit_code, 0)

        # We compare the files and not the texts of the paths, because the run
        # can spell the directory of the test in another way than the test does.
        #
        settings = self._ask_slangc_for_front_end_name.call_args.args[0]
        self.assertTrue(settings.filecheck_path.is_absolute())
        self.assertTrue(settings.filecheck_path.samefile(filecheck_path))

    def test_first_line_of_the_report_of_a_run_names_the_front_end_of_its_slangc(self):
        output = self._run_one_file([])
        slangc_path = self._directory / runner.get_executable_name("slangc")
        self.assertEqual(output.exit_code, 0)
        self.assertEqual(
            output.standard_output.split("\n")[0],
            f"{slangc_path} reports the front end 'legacy'.",
        )

    def test_run_without_test_dir_takes_its_test_files_from_tests(self):
        self._run_one_file([])
        self._find_test_files.assert_called_once_with("tests", [])

    def test_run_with_test_dir_takes_its_test_files_from_that_directory(self):
        # The path of the command line has a `.` component and two extra
        # slashes, one at the end, and two of its slashes are backslashes where
        # the platform reads a backslash as a slash. The run must look for its
        # test files under the path that `find_test_directory` returns for it.
        #
        (self._directory / "tests/a").mkdir()
        self._run_one_file([], ("--test-dir", f"./tests{os.sep}{os.sep}a/"))
        self._find_test_files.assert_called_once_with("tests/a", [])

    @unittest.skipIf(os.name == "nt", "a symbolic link needs a privilege on Windows")
    def test_link_to_a_directory_can_be_the_test_directory(self):
        os.symlink("tests", self._directory / "link")
        self._run_one_file([], ("--test-dir", "link"))
        self._find_test_files.assert_called_once_with("link", [])

    def test_run_whose_test_dir_is_not_the_path_of_a_test_directory(self):
        self._write_file("tests/a/one.slang")
        for path in (
            "missing",
            "tests/a/one.slang",
            "tests/../tests",
            self._get_path("tests"),
            ".",
            "",
            # Where the file system tells cases apart, this path names no
            # directory. Where it ignores case, the path names `tests/a`, and
            # not by the names that the file system lists.
            #
            "TESTS/a",
        ):
            with self.subTest(path=path):
                output = self._run_one_file([], ("--test-dir", path))
                self.assertEqual(output.exit_code, 2)
                self.assertIn(f"'{path}' is not the path", output.standard_error)
        self._find_test_files.assert_not_called()

    def test_run_whose_slangc_reports_the_expected_front_end(self):
        output = self._run_one_file([], ("--expect-front-end", "legacy"))
        self.assertEqual(output.exit_code, 0)

    def test_run_whose_slangc_reports_another_front_end_than_expected(self):
        output = self._run_one_file([], ("--expect-front-end", "remastered"))
        self.assertEqual(output.exit_code, 2)
        self.assertIn("'legacy'", output.standard_error)
        self.assertIn("'remastered'", output.standard_error)

    def test_run_whose_slangc_does_not_print_the_name_of_its_front_end(self):
        self._ask_slangc_for_front_end_name.side_effect = runner.FrontEndNameError(
            "slangc printed no name"
        )
        output = self._run_one_file([])
        self.assertEqual(output.exit_code, 2)
        self.assertEqual(output.standard_error, "error: slangc printed no name\n")

    def test_command_line_that_cannot_be_used(self):
        for arguments in (
            ["--jobs", "0"],
            ["--jobs", "two"],
            ["--timeout", "-1"],
            ["--timeout", "nan"],
            ["--timeout", "inf"],
        ):
            with self.subTest(arguments=arguments):
                output = self._call_main(arguments)
                self.assertEqual(output.exit_code, 2)
                self.assertIn(arguments[1], output.standard_error)


if __name__ == "__main__":
    unittest.main()
