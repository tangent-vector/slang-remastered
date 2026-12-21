"""The test commands that run `slangc`, the command-line compiler, and check
what it does.

A test of a *simple command* runs `slangc` once and checks its output as
`tooloutput.run_tool_and_check_output` describes: against diagnostic
annotations, with `FileCheck`, or against an expected file. There are three
simple commands:

- `SIMPLE` compiles the test file with the arguments of the directive. When the
  target of the compilation is binary code, such as SPIR-V, and the code goes to
  the standard output, the test checks the readable form of the code: its
  disassembly, or a hex dump when the compiler has no disassembler for it.
- `SIMPLE_EX` is `SIMPLE` without the test file on the command line. The
  arguments of the directive name every input.
- `COMMAND_LINE_SIMPLE` is `SIMPLE` with two differences, which are those that
  the command has in `slang-test`. `slangc` writes binary code to its standard
  output as bytes, which the checks cannot read as text, so a test of this
  command sends such code to a file with `-o`. And every directive of the test
  file shares one expected file, the one that is named after the test file.

The fourth command, `COMPILE`, runs `slangc` with the arguments of the directive
alone, and passes when `slangc` succeeds. A test file uses it to build something
that its other tests need, such as a module that they import.

`COMMAND_FUNCTIONS` lists the four functions by the names of their commands.
"""

from command import Outcome, RunSettings, TestCommandFunction, TestResult
from directives import DIAG_OPTION, NO_DOWNSTREAM_VALIDATION_OPTION, Directive
from textfiles import split_like_slang_test, strip_spaces_and_tabs
from tooloutput import (
    SUCCESS_EXIT_CODE,
    ToolOutput,
    describe_command_line,
    run_tool,
    run_tool_and_check_output,
)

#
# # How the Commands Are Implemented
#
# Each command builds a command line for `slangc` from the directive of its
# test, runs it, and judges the test by what `slangc` did. The functions of the
# commands come first. "The Command Line of a Test" below says which arguments
# they add to those of the directive, and "Embedded Source in SPIR-V" says what
# the simple commands take out of the standard output before they check it.
#
# The functions follow `runSimpleTest`, `runSimpleCompareCommandLineTest` and
# `runCompile` in `tools/slang-test/slang-test-main.cpp`, and
# `addDefaultSlangOptimization` in `slang-test-optimization-options.h`.
#


def run_simple_test(directive: Directive, settings: RunSettings) -> TestResult:
    """Run a test of the command `SIMPLE`."""
    return _run_test_of_simple_command(
        directive,
        settings,
        should_pass_test_file=True,
        should_ask_for_readable_code=True,
        expected_and_actual_file_stem=directive.test_name,
    )


def run_simple_ex_test(directive: Directive, settings: RunSettings) -> TestResult:
    """Run a test of the command `SIMPLE_EX`."""
    return _run_test_of_simple_command(
        directive,
        settings,
        should_pass_test_file=False,
        should_ask_for_readable_code=True,
        expected_and_actual_file_stem=directive.test_name,
    )


def run_command_line_simple_test(
    directive: Directive, settings: RunSettings
) -> TestResult:
    """Run a test of the command `COMMAND_LINE_SIMPLE`."""
    # `slang-test` starts the `slangc` executable for a test of this command,
    # and reads its output through a pipe, so the test gets binary code as
    # bytes. `slang-test` also gives every directive of the test file the
    # expected file that is named after the file. The test files of the command
    # are written for both, so we do the same.
    #
    return _run_test_of_simple_command(
        directive,
        settings,
        should_pass_test_file=True,
        should_ask_for_readable_code=False,
        expected_and_actual_file_stem=directive.file_path,
    )


def run_compile_test(directive: Directive, settings: RunSettings) -> TestResult:
    """Run a test of the command `COMPILE`."""
    # `slang-test` passes the arguments of a `COMPILE` directive to `slangc`
    # without their double quotes, as a shell would, and it passes the arguments
    # of the simple commands with their quotes. We do the same for each command,
    # because the test files of each command are written for what they get.
    #
    # `runCompile` removes the quotes with the string escape handler of the
    # style `Space`, in which a quoted part has no escape sequences. Removing
    # every double quote therefore gives the same arguments.
    #
    arguments = [argument.replace('"', "") for argument in directive.arguments]

    # The test is judged by the exit code alone. Nothing reads what `slangc`
    # writes to its standard output, so we do not ask for the readable form of
    # binary code as we do for `SIMPLE` and `SIMPLE_EX`.
    #
    command_line = [str(settings.slangc_path)]
    command_line += _add_common_arguments(arguments, directive)
    output = run_tool(command_line, settings)

    if output.exit_code == SUCCESS_EXIT_CODE:
        return TestResult(Outcome.PASSED)
    return TestResult(
        Outcome.FAILED,
        f"{describe_command_line(command_line)}\n"
        f"slangc failed with the exit code {output.exit_code}.\n"
        f"{output.standard_error}",
    )


COMMAND_FUNCTIONS: dict[str, TestCommandFunction] = {
    "SIMPLE": run_simple_test,
    "SIMPLE_EX": run_simple_ex_test,
    "COMMAND_LINE_SIMPLE": run_command_line_simple_test,
    "COMPILE": run_compile_test,
}
"""The test commands of this module: the function for each command, by its
name."""


def _run_test_of_simple_command(
    directive: Directive,
    settings: RunSettings,
    should_pass_test_file: bool,
    should_ask_for_readable_code: bool,
    expected_and_actual_file_stem: str,
) -> TestResult:
    """Run a test of a simple command: run `slangc`, and check its output as
    the directive asks.

    The two flags are the parameters of `_build_simple_command_arguments`.
    `expected_and_actual_file_stem` is the parameter of
    `tooloutput.run_tool_and_check_output`.
    """
    arguments = _build_simple_command_arguments(
        directive, should_pass_test_file, should_ask_for_readable_code
    )
    command_line = [str(settings.slangc_path)] + arguments

    # A test of SPIR-V with debug information would find the text of its own
    # test file in the output, check lines included. We take that text out
    # before the check, unless the directive asks to keep it.
    #
    adjust_output = None
    if _should_remove_embedded_source(directive):
        adjust_output = _remove_embedded_source_from_output

    return run_tool_and_check_output(
        directive, command_line, expected_and_actual_file_stem, settings, adjust_output
    )


#
# ## The Command Line of a Test
#
# A directive gives the arguments that its author wants `slangc` to have.
# `SIMPLE` and `COMMAND_LINE_SIMPLE` put the path of the test file in front of
# them. We also add up to four arguments, so that every test is run in the way
# that suits a test suite without its directive having to ask for it:
#
# - No optimization, unless the directive chooses an optimization level. Most
#   tests do not look at optimized code, and the optimizer costs time.
# - Validation of the code that the compiler emits, for SPIR-V, GLSL and LLVM
#   IR. A test then fails when the compiler emits invalid code, even if the
#   test only looks for a few instructions in it.
# - For a directive with `diag=`, diagnostics in the machine-readable form,
#   which is the form that diagnostic annotations are compared with.
# - For `SIMPLE` and `SIMPLE_EX`, the readable form of binary code on the
#   standard output.
#
# The test files are written for `slang-test`, which does the same four things
# for a test. It adds the arguments for no optimization and for
# machine-readable diagnostics as we do. It adds the argument for validation
# for more targets than we do, and only when the machine has the validator.
# And it gets the readable form by other means: for `SIMPLE`, `SIMPLE_EX` and
# `COMPILE`, it runs the compiler through its programming interface, and tells
# it that the standard output is a console.
#
# We build the command line of each command in the order that `slang-test`
# uses, because the order matters to `slangc` in some cases, which the comments
# point out.
#

# The argument that makes `slangc` treat its standard output as a console, and
# so write binary code in its readable form instead of as bytes. `slangc` only
# accepts it as its first argument. `kTreatStdoutAsConsoleOption` in
# `source/slangc/main.cpp` defines and documents it.
#
_TREAT_STDOUT_AS_CONSOLE_ARGUMENT = "-treat-stdout-as-console"

# An argument that a directive of a simple command can have, and that is meant
# for the command and not for `slangc`. It keeps the embedded source in the
# SPIR-V that a test checks. "Embedded Source in SPIR-V" below describes it.
#
_PRESERVE_EMBEDDED_SOURCE_ARGUMENT = "-preserve-embedded-source"


def _build_simple_command_arguments(
    directive: Directive,
    should_pass_test_file: bool,
    should_ask_for_readable_code: bool,
) -> list[str]:
    """Build the arguments of `slangc` for a test of a simple command.

    `should_pass_test_file` says whether the path of the test file goes in
    front of the arguments of the directive. `should_ask_for_readable_code`
    says whether `slangc` is asked to write binary code to its standard output
    in its readable form.
    """
    arguments = []
    if should_pass_test_file:
        arguments.append(directive.file_path)

    # The annotations of a test with `diag=` are compared with diagnostics in
    # the machine-readable form. We ask for that form before any argument of
    # the directive, so that `slangc` also uses it for a diagnostic about one
    # of those arguments.
    #
    if DIAG_OPTION in directive.options:
        arguments.append("-enable-machine-readable-diagnostics")

    arguments += [
        argument
        for argument in directive.arguments
        if argument != _PRESERVE_EMBEDDED_SOURCE_ARGUMENT
    ]
    arguments = _add_common_arguments(arguments, directive)

    # `slangc` only accepts this argument as its first one.
    #
    if should_ask_for_readable_code:
        arguments.insert(0, _TREAT_STDOUT_AS_CONSOLE_ARGUMENT)
    return arguments


#
# The four tuples below repeat names that `slangc` accepts. `slangc` takes them
# from the tables of targets and of optimization levels in
# `source/core/slang-type-text-util.cpp`. A name that is added there for one of
# these targets, or for an optimization level, has to be added here too.
#

# The names that `slangc` accepts after `-target` for SPIR-V, as bytes and as
# assembly.
#
_SPIRV_TARGETS = ("spirv", "spirv-asm", "spirv-assembly")

# The name that `slangc` accepts after `-target` for GLSL.
#
_GLSL_TARGETS = ("glsl",)

# The names that `slangc` accepts after `-target` for LLVM IR.
#
_LLVM_IR_TARGETS = ("llvm-host-ir", "llvm-ir", "llvm-shader-ir")

# The spellings of an optimization level that can follow `-O` in an argument of
# `slangc`. The empty string is for `-O` alone.
#
_OPTIMIZATION_LEVELS = ("", "0", "none", "1", "default", "2", "high", "3", "maximal")


def _add_common_arguments(arguments: list[str], directive: Directive) -> list[str]:
    """Add the arguments that every command of this module gives to `slangc`:
    the one for no optimization, and the ones about validation.

    `arguments` are the arguments that the command has built from the
    directive. The result is a new list.
    """
    # A test of command-line diagnostics can end its arguments with an option
    # that lacks its value, and an argument that we put after it would become
    # that value. That speaks for putting our arguments in front. The arguments
    # about validation go after the arguments of the directive nevertheless,
    # because `slang-test` puts them there, and the test files are written
    # against a command line of that form.
    #
    result = arguments + _get_validation_arguments(directive)

    # The optimization level goes in front of the other arguments, for the
    # reason above, and as in `slang-test`.
    #
    if not any(_chooses_optimization_level(argument) for argument in result):
        result.insert(0, "-O0")

    return result


def _get_validation_arguments(directive: Directive) -> list[str]:
    """Get the arguments that tell `slangc` whether to validate the code that it
    emits for the test of a directive."""
    target = _find_target(directive.arguments)

    # A test whose code is invalid on purpose opts out of validation. For
    # SPIR-V, the environment variable `SLANG_RUN_SPIRV_VALIDATION` can also
    # make `slangc` run the validator, so for that target we tell `slangc` not
    # to validate, instead of only not asking for it.
    #
    if NO_DOWNSTREAM_VALIDATION_OPTION in directive.options:
        if target in _SPIRV_TARGETS:
            return ["-skip-spirv-validation"]
        return []

    # `slangc` runs a validator on the code that it emits when it gets
    # `-validate-with-downstream-compiler`, and reports an error when it has no
    # validator for the target. `slang-test` finds out which validators the
    # machine has before it asks. We do not find out, so we ask only for the
    # targets whose validator is a library of the Slang build itself:
    # `slang-glslang` validates SPIR-V and GLSL, and `slang-llvm` verifies
    # LLVM IR. On a build without one of the two libraries, the tests of its
    # targets fail. The validator of every other target is a separate program,
    # such as the compiler of another vendor, which many machines do not have.
    #
    if target in _SPIRV_TARGETS + _GLSL_TARGETS + _LLVM_IR_TARGETS:
        return ["-validate-with-downstream-compiler"]
    return []


def _find_target(arguments: tuple[str, ...]) -> str | None:
    """Find the name that follows the first `-target` in the arguments of a
    directive.

    Returns the name as the directive has it, with its double quotes if it has
    any, or `None` when there is no such name.
    """
    # A command line can name several targets. `slang-test` goes by the first
    # one when it decides about validation and about embedded source
    # (`_findTargetInArgs`), and so do we. A name in double quotes is equal to
    # none of the names that the callers know.
    #
    if "-target" not in arguments:
        return None
    target_option_index = arguments.index("-target")
    if target_option_index + 1 == len(arguments):
        return None
    return arguments[target_option_index + 1]


def _chooses_optimization_level(argument: str) -> bool:
    """Does an argument of `slangc` choose an optimization level?"""
    if not argument.startswith("-O"):
        return False
    return argument.removeprefix("-O") in _OPTIMIZATION_LEVELS


#
# ## Embedded Source in SPIR-V
#
# A simple command changes the output of `slangc` in one way before the output
# is checked.
#
# With debug information, the SPIR-V for a program holds the text of the files
# of the program, which is its *embedded source*. In SPIR-V assembly, the text
# of a file is the operand of an `OpString` instruction that a `DebugSource`
# instruction refers to:
#
#     %1 = OpString "tests/a.slang"
#     %5 = OpString "//TEST:SIMPLE(filecheck=CHECK): -target spirv -g2
#     // CHECK: OpEntryPoint
#     void main() {}
#     "
#     %4 = OpExtInst %void %2 DebugSource %1 %5
#
# The text of the test file includes its own check lines, so a pattern such as
# `OpEntryPoint` above would match the copy of itself, whatever the compiler
# emitted. `_remove_embedded_source` replaces the text with a short notice.
#
# The function does what `removeEmbeddedSourceFromSPIRV` in
# `tools/slang-test/slang-test-main.cpp` does, line by line, and its result is
# the text that expected files hold. It does not parse the assembly, and it is
# applied to whatever `slangc` wrote to its standard output for a SPIR-V target,
# which is not assembly when the compilation failed or when the code went to a
# file. For text without `DebugSource` instructions, the function only makes
# sure that the last line ends with a line feed.
#

# The lines that replace the text of a file in SPIR-V assembly. The notice names
# `slang-test` because expected files hold the notice in this form, and the
# same files serve both test runners.
#
_EMBEDDED_SOURCE_NOTICE = (
    "// slang-test removed the embedded source\n"
    f"// Use `{_PRESERVE_EMBEDDED_SOURCE_ARGUMENT}` to keep it explicitly\n"
    '"\n'
)


def _should_remove_embedded_source(directive: Directive) -> bool:
    """Does a directive name a SPIR-V target without asking to keep the
    embedded source?"""
    if _find_target(directive.arguments) not in _SPIRV_TARGETS:
        return False
    return _PRESERVE_EMBEDDED_SOURCE_ARGUMENT not in directive.arguments


def _remove_embedded_source_from_output(output: ToolOutput) -> ToolOutput:
    """Get the output of `slangc` with the embedded source removed from its
    standard output."""
    return ToolOutput(
        exit_code=output.exit_code,
        standard_error=output.standard_error,
        standard_output=_remove_embedded_source(output.standard_output),
    )


def _remove_embedded_source(spirv_assembly: str) -> str:
    """Remove the embedded source from SPIR-V assembly, and put a notice in
    the place of the text of each file.

    Returns the assembly with a line feed after every line. An empty text has
    no lines, and stays empty.
    """
    lines = split_like_slang_test(spirv_assembly, "\n")

    # First we collect the result ids of the strings that hold the text of a
    # file. The id is the last operand of a `DebugSource` instruction.
    #
    embedded_source_string_ids = set()
    for line in lines:
        stripped_line = strip_spaces_and_tabs(line)
        if " DebugSource " in stripped_line:
            embedded_source_string_ids.add(stripped_line.split(" ")[-1])

    # Then we copy the lines, and leave out the lines of each such string. A
    # string starts on the line of its `OpString` instruction, and goes on until
    # a line that ends with a double quote that has no backslash before it.
    #
    result = []
    is_in_embedded_source = False
    for line in lines:
        stripped_line = strip_spaces_and_tabs(line)

        # Inside the text of a file, we only look for its end.
        #
        if is_in_embedded_source:
            if _ends_string(stripped_line):
                is_in_embedded_source = False
            continue

        # Outside, we copy every line but the one that starts the text of a
        # file.
        #
        if _get_string_id(stripped_line) not in embedded_source_string_ids:
            result.append(line + "\n")
            continue

        # Of that line, we keep the start of the instruction, up to the double
        # quote that opens the string, and put the notice in the place of the
        # text. The quote is on the line of the instruction in any assembly.
        # For text that is not assembly and has no quote there, we drop the
        # line, as `slang-test` does.
        #
        opening_quote_index = line.find('"')
        if opening_quote_index != -1:
            result.append(line[: opening_quote_index + 1] + _EMBEDDED_SOURCE_NOTICE)

        # We look for the end of the string from the next line on, as
        # `slang-test` does. A string that ends on the line where it starts is
        # therefore taken to go on, up to the next line that ends with a double
        # quote. The text of a test file has several lines, so a string ends
        # on the line where it starts only when a test includes another file,
        # and the text of that file has no line feed.
        #
        is_in_embedded_source = True

    return "".join(result)


def _get_string_id(stripped_line: str) -> str | None:
    """Get the result id of the `OpString` instruction on a line of SPIR-V
    assembly, or `None` when the line has no such instruction."""
    if not stripped_line.startswith("%"):
        return None
    if " = OpString" not in stripped_line:
        return None
    return stripped_line.partition(" = OpString")[0]


def _ends_string(stripped_line: str) -> bool:
    """Does a line inside a string literal of SPIR-V assembly end the literal?"""
    if not stripped_line.endswith('"'):
        return False

    # A double quote after a backslash is part of the text of the string.
    #
    return not stripped_line.endswith('\\"')
