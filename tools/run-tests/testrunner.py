"""Tests of the `runner` module. None of them runs the compiler."""

import contextlib
import io
import os
import subprocess
import unittest
from unittest import mock

import runner
from command import Outcome, TestResult
from directives import parse_directives
from fixtures import SETTINGS, TemporaryDirectoryTestCase


class FindingTestFiles(TemporaryDirectoryTestCase):
    """`find_test_files` finds the files whose names end with a suffix of a
    test file, and
    applies the prefixes of the command line."""

    def setUp(self):
        super().setUp()

        # `find_test_files` looks in the directory `tests` of the working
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
            runner.find_test_files([]),
            [
                "tests/a/one.slang",
                "tests/a/shader.hlsl",
                "tests/abc/three.slang",
                "tests/b/two.slang",
            ],
        )

    def test_prefixes_select_files_by_the_start_of_their_paths(self):
        self.assertEqual(
            runner.find_test_files(["tests/a"]),
            ["tests/a/one.slang", "tests/a/shader.hlsl", "tests/abc/three.slang"],
        )
        self.assertEqual(
            runner.find_test_files(["tests/a/", "tests\\b\\two"]),
            ["tests/a/one.slang", "tests/a/shader.hlsl", "tests/b/two.slang"],
        )
        self.assertEqual(runner.find_test_files(["tests/c"]), [])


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
    """A `Report` prints a line for each test that needs one, and the totals
    of the run."""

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


class ExitCodeOfARun(TemporaryDirectoryTestCase):
    """`main` returns 0 for a run without a failed test, 1 for a run with one,
    and 2 for a run that could not start or could not finish."""

    def setUp(self):
        super().setUp()

        # `main` changes the working directory.
        #
        original_directory = os.getcwd()
        self.addCleanup(os.chdir, original_directory)

        # The run of each test has one test file, which does not exist: the
        # tests replace the function that would read it.
        #
        patch = mock.patch.object(
            runner, "find_test_files", return_value=["tests/a.slang"]
        )
        patch.start()
        self.addCleanup(patch.stop)

    def _call_main(self, arguments: list[str]) -> tuple[int, str]:
        """Call `main` with the given arguments.

        Returns the exit code, and what the run wrote to its standard error. A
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
        return exit_code, standard_error.getvalue()

    def _run_one_file(self, results_of_file: list | Exception) -> tuple[int, str]:
        """Call `main` for a run whose one test file has the given results,
        or cannot be tested because of the given exception.

        Returns what `_call_main` returns.
        """
        # The run gets a directory with a file that has the name of the
        # compiler, and a manifest without rows, so that it does not depend on
        # what the checkout has.
        #
        self._write_file(runner.get_executable_name("slangc"))
        manifest_path = self._write_file("manifest.tsv", "path\tdisposition\treasons\n")
        arguments = ["--bin-dir", str(self._directory), "--manifest", manifest_path]

        with mock.patch.object(
            runner, "run_tests_of_file", side_effect=[results_of_file]
        ):
            return self._call_main(arguments)

    def test_run_without_a_failed_test(self):
        exit_code, _ = self._run_one_file(
            [
                ("tests/a.slang", TestResult(Outcome.PASSED)),
                (
                    "tests/a.slang.1",
                    TestResult(Outcome.NOT_RUN, not_run_reason="no such command"),
                ),
            ]
        )
        self.assertEqual(exit_code, 0)

    def test_run_with_a_failed_test(self):
        exit_code, _ = self._run_one_file(
            [("tests/a.slang", TestResult(Outcome.FAILED, "details"))]
        )
        self.assertEqual(exit_code, 1)

    def test_run_that_cannot_finish(self):
        exit_code, standard_error = self._run_one_file(OSError("the file is gone"))
        self.assertEqual(exit_code, 2)
        self.assertIn("the file is gone", standard_error)

    def test_run_without_a_compiler(self):
        exit_code, standard_error = self._call_main(
            ["--bin-dir", self._get_path("missing")]
        )
        self.assertEqual(exit_code, 2)
        self.assertIn("slangc", standard_error)

    def test_command_line_that_cannot_be_used(self):
        for arguments in (
            ["--jobs", "0"],
            ["--jobs", "two"],
            ["--timeout", "-1"],
            ["--timeout", "nan"],
            ["--timeout", "inf"],
        ):
            with self.subTest(arguments=arguments):
                exit_code, standard_error = self._call_main(arguments)
                self.assertEqual(exit_code, 2)
                self.assertIn(arguments[1], standard_error)


if __name__ == "__main__":
    unittest.main()
