"""Tests of the `slangc` module.

Most of the tests do not run the compiler: the tests of the class
`RunningTheCommands` put a function of their own in the place of the one that
runs a tool. The tests of the class `ReadableCodeOnAPipe` do run the compiler,
and they are skipped when `build/Release/bin` has no `slangc`.
"""

import subprocess
import unittest
from unittest import mock

import runner
import slangc
import tooloutput
from command import Outcome, TestCommandFunction, TestResult
from directives import Directive, parse_directives
from fixtures import SETTINGS, TemporaryDirectoryTestCase
from slangc import (
    _TREAT_STDOUT_AS_CONSOLE_ARGUMENT,
    _add_common_arguments,
    _build_simple_command_arguments,
    _remove_embedded_source,
)
from tooloutput import ToolOutput, format_tool_output


def _parse_directive(line: str) -> Directive:
    """Parse the directive that a line holds, as a directive of
    `tests/a.slang`."""
    (directive,) = parse_directives("tests/a.slang", line)
    return directive


class ArgumentsOfASimpleCommand(unittest.TestCase):
    """`_build_simple_command_arguments` puts the arguments of `slangc` in the
    order that the simple commands need."""

    def _build_arguments_of_simple(self, line: str) -> list[str]:
        """Build the arguments of `slangc` for a `SIMPLE` directive."""
        return _build_simple_command_arguments(
            _parse_directive(line),
            should_pass_test_file=True,
            should_ask_for_readable_code=True,
        )

    def test_order_of_the_arguments(self):
        self.assertEqual(
            self._build_arguments_of_simple(
                "//TEST:SIMPLE(filecheck=CHECK): -target spirv -entry main"
            ),
            [
                "-treat-stdout-as-console",
                "-O0",
                "tests/a.slang",
                "-target",
                "spirv",
                "-entry",
                "main",
                "-validate-with-downstream-compiler",
            ],
        )

    def test_diagnostic_test_asks_for_machine_readable_diagnostics_first(self):
        self.assertEqual(
            self._build_arguments_of_simple("//TEST:SIMPLE(diag=CHECK): -target hlsl"),
            [
                "-treat-stdout-as-console",
                "-O0",
                "tests/a.slang",
                "-enable-machine-readable-diagnostics",
                "-target",
                "hlsl",
            ],
        )

    def test_test_file_and_request_for_readable_code_can_be_left_out(self):
        arguments = _build_simple_command_arguments(
            _parse_directive("//TEST:SIMPLE_EX: tests/b.slang -no-codegen"),
            should_pass_test_file=False,
            should_ask_for_readable_code=False,
        )
        self.assertEqual(arguments, ["-O0", "tests/b.slang", "-no-codegen"])

    def test_argument_for_the_command_is_not_passed_on(self):
        arguments = self._build_arguments_of_simple(
            "//TEST:SIMPLE: -g2 -preserve-embedded-source"
        )
        self.assertNotIn("-preserve-embedded-source", arguments)
        self.assertIn("-g2", arguments)


class ArgumentsOfEveryCommand(unittest.TestCase):
    """`_add_common_arguments` adds the optimization level and the arguments
    about validation that a directive calls for."""

    def _get_added_arguments(self, line: str) -> list[str]:
        """Get the arguments that `_add_common_arguments` adds for a directive:
        the ones in its result that the directive does not have."""
        directive = _parse_directive(line)
        arguments = list(directive.arguments)
        added_arguments = _add_common_arguments(arguments, directive)

        # We take each argument of the directive out once, so that an argument
        # that is added a second time stays in the result.
        #
        for argument in arguments:
            added_arguments.remove(argument)
        return added_arguments

    def test_no_optimization_unless_the_directive_chooses_a_level(self):
        self.assertEqual(
            self._get_added_arguments("//TEST:SIMPLE: -target hlsl"), ["-O0"]
        )
        for level in (
            "-O",
            "-O0",
            "-O1",
            "-O2",
            "-O3",
            "-Onone",
            "-Odefault",
            "-Ohigh",
            "-Omaximal",
        ):
            with self.subTest(level=level):
                self.assertEqual(
                    self._get_added_arguments(f"//TEST:SIMPLE: -target hlsl {level}"),
                    [],
                )

    def test_argument_that_only_starts_like_a_level_does_not_choose_one(self):
        self.assertEqual(
            self._get_added_arguments("//TEST:SIMPLE: -target hlsl -Ofast -DO1"),
            ["-O0"],
        )

    def test_optimization_level_goes_first_and_validation_goes_last(self):
        directive = _parse_directive("//TEST:SIMPLE: -target spirv -o")
        self.assertEqual(
            _add_common_arguments(list(directive.arguments), directive),
            ["-O0", "-target", "spirv", "-o", "-validate-with-downstream-compiler"],
        )

    def test_spirv_glsl_and_llvm_ir_are_validated(self):
        for target in (
            "spirv",
            "spirv-asm",
            "spirv-assembly",
            "glsl",
            "llvm-host-ir",
            "llvm-ir",
            "llvm-shader-ir",
        ):
            with self.subTest(target=target):
                self.assertEqual(
                    self._get_added_arguments(f"//TEST:SIMPLE: -target {target}"),
                    ["-O0", "-validate-with-downstream-compiler"],
                )

    def test_other_targets_and_no_target_are_not_validated(self):
        for arguments in ("-target hlsl", "-entry main", "-entry main -target"):
            with self.subTest(arguments=arguments):
                self.assertEqual(
                    self._get_added_arguments(f"//TEST:SIMPLE: {arguments}"), ["-O0"]
                )

    def test_first_target_decides(self):
        self.assertEqual(
            self._get_added_arguments("//TEST:SIMPLE: -target hlsl -target spirv"),
            ["-O0"],
        )

    def test_target_in_double_quotes_is_not_a_known_target(self):
        self.assertEqual(
            self._get_added_arguments('//TEST:SIMPLE: -target "spirv"'), ["-O0"]
        )

    def test_test_that_opts_out_is_not_validated(self):
        self.assertEqual(
            self._get_added_arguments(
                "//TEST:SIMPLE(no-downstream-validation): -target spirv"
            ),
            ["-O0", "-skip-spirv-validation"],
        )
        self.assertEqual(
            self._get_added_arguments(
                "//TEST:SIMPLE(no-downstream-validation): -target llvm-ir"
            ),
            ["-O0"],
        )


class RemovingEmbeddedSource(unittest.TestCase):
    """`_remove_embedded_source` replaces the text of each file in SPIR-V
    assembly, and leaves the rest of the assembly as it is."""

    def test_text_of_a_file_is_replaced_by_the_notice(self):
        assembly = "\n".join(
            [
                '%1 = OpString "tests/a.slang"',
                '%5 = OpString "//TEST:SIMPLE(filecheck=CHECK): -target spirv -g2',
                "// CHECK: OpEntryPoint",
                'string s = \\"quoted\\"',
                "void main() {}",
                '"',
                "%4 = OpExtInst %void %2 DebugSource %1 %5",
                "OpEntryPoint GLCompute %main",
                "",
            ]
        )
        self.assertEqual(
            _remove_embedded_source(assembly),
            "\n".join(
                [
                    '%1 = OpString "tests/a.slang"',
                    '%5 = OpString "// slang-test removed the embedded source',
                    "// Use `-preserve-embedded-source` to keep it explicitly",
                    '"',
                    "%4 = OpExtInst %void %2 DebugSource %1 %5",
                    "OpEntryPoint GLCompute %main",
                    "",
                ]
            ),
        )

    def test_assembly_without_embedded_source_only_gains_a_final_line_feed(self):
        assembly = '%1 = OpString "tests/a.slang"\nOpEntryPoint GLCompute %main'
        self.assertEqual(_remove_embedded_source(assembly), assembly + "\n")

    def test_empty_text_stays_empty(self):
        self.assertEqual(_remove_embedded_source(""), "")

    def test_string_that_no_debug_source_refers_to_is_kept(self):
        assembly = (
            '%7 = OpString "two\nlines"\n%4 = OpExtInst %void %2 DebugSource %1 %5\n'
        )
        self.assertEqual(_remove_embedded_source(assembly), assembly)

    def test_string_on_one_line_is_taken_to_end_at_a_later_line(self):
        # A string that ends on the line where it starts is taken to go on, as
        # the comment in `_remove_embedded_source` describes: the line after
        # the string is lost, because it ends with a double quote.
        #
        assembly = "\n".join(
            [
                '%5 = OpString "void main() {}"',
                '%6 = OpString "main"',
                "%4 = OpExtInst %void %2 DebugSource %1 %5",
                "",
            ]
        )
        self.assertEqual(
            _remove_embedded_source(assembly),
            "\n".join(
                [
                    '%5 = OpString "// slang-test removed the embedded source',
                    "// Use `-preserve-embedded-source` to keep it explicitly",
                    '"',
                    "%4 = OpExtInst %void %2 DebugSource %1 %5",
                    "",
                ]
            ),
        )


class RunningTheCommands(TemporaryDirectoryTestCase):
    """Each of the four command functions runs `slangc` with the command line
    of its command, and judges the test in the way of its command."""

    def _run_command(
        self,
        command_function: TestCommandFunction,
        test_file_text: str,
        output: ToolOutput,
        index: int = 0,
    ) -> tuple[TestResult, list[str]]:
        """Run a command function for the directive at `index` of a test file
        `a.slang` with the given text, which the function writes first.

        No tool runs: the function that would run `slangc` returns `output`.
        Returns the result of the test, and the arguments of `slangc` on the
        command line that the command function built.
        """
        file_path = self._write_file("a.slang", test_file_text)
        directive = parse_directives(file_path, test_file_text)[index]

        # The simple commands run their tool through `tooloutput`, and
        # `COMPILE` runs it itself, so we replace the function in both modules.
        #
        run_tool = mock.Mock(return_value=output)
        with (
            mock.patch.object(tooloutput, "run_tool", run_tool),
            mock.patch.object(slangc, "run_tool", run_tool),
        ):
            result = command_function(directive, SETTINGS)
        ((command_line, _settings), _) = run_tool.call_args
        self.assertEqual(command_line[0], str(SETTINGS.slangc_path))
        return result, command_line[1:]

    def test_simple_passes_the_test_file_and_asks_for_readable_code(self):
        result, arguments = self._run_command(
            slangc.run_simple_test, "//TEST:SIMPLE: -target hlsl", ToolOutput(0, "", "")
        )
        self.assertEqual(result.outcome, Outcome.PASSED)
        self.assertEqual(
            arguments,
            [
                "-treat-stdout-as-console",
                "-O0",
                self._get_path("a.slang"),
                "-target",
                "hlsl",
            ],
        )

    def test_simple_ex_does_not_pass_the_test_file(self):
        _, arguments = self._run_command(
            slangc.run_simple_ex_test,
            "//TEST:SIMPLE_EX: b.slang",
            ToolOutput(0, "", ""),
        )
        self.assertEqual(arguments, ["-treat-stdout-as-console", "-O0", "b.slang"])

    def test_command_line_simple_does_not_ask_for_readable_code(self):
        _, arguments = self._run_command(
            slangc.run_command_line_simple_test,
            "//TEST:COMMAND_LINE_SIMPLE: -target hlsl",
            ToolOutput(0, "", ""),
        )
        self.assertEqual(
            arguments, ["-O0", self._get_path("a.slang"), "-target", "hlsl"]
        )

    def test_command_line_simple_reads_the_expected_file_of_the_test_file(self):
        # The second directive has an expected file of its own, which a test of
        # `SIMPLE` reads, and which a test of `COMMAND_LINE_SIMPLE` does not.
        #
        output = ToolOutput(0, "", "code\n")
        self._write_file("a.slang.expected", format_tool_output(output))
        self._write_file("a.slang.1.expected", "another text")
        for command, function, expected_outcome in (
            (
                "COMMAND_LINE_SIMPLE",
                slangc.run_command_line_simple_test,
                Outcome.PASSED,
            ),
            ("SIMPLE", slangc.run_simple_test, Outcome.FAILED),
        ):
            with self.subTest(command=command):
                text = f"//TEST:{command}:\n//TEST:{command}: -DX\n"
                result, _ = self._run_command(function, text, output, index=1)
                self.assertEqual(result.outcome, expected_outcome)

    def test_simple_command_checks_spirv_without_its_embedded_source(self):
        assembly_with_embedded_source = "\n".join(
            [
                '%5 = OpString "void main() {}',
                '"',
                "%4 = OpExtInst %void %2 DebugSource %1 %5",
                "",
            ]
        )
        output = ToolOutput(0, "", assembly_with_embedded_source)
        expected_output = ToolOutput(
            0, "", _remove_embedded_source(assembly_with_embedded_source)
        )
        self._write_file("a.slang.expected", format_tool_output(expected_output))

        result, _ = self._run_command(
            slangc.run_simple_test, "//TEST:SIMPLE: -target spirv-asm -g2", output
        )
        self.assertEqual(result.outcome, Outcome.PASSED)

        result, arguments = self._run_command(
            slangc.run_simple_test,
            "//TEST:SIMPLE: -target spirv-asm -g2 -preserve-embedded-source",
            output,
        )
        self.assertEqual(result.outcome, Outcome.FAILED)
        self.assertNotIn("-preserve-embedded-source", arguments)

    def test_compile_removes_double_quotes_and_passes_when_slangc_succeeds(self):
        result, arguments = self._run_command(
            slangc.run_compile_test,
            '//TEST:COMPILE: -D "A B" -o tests/out/a.slang-module',
            ToolOutput(0, "", "anything\n"),
        )
        self.assertEqual(result.outcome, Outcome.PASSED)
        self.assertEqual(
            arguments, ["-O0", "-D", "A B", "-o", "tests/out/a.slang-module"]
        )

    def test_compile_fails_when_slangc_fails(self):
        result, _ = self._run_command(
            slangc.run_compile_test, "//TEST:COMPILE:", ToolOutput(2, "an error\n", "")
        )
        self.assertEqual(result.outcome, Outcome.FAILED)
        self.assertIn("an error", result.failure_details)


# The compiler that the tests of `ReadableCodeOnAPipe` run: the one that a run
# tests when its command line does not name another.
#
_SLANGC_PATH = (
    runner.REPOSITORY_ROOT
    / runner.DEFAULT_BIN_DIRECTORY
    / runner.get_executable_name("slangc")
)

# The first four bytes of a SPIR-V module on a little-endian machine: its magic
# number, 0x07230203.
#
_SPIRV_MAGIC_BYTES = b"\x03\x02\x23\x07"

# A program that compiles to SPIR-V without any option but the target.
#
_COMPUTE_SHADER_TEXT = """\
[shader("compute")]
[numthreads(1, 1, 1)]
void main()
{
}
"""


@unittest.skipUnless(_SLANGC_PATH.is_file(), f"there is no file '{_SLANGC_PATH}'")
class ReadableCodeOnAPipe(TemporaryDirectoryTestCase):
    """`slangc` writes binary code to a pipe in its readable form when its
    first argument is the option that the simple commands pass, and only
    then."""

    def setUp(self):
        super().setUp()
        self._shader_path = self._write_file("shader.slang", _COMPUTE_SHADER_TEXT)

    def _run_slangc(self, arguments: list[str]) -> subprocess.CompletedProcess:
        """Run `slangc` with the given arguments, and with pipes for its
        standard output and its standard error."""
        return subprocess.run(
            [str(_SLANGC_PATH)] + arguments,
            stdin=subprocess.DEVNULL,
            capture_output=True,
            timeout=300,
        )

    def test_spirv_is_bytes_without_the_option(self):
        completed = self._run_slangc([self._shader_path, "-target", "spirv"])
        self.assertEqual(completed.returncode, 0)
        self.assertTrue(completed.stdout.startswith(_SPIRV_MAGIC_BYTES))

    def test_spirv_is_assembly_with_the_option_as_the_first_argument(self):
        completed = self._run_slangc(
            [_TREAT_STDOUT_AS_CONSOLE_ARGUMENT, self._shader_path, "-target", "spirv"]
        )
        self.assertEqual(completed.returncode, 0)
        self.assertIn(b"OpEntryPoint GLCompute", completed.stdout)

    def test_option_at_a_later_position_is_an_unknown_option(self):
        completed = self._run_slangc(
            [self._shader_path, _TREAT_STDOUT_AS_CONSOLE_ARGUMENT, "-target", "spirv"]
        )
        self.assertNotEqual(completed.returncode, 0)
        self.assertIn(b"unknown command-line option", completed.stderr)

    def test_help_does_not_list_the_option(self):
        completed = self._run_slangc(["-help"])
        help_text = completed.stdout + completed.stderr

        # The help lists the options of the Slang library, such as `-target`.
        #
        self.assertIn(b"-target", help_text)
        self.assertNotIn(_TREAT_STDOUT_AS_CONSOLE_ARGUMENT.encode(), help_text)


if __name__ == "__main__":
    unittest.main()
