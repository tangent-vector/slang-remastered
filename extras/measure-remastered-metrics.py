#!/usr/bin/env python3
"""Measure the Slang Remastered metrics that can be read from source files.

Slang Remastered tracks its progress with a table of metrics, which
`docs/remastered/metrics.md` defines and records. This script measures the
metrics in that table that are properties of the source files of a checkout,
so that nobody has to build or run anything to get them.

Usage:

```text
python extras/measure-remastered-metrics.py [--checkout DIR]
                                            [--slang-rhi DIR] [--json]
```

Without `--checkout`, the script measures the checkout that contains it.

Two of the metrics say how much of Slang's public API the clients of the API
call. slang-rhi is one of those clients, so the script also reads the
slang-rhi source tree. Without `--slang-rhi`, the script looks for that tree
in the `external/slang-rhi` submodule of the measured checkout.

By default the script prints one line per metric: the value of the metric,
and then a label that says what the metric is. With `--json`, the script
prints a JSON document that holds the same metrics in the same order:

```text
{"metrics": [{"key": ..., "label": ..., "value": ...,
              "reason_not_measured": ...}, ...]}
```

Every metric has all four fields. A `key` is a name for the metric that
stays the same from one version of the script to the next, for programs to
refer to. A `value` is an integer, or null for a metric that the script did
not measure. A `reason_not_measured` is a string, or null for a metric that
the script measured.

The script does not measure a metric in three situations:

- Something that the script requires for the metric is absent: a file, a
  directory, a declaration or a macro.
- The script cannot read a structure that the metric depends on: the text of
  a file, the pairing of its brackets, the nesting of the statements of a
  function, or a Lua table.
- The source trees hold something that the definition of the metric does not
  cover, such as a second definition of a function that the definition
  takes to have one.

The script then reports the metric as not measured, and never as a number.
`docs/remastered/metrics.md` says, for each metric, what the script requires
and which structure it reads. In the default output, the line of the metric
has no value, and its label is followed by "not measured" and the reason.
The script measures some metrics together, and when it cannot measure one of
them, it reports all of them as not measured.

The document defines what counts for a metric by the form that a reference,
a call or a declaration has in the source text. The script passes over text
that has another form, and does not report it.

The exit status of the script is zero whenever it reported on every metric,
whether or not it measured every one.

The script reads files and never writes any. Each of its numbers describes
the files as they are on disk, including changes that are not committed.
"""

from __future__ import annotations

import argparse
import json
import re
import sys
from contextlib import contextmanager
from dataclasses import dataclass
from enum import Enum
from pathlib import Path
from typing import Callable, Iterable, Iterator, Union

# # Implementation
#
# Every metric in this file is a count of source files, or of things that we
# can recognize in their text, such as lines, declarations and calls.
#
# The script has to run in a fresh checkout with nothing but Python and its
# standard library, so that a measurement needs no build and no installed
# package. It therefore does without two things that a build has: a C++
# compiler, which could parse the source for us, and the Lua interpreter that
# reads the instruction definitions. So the script has no parser for the
# whole of C++ or of Lua. It reads only as much structure as a metric needs:
# pairs of brackets, the members of a type, the nesting of the statements of
# one function, and one Lua table. `docs/remastered/metrics.md` therefore
# defines each metric by the text that counts, and says where such a
# definition falls short of the idea that the metric stands for.
#
# The file reads from the top down:
#
# - The entry point, which parses the command line and prints the result
# - The places in the source trees that the metrics rest on
# - The list of metrics, as groups that are measured together
# - The sections that measure the groups, in the order of the list
# - The helpers that those sections share, for reading files and for reading
#   the structure of C++ text and of a Lua table
#
# Each section that measures has the same order: its constants, then the
# function or functions that measure its groups, and then the functions and
# types that those use.
#
# A failure while the script measures is reported in one of three ways:
#
# - The source trees do not allow a metric to be measured: something that
#   the script requires for the metric is absent, the script cannot read a
#   structure that the metric depends on, or the trees hold something that
#   the definition of the metric does not cover. The function that finds
#   this out raises `NotMeasuredError`, and `measure_all_metrics` turns the
#   error into "not measured" results.
#
#   A count that a renamed macro or a misread file made too low would look
#   like progress. So each measuring function requires the names that its
#   patterns start from to be declared where it looks for them, and each
#   function that reads brackets, statements or a Lua table checks the form
#   of what it reads.
#
#   These checks have limits. A pattern passes over a declaration that is
#   written in another form than the one that it matches. Where a function
#   reads a list of names from a file, its check passes while the file
#   declares one of them, so a name that moves to a file where the script
#   does not look stops counting without a report.
#   `docs/remastered/metrics.md` gives each form, and lists the names as
#   they were at the latest measurement point. Whoever adds a measurement
#   point checks those lists against the source, which is what finds a name
#   that has gone.
#
# - A file cannot be read from disk. The error of the operating system ends
#   the script.
#
# - The script contradicts itself. An `assert` states what the script expects
#   of its own parts.
#


# ## Entry Point


def main() -> int:
    """Measure the source trees that the command line names, and print the measurements."""
    # We need every measurement before we can print the first one in either
    # form: the default output has its values aligned in one column, and the
    # JSON output is one document.
    #
    arguments = parse_arguments()
    trees = SourceTrees(slang=arguments.checkout, slang_rhi=arguments.slang_rhi)
    measurements = measure_all_metrics(trees)

    if arguments.json:
        print(format_measurements_as_json(measurements))
    else:
        print(format_measurements_as_text(measurements))
    return 0


def parse_arguments() -> argparse.Namespace:
    """Parse the arguments of the command line, and fill in their defaults."""
    # The script lives in the `extras` directory of a Slang checkout, so the
    # checkout that contains it is the parent of the script's own directory.
    # That checkout is the default one to measure.
    #
    containing_checkout = Path(__file__).resolve().parent.parent

    parser = argparse.ArgumentParser(
        description="Measure the Slang Remastered metrics that can be read from source files.",
        epilog="docs/remastered/metrics.md defines each metric.",
    )
    parser.add_argument(
        "--checkout",
        type=Path,
        default=containing_checkout,
        metavar="DIR",
        help="root of the Slang checkout to measure (default: the checkout with this script)",
    )
    parser.add_argument(
        "--slang-rhi",
        type=Path,
        default=None,
        metavar="DIR",
        help="root of the slang-rhi source tree (default: external/slang-rhi in the checkout)",
    )
    parser.add_argument(
        "--json",
        action="store_true",
        help="print the measurements as a JSON document",
    )
    arguments = parser.parse_args()

    # The default location of slang-rhi depends on the checkout, which is
    # itself an argument, so we can only fill it in after parsing.
    #
    if arguments.slang_rhi is None:
        arguments.slang_rhi = arguments.checkout / "external" / "slang-rhi"
    return arguments


@dataclass(frozen=True)
class Measurement:
    """The result of measuring one metric."""

    key: str
    """The name by which programs refer to the metric."""

    label: str
    """A description of the metric for people."""

    value: int | None
    """The value of the metric, or `None` when the script did not measure it."""

    reason_not_measured: str | None
    """Why the script did not measure the metric, or `None` when it did.

    Exactly one of `value` and `reason_not_measured` is `None`.
    """

    def __post_init__(self) -> None:
        """Check that the measurement has either a value or a reason, and not both."""
        assert (self.value is None) != (self.reason_not_measured is None)


def format_measurements_as_text(measurements: list[Measurement]) -> str:
    """Format measurements as the default output: one line for each."""
    # The values are right-aligned in one column so that they are easy to
    # compare by eye. A metric that was not measured has no value, so we
    # leave its place in the column empty and give the reason after its label.
    #
    value_texts = [
        str(measurement.value) for measurement in measurements if measurement.value is not None
    ]
    value_width = max((len(text) for text in value_texts), default=0)

    lines = []
    for measurement in measurements:
        if measurement.value is None:
            lines.append(
                f"{'':>{value_width}}  {measurement.label}: "
                f"not measured ({measurement.reason_not_measured})"
            )
            continue
        lines.append(f"{measurement.value:>{value_width}}  {measurement.label}")
    return "\n".join(lines)


def format_measurements_as_json(measurements: list[Measurement]) -> str:
    """Format measurements as the JSON document that the module documentation describes."""
    metrics = [
        {
            "key": measurement.key,
            "label": measurement.label,
            "value": measurement.value,
            "reason_not_measured": measurement.reason_not_measured,
        }
        for measurement in measurements
    ]
    return json.dumps({"metrics": metrics}, indent=2)


# ## The Source Trees


@dataclass(frozen=True)
class SourceTrees:
    """The source trees that the script measures, and the places in them that the metrics rest on.

    Neither tree has to exist, and neither does any of the places. The
    functions that read a place report its absence with `NotMeasuredError`.
    `docs/remastered/metrics.md` defines the terms that the descriptions of
    the places use, such as "driver" and "reporting macro".
    """

    slang: Path
    """The root directory of the Slang checkout."""

    slang_rhi: Path
    """The root directory of the slang-rhi source tree."""

    @property
    def compiler_directory(self) -> Path:
        """The directory that holds the compiler's own code."""
        return self.slang / "source" / "slang"

    @property
    def ir_pass_directory(self) -> Path:
        """The directory that holds the IR passes."""
        return self.compiler_directory / "ir-passes"

    @property
    def emission_directory(self) -> Path:
        """The directory that holds the emitters."""
        return self.compiler_directory / "emission"

    @property
    def ast_directory(self) -> Path:
        """The directory whose headers define the classes of the AST."""
        return self.compiler_directory / "ast"

    @property
    def front_end_driver(self) -> Path:
        """The C++ file that runs the IR passes of the front end on one module."""
        return self.compiler_directory / "lower-to-ir" / "slang-lower-to-ir.cpp"

    @property
    def back_end_driver(self) -> Path:
        """The C++ file that runs the IR passes of the back end on a linked program."""
        return self.compiler_directory / "slang-emit.cpp"

    @property
    def target_header(self) -> Path:
        """The header that defines `CodeGenTarget` and declares the target-family predicates."""
        return self.compiler_directory / "slang-target.h"

    @property
    def diagnostic_sink_header(self) -> Path:
        """The header that defines `DiagnosticSink`."""
        return self.slang / "source" / "compiler-core" / "slang-diagnostic-sink.h"

    @property
    def reporting_macro_header(self) -> Path:
        """The header that defines the reporting macros."""
        return self.compiler_directory / "slang-diagnostics.h"

    @property
    def instruction_definition_file(self) -> Path:
        """The Lua file that defines the IR instructions."""
        return self.compiler_directory / "ir" / "slang-ir-insts.lua"

    @property
    def option_definition_file(self) -> Path:
        """The C++ file that describes the command-line options."""
        return self.compiler_directory / "slang-options.cpp"

    @property
    def include_directory(self) -> Path:
        """The directory that holds the headers of the public API."""
        return self.slang / "include"

    @property
    def main_api_header(self) -> Path:
        """The header that defines the COM interfaces and the reflection types."""
        return self.include_directory / "slang.h"

    @property
    def slang_rhi_source_directory(self) -> Path:
        """The directory that holds the code of slang-rhi."""
        return self.slang_rhi / "src"

    @property
    def render_test_directory(self) -> Path:
        """The directory that holds the code of the render test tool."""
        return self.slang / "tools" / "render-test"

    @property
    def example_directory(self) -> Path:
        """The directory that holds the examples."""
        return self.slang / "examples"

    @property
    def test_directory(self) -> Path:
        """The directory that holds the tests of the compiler."""
        return self.slang / "tests"


# ## The Metrics
#
# We measure metrics in groups. A group is the set of metrics that one
# function measures, and metrics share a function when their definitions rest
# on the same files and names. A group is also the unit that the script can
# fail to measure: when a function cannot measure one metric of its group,
# none of the metrics of the group has a value.
#


class NotMeasuredError(Exception):
    """An error that says why the script did not measure a group of metrics.

    The message of the error is the reason. The script prints it in the
    default output, in parentheses after the words "not measured", so it is a
    clause without a capital letter or a final period, such as "the file has
    no table called insts".
    """


@dataclass(frozen=True)
class MetricGroup:
    """A group of metrics that one function measures together."""

    label_of_key: dict[str, str]
    """The label of each metric in the group, by the key of the metric.

    The order of the entries is the order in which the script reports the metrics.
    """

    measure: Callable[[SourceTrees], dict[str, int]]
    """A function that measures the group, and returns the value of each metric by its key.

    The function raises `NotMeasuredError` when it cannot measure the group
    in the source trees.
    """


def get_metric_groups() -> list[MetricGroup]:
    """Get every group of metrics that the script measures, in the order of its report."""
    # This list is a function, and not a constant, only so that it can stand
    # at this point of the file, ahead of the measuring functions that it
    # names. A reader meets the complete list of metrics before the details
    # of any one of them.
    #
    # Each label is the name of the metric's row in the table of
    # `docs/remastered/metrics.md`, which defines every term that the labels
    # use. A change to a label has to change the name of the row with it,
    # and a test compares the two.
    #
    # Each key is a promise to the programs that read the JSON output. Once a
    # version of the script has reported a key, the key keeps its spelling
    # and its meaning. A change that makes a metric count something else
    # therefore gives the metric a new key, and records the old key in the
    # document, as the document describes under "When a Change Alters What a
    # Metric Rests On".
    #
    return [
        MetricGroup(
            label_of_key={
                "source_slang_lines": "Lines in `source/slang`",
            },
            measure=measure_source_slang_lines,
        ),
        MetricGroup(
            label_of_key={
                "ir_pass_file_pairs": "IR passes (file pairs in `source/slang/ir-passes`)",
            },
            measure=measure_ir_pass_file_pairs,
        ),
        MetricGroup(
            label_of_key={
                "pass_call_sites": "Pass call sites in `linkAndOptimizeIR`",
                "pass_call_sites_target_gated": (
                    "Pass call sites in `linkAndOptimizeIR` that are target-gated"
                ),
            },
            measure=measure_pass_call_sites,
        ),
        MetricGroup(
            label_of_key={
                "target_identity_references": "Target-identity references",
            },
            measure=measure_target_identity_references,
        ),
        MetricGroup(
            label_of_key={
                "diagnostic_sites_front_end_driver_only": (
                    "Diagnostic sites in pass files that only the front-end driver includes"
                ),
                "pass_files_with_diagnostic_sites_front_end_driver_only": (
                    "Pass files that only the front-end driver includes, with diagnostic sites"
                ),
                "diagnostic_sites_both_drivers": (
                    "Diagnostic sites in pass files that both drivers include"
                ),
                "pass_files_with_diagnostic_sites_both_drivers": (
                    "Pass files that both drivers include, with diagnostic sites"
                ),
                "diagnostic_sites_back_end_driver_only": (
                    "Diagnostic sites in pass files that only the back-end driver includes"
                ),
                "pass_files_with_diagnostic_sites_back_end_driver_only": (
                    "Pass files that only the back-end driver includes, with diagnostic sites"
                ),
                "diagnostic_sites_neither_driver": (
                    "Diagnostic sites in pass files that neither driver includes"
                ),
                "pass_files_with_diagnostic_sites_neither_driver": (
                    "Pass files that neither driver includes, with diagnostic sites"
                ),
                "diagnostic_sites_neither_driver_autodiff": (
                    "Diagnostic sites in autodiff pass files that neither driver includes"
                ),
            },
            measure=measure_pass_file_diagnostic_sites,
        ),
        MetricGroup(
            label_of_key={
                "diagnostic_sites_emission": "Diagnostic sites in `source/slang/emission`",
            },
            measure=measure_emission_diagnostic_sites,
        ),
        MetricGroup(
            label_of_key={
                "optimize_and_pray_sites_excluding_both_drivers_pass_files": (
                    "Optimize-and-pray diagnostic sites, "
                    "without the pass files that both drivers include"
                ),
                "optimize_and_pray_sites_including_both_drivers_pass_files": (
                    "Optimize-and-pray diagnostic sites, "
                    "with the pass files that both drivers include"
                ),
            },
            measure=measure_optimize_and_pray_sites,
        ),
        MetricGroup(
            label_of_key={
                "ir_opcodes": "IR opcodes",
            },
            measure=measure_ir_opcodes,
        ),
        MetricGroup(
            label_of_key={
                "ast_node_classes": "AST node classes",
            },
            measure=measure_ast_node_classes,
        ),
        MetricGroup(
            label_of_key={
                "command_line_options": "Command-line options",
            },
            measure=measure_command_line_options,
        ),
        MetricGroup(
            label_of_key={
                "public_api_com_interfaces": "Public API: COM interfaces",
                "public_api_com_interface_method_names": (
                    "Public API: method names of the COM interfaces"
                ),
                "public_api_reflection_method_names": (
                    "Public API: method names of the reflection types"
                ),
                "public_api_flat_sp_functions": "Public API: flat `sp*` functions",
                "public_api_flat_sp_reflection_functions": (
                    "Public API: flat `spReflection*` functions"
                ),
            },
            measure=measure_public_api,
        ),
        MetricGroup(
            label_of_key={
                "public_api_com_interface_method_names_in_use": (
                    "Public API in use: method names of the COM interfaces"
                ),
                "public_api_reflection_method_names_in_use": (
                    "Public API in use: method names of the reflection types"
                ),
            },
            measure=measure_public_api_in_use,
        ),
        MetricGroup(
            label_of_key={
                "slang_files_under_tests": "`.slang` files under `tests`",
            },
            measure=measure_slang_files_under_tests,
        ),
    ]


def measure_all_metrics(trees: SourceTrees) -> list[Measurement]:
    """Measure every metric, and get one measurement for each, in the order of the report."""
    measurements = []
    for group in get_metric_groups():
        # The measuring function of a group either returns a value for each
        # metric of the group, or raises an error that holds the reason why
        # the group has no values. In the second case we still report every
        # metric of the group, so that the output always lists every metric.
        #
        try:
            values = group.measure(trees)
        except NotMeasuredError as error:
            reason = str(error)
            for key, label in group.label_of_key.items():
                measurements.append(
                    Measurement(key=key, label=label, value=None, reason_not_measured=reason)
                )
            continue

        # A measuring function that returned values for other metrics than
        # the ones that its group lists would be a mistake in this file.
        #
        assert values.keys() == group.label_of_key.keys()
        for key, label in group.label_of_key.items():
            measurements.append(
                Measurement(key=key, label=label, value=values[key], reason_not_measured=None)
            )
    return measurements


# ## Lines in `source/slang`


def measure_source_slang_lines(trees: SourceTrees) -> dict[str, int]:
    """Measure the number of lines in all the files under `source/slang`.

    Returns the one value of the group, as `MetricGroup.measure` describes.
    """
    # We count the lines of every file, whatever its type, because the
    # metric is about how much there is to maintain under `source/slang`,
    # and the Slang, Lua and Markdown files there are part of that.
    #
    directory = require_directory(trees.compiler_directory)
    line_count = sum(count_newlines(path) for path in get_files(directory))
    return {"source_slang_lines": line_count}


def count_newlines(path: Path) -> int:
    """Count the newline characters in a file."""
    # Counting newline characters is what `wc -l` does, so a person can check
    # the metric with standard tools. The count is the same whether a
    # checkout ends its lines with a newline or with a carriage return and a
    # newline.
    #
    return path.read_bytes().count(b"\n")


# ## IR Passes
#
# A *pass file* is a C++ file that stands directly in the directory
# `source/slang/ir-passes`. An IR pass is conventionally one header and one
# implementation file whose names differ only in the suffix, so the number
# of such pairs among the pass files stands for the number of passes.
#


def measure_ir_pass_file_pairs(trees: SourceTrees) -> dict[str, int]:
    """Measure the number of pairs of a header and an implementation file among the pass files.

    The names of the two files of a pair differ only in the suffix. Returns
    the one value of the group, as `MetricGroup.measure` describes.
    """
    pass_files = get_pass_files(trees)
    header_stems = {path.stem for path in pass_files if path.suffix == ".h"}
    implementation_stems = {path.stem for path in pass_files if path.suffix == ".cpp"}
    return {"ir_pass_file_pairs": len(header_stems & implementation_stems)}


def get_pass_files(trees: SourceTrees) -> list[Path]:
    """Get the pass files of the Slang checkout.

    Raises `NotMeasuredError` when `source/slang/ir-passes` is not a
    directory, or when a directory nested in it holds a C++ file.
    """
    # A C++ file in a nested directory is not a pass file by the definition.
    # If we went on without it, a pass that a change moved there would stop
    # counting without a report. We do not count it either: the definitions
    # of the metrics for pass files identify a file by its name without the
    # directory, as a pair of files and an included header show, and they do
    # not say what a name means that occurs in two directories. So we
    # refuse to measure, and the change that nests a file has to extend the
    # definitions.
    #
    directory = require_directory(trees.ir_pass_directory)
    pass_files = get_cpp_files(directory)
    for path in pass_files:
        if path.parent != directory:
            raise NotMeasuredError(
                f"{path} is a C++ file in a directory nested in {directory}, "
                "which the definition of a pass file does not cover"
            )
    return pass_files


# ## Pass Call Sites in `linkAndOptimizeIR`
#
# `linkAndOptimizeIR` is the function that runs the back end's IR passes on
# a linked program. It invokes nearly every pass through the `SLANG_PASS`
# macro, so a use of that macro in the function is what we call a *pass call
# site*.
#
# A pass call site is *target-gated* when it is nested in a statement whose
# gating condition holds a target-identity reference, which a later section
# defines. The gating condition of a statement is the text that decides
# whether the statements nested in it run: the text in the parentheses of an
# `if`, a `for` or a `while` statement, and the text in the parentheses of a
# `switch` statement together with its labels.
#
# Finding the statements that a call site is nested in takes more than a
# regular expression. The section "Statements" near the end of the file
# reads the statements of a function body as a tree, and this section walks
# the tree. Each `Statement` of the tree has its *own text*, which is the
# code of the statement that is outside the statements nested in it: the
# text in the parentheses of an `if` statement, for example, or the whole
# of an expression statement.
#


# The name of the macro that invokes a pass.
#
PASS_MACRO_NAME = "SLANG_PASS"

# The start of a use of the macro that invokes a pass.
#
PASS_CALL_PATTERN = re.compile(r"\b" + PASS_MACRO_NAME + r"\s*\(")

# The name of the function that runs the back end's IR passes.
#
PASS_RUNNING_FUNCTION_NAME = "linkAndOptimizeIR"


def measure_pass_call_sites(trees: SourceTrees) -> dict[str, int]:
    """Measure the number of pass call sites, and of target-gated ones, in `linkAndOptimizeIR`.

    Returns the two values of the group, as `MetricGroup.measure` describes.
    """
    reference_recognizer = read_target_identity_reference_recognizer(trees)

    # A pass call site is defined by the macro, so the count means nothing
    # for a file that no longer defines the macro.
    #
    path = trees.back_end_driver
    require_macro_definition(path, PASS_MACRO_NAME)

    code = read_cpp_code(path)
    with naming_file_in_reason(path):
        body = get_function_body(code, PASS_RUNNING_FUNCTION_NAME)

        # The metrics count the passes that the back end runs only while the
        # function invokes them itself. If a change moved some uses of the
        # macro into another function of the file, the counts would fall
        # although no pass was gone.
        #
        if len(PASS_CALL_PATTERN.findall(code)) != len(PASS_CALL_PATTERN.findall(body)):
            raise NotMeasuredError(
                f"a use of {PASS_MACRO_NAME} lies outside {PASS_RUNNING_FUNCTION_NAME}"
            )
        return count_pass_call_sites(body, reference_recognizer)


def count_pass_call_sites(
    body: str,
    reference_recognizer: TargetIdentityReferenceRecognizer,
) -> dict[str, int]:
    """Count the pass call sites in the body of a function, and the target-gated ones among them.

    `body` is the code between the braces of the function.
    `reference_recognizer` is the recognizer for the checkout that the
    function is from. Returns the two counts by the keys of their metrics.

    Raises `NotMeasuredError` when `body` does not have the form that
    `parse_function_body` reads, or when a pass call site lies where
    its nesting cannot be read.
    """
    # We first read the body as a tree of statements, and then collect the
    # call sites from the tree, each with the gating conditions of the
    # statements that it is nested in. Whether a call site is target-gated
    # depends on those conditions alone.
    #
    statements = parse_function_body(body)
    call_sites = get_pass_call_sites(statements, gating_conditions=())
    target_gated_count = sum(
        1 for call_site in call_sites if is_target_gated(call_site, reference_recognizer)
    )
    return {
        "pass_call_sites": len(call_sites),
        "pass_call_sites_target_gated": target_gated_count,
    }


@dataclass(frozen=True)
class PassCallSite:
    """One pass call site."""

    gating_conditions: tuple[str, ...]
    """The gating conditions of the statements that the call site is nested in.

    The tuple has one condition for each of those statements that has a
    gating condition, from the outermost statement to the innermost one.
    """


def get_pass_call_sites(
    statements: Iterable[Statement],
    gating_conditions: tuple[str, ...],
) -> list[PassCallSite]:
    """Get the pass call sites in a sequence of statements and in the statements nested in them.

    `gating_conditions` are the gating conditions of the statements that
    the sequence as a whole is nested in, from the outermost to the
    innermost.

    Raises `NotMeasuredError` when a pass call site lies inside braces
    within the own text of a statement.
    """
    call_sites = []
    for statement in statements:
        # By definition, a call site in the own text of a statement is not
        # nested in that statement. For an `if` or a `switch` statement the
        # definition is exact: the program evaluates the text in the
        # parentheses before that text has decided anything. For a `for` or
        # a `while` loop it is a simplification: the program evaluates parts
        # of that text only after the condition has held, so a call site in
        # such a part does depend on the condition.
        #
        own_call_site_count = len(PASS_CALL_PATTERN.findall(statement.own_text))
        call_sites.extend([PassCallSite(gating_conditions)] * own_call_site_count)

        # The own text of a statement can hold braces: the body of a lambda,
        # for example. A call site in there could be nested in statements
        # that `parse_function_body` did not look at, and we would give
        # it the wrong conditions.
        #
        text_outside_braces = collapse_braces(statement.own_text)
        if len(PASS_CALL_PATTERN.findall(text_outside_braces)) != own_call_site_count:
            raise NotMeasuredError(
                f"a use of {PASS_MACRO_NAME} lies inside braces within a statement, "
                "where this script does not read the statements around it"
            )

        nested_conditions = gating_conditions
        if statement.gating_condition is not None:
            nested_conditions = gating_conditions + (statement.gating_condition,)
        call_sites.extend(get_pass_call_sites(statement.nested_statements, nested_conditions))
    return call_sites


def is_target_gated(
    call_site: PassCallSite,
    reference_recognizer: TargetIdentityReferenceRecognizer,
) -> bool:
    """Is a pass call site target-gated?

    A call site is target-gated when it is nested in a statement whose
    gating condition holds a target-identity reference.
    """
    for condition in call_site.gating_conditions:
        if reference_recognizer.count_references(condition) != 0:
            return True
    return False


# ## Target-Identity References
#
# We want the code that all targets share to ask about the properties of the
# target that the compiler is generating code for, and never about the
# identity of that target. A *target-identity reference* is a place where
# code names a target or asks whether the target belongs to a family of
# targets, in one of the two forms that we can recognize:
#
# - A reference to an enumerator of `CodeGenTarget`, the type that names
#   each target. Its enumerators that name no target do not count. We
#   cannot tell a reference that tests the target from one that only
#   returns or stores a target, so both count.
#
# - A call to a *target-family predicate*: a function that
#   `source/slang/slang-target.h` declares with the result type `bool`, a
#   name that begins with `is`, and a target as its first parameter. A call
#   to a function of this form asks whether the target is a certain target
#   or one of a family of targets, as a call to `isKhronosTarget` does. The
#   functions of the header that ask about a property of the target have
#   names that begin with other words, as `doesTargetSupportClassInstances`
#   does.
#
# The form of a predicate describes how the header names its functions at
# the fork point. The header states no such rule, and the document says what
# a change that departs from the form has to do.
#
# We read the names of the predicates from the header, so that the script
# has no list of its own to keep in step with the header. The document does
# have a list, which whoever adds a measurement point keeps in step.
#


# The head of the definition of `CodeGenTarget`, up to the opening brace of
# its list of enumerators, as in
# `enum class CodeGenTarget : SlangCompileTargetIntegral`.
#
CODE_GEN_TARGET_DEFINITION_HEAD_PATTERN = re.compile(
    r"\benum\s+class\s+CodeGenTarget\b[^{;]*(?=\{)"
)

# A reference to an enumerator of `CodeGenTarget`, as in `CodeGenTarget::HLSL`.
#
CODE_GEN_TARGET_ENUMERATOR_REFERENCE_PATTERN = re.compile(
    r"\bCodeGenTarget\s*::\s*(?P<enumerator>\w+)"
)

# The names of the enumerators of `CodeGenTarget` that name no target: two
# stand for the absence of a target, and one is the number of enumerators.
#
NON_TARGET_ENUMERATOR_NAMES = frozenset({"Unknown", "None", "CountOf"})

# A declaration of a target-family predicate, up to the type of its first
# parameter, as in `bool isKhronosTarget(TargetRequest* targetReq);`. A
# target is passed either as a `CodeGenTarget` or as the `TargetRequest`
# that holds one.
#
TARGET_FAMILY_PREDICATE_DECLARATION_PATTERN = re.compile(
    r"\bbool\s+(?P<name>is\w+)\s*\(\s*(?:CodeGenTarget\b|TargetRequest\s*\*)"
)


def measure_target_identity_references(trees: SourceTrees) -> dict[str, int]:
    """Measure the number of target-identity references in the C++ files under `source/slang`.

    Returns the one value of the group, as `MetricGroup.measure` describes.
    """
    # The names of the predicates come from one header, and the references
    # are counted in every C++ file of the compiler, that header included.
    #
    reference_recognizer = read_target_identity_reference_recognizer(trees)
    directory = require_directory(trees.compiler_directory)
    reference_count = sum(
        reference_recognizer.count_references(read_cpp_code(path))
        for path in get_cpp_files(directory)
    )
    return {"target_identity_references": reference_count}


class TargetIdentityReferenceRecognizer:
    """A recognizer of the target-identity references in the code of one Slang checkout.

    The recognizer holds what differs from one checkout to another: the
    names of the target-family predicates.
    """

    def __init__(self, predicate_names: Iterable[str]) -> None:
        """Make a recognizer for a checkout whose target-family predicates have the given names.

        The checkout must have at least one predicate.
        """
        self.predicate_names = frozenset(predicate_names)

        # With no name, the alternation of the pattern below would be empty,
        # and the pattern would match after every word that an opening
        # parenthesis follows, so every call would count.
        #
        assert self.predicate_names

        # A use of the name of one of the predicates as a function, as in
        # `isKhronosTarget(`. The group `result_type` matches the result type
        # that precedes the name in a declaration or a definition of the
        # predicate, and matches nothing in a call.
        #
        any_predicate_name_pattern = "|".join(sorted(self.predicate_names))
        self._predicate_use_pattern = re.compile(
            r"(?P<result_type>\bbool\s+)?\b(?:" + any_predicate_name_pattern + r")\s*\("
        )

    def count_references(self, code: str) -> int:
        """Count the target-identity references in C++ `code`.

        `code` is the code of C++ text, as `remove_non_code` defines it.
        """
        enumerator_reference_count = sum(
            1
            for reference_match in CODE_GEN_TARGET_ENUMERATOR_REFERENCE_PATTERN.finditer(code)
            if reference_match.group("enumerator") not in NON_TARGET_ENUMERATOR_NAMES
        )

        # A declaration or a definition of a predicate does not ask about
        # any target, so only the uses with no result type in front are
        # calls.
        #
        predicate_call_count = sum(
            1
            for use_match in self._predicate_use_pattern.finditer(code)
            if use_match.group("result_type") is None
        )

        return enumerator_reference_count + predicate_call_count


def read_target_identity_reference_recognizer(
    trees: SourceTrees,
) -> TargetIdentityReferenceRecognizer:
    """Read the target header of the Slang checkout, and get a recognizer for the checkout.

    Raises `NotMeasuredError` when the header is absent, when it does not
    define `CodeGenTarget` with the enumerators that this script treats as
    naming no target, or when it declares no target-family predicate.
    """
    path = trees.target_header
    code = read_cpp_code(path)
    with naming_file_in_reason(path):
        # The first form rests on the enumerators of `CodeGenTarget`, and on
        # our list of the ones that name no target. If a change renamed one
        # of those, every reference to its new name would count as a
        # reference to a target, and the value would rise although no code
        # asks anything new.
        #
        missing_names = NON_TARGET_ENUMERATOR_NAMES - get_target_enumerator_names(code)
        if missing_names:
            raise NotMeasuredError(
                "CodeGenTarget has no enumerator called " + " or ".join(sorted(missing_names))
            )

        # The second form rests on the predicates that the header declares.
        # A header with none is where we want the code to arrive, and it is
        # also what the header looks like when the predicates have moved to
        # another file, where their calls would silently stop counting. We
        # cannot tell the two apart, so the change that removes the last
        # predicate from the header has to change this script as well.
        #
        # The check passes while one predicate is left. When only some of
        # the predicates move to another file, their calls stop counting and
        # nothing reports it. The document lists the names of the predicates
        # at the latest measurement point, and whoever adds a measurement
        # point checks that list against the header.
        #
        predicate_names = {
            declaration_match.group("name")
            for declaration_match in TARGET_FAMILY_PREDICATE_DECLARATION_PATTERN.finditer(code)
        }
        if not predicate_names:
            raise NotMeasuredError("the file declares no target-family predicate")

    return TargetIdentityReferenceRecognizer(predicate_names)


def get_target_enumerator_names(code: str) -> set[str]:
    """Get the names of the enumerators of `CodeGenTarget` from the code that defines it.

    Raises `NotMeasuredError` when `code` does not define `CodeGenTarget` as
    an `enum class`, or when the braces of the definition are not closed.
    """
    definition_match = CODE_GEN_TARGET_DEFINITION_HEAD_PATTERN.search(code)
    if definition_match is None:
        raise NotMeasuredError("the file does not define CodeGenTarget as an enum class")
    enumerator_list_text, _ = get_bracketed_text(code, definition_match.end())

    # Each enumerator is a name, optionally followed by `=` and a value, and
    # commas separate the enumerators. The name is the first word of each
    # part, and a comma after the last enumerator leaves a part with no word.
    #
    names = set()
    for part in enumerator_list_text.split(","):
        name_match = re.match(r"\s*(\w+)", part)
        if name_match is not None:
            names.add(name_match.group(1))
    return names


# ## Diagnostic Sites
#
# A *diagnostic site* is a place where C++ code reports a diagnostic to a
# `DiagnosticSink`: a call to one of the sink's *reporting methods*, or a
# use of a *reporting macro*, which is a function-like macro of
# `slang-diagnostics.h` whose definition holds such a call. The reporting
# methods are the three public methods of the sink to which a caller passes
# the diagnostic to report, and `REPORTING_METHOD_NAMES` names them. We
# recognize a call by the name of the reporting method alone, whatever
# object it is called on.
#
# We want the compiler to report every diagnostic about a user's program
# while the front end works on one module. A diagnostic that the compiler
# can report only later, once the back end has linked and specialized a
# whole program, is what we call an *optimize-and-pray* diagnostic. The
# metrics of this section estimate how many diagnostic sites report
# diagnostics of each of these two kinds.
#
# We cannot tell from text when a pass runs, so we use a proxy. The front
# end runs IR passes on one module, the back end runs IR passes on a linked
# program, and the file that drives each of these sequences of passes
# includes the headers of the passes that it runs. We sort the pass files,
# which the section "IR Passes" defines, into four categories by which of
# the two drivers include the header of the file. The *header of a pass
# file* is the header among the pass files whose name differs from the name
# of the file at most in the suffix: a header is its own header, and the
# header of `N.cpp` is `N.h`.
#
# The section has three groups of metrics: the sites in the pass files of
# each category, the sites in the emitters, and the two totals of
# optimize-and-pray sites.
#


# The name of the class that code reports diagnostics to.
#
DIAGNOSTIC_SINK_CLASS_NAME = "DiagnosticSink"

# The names of the reporting methods of `DiagnosticSink`.
#
REPORTING_METHOD_NAMES = ("diagnose", "diagnoseRaw", "diagnoseWithoutSourceView")

# The start of a call to a reporting method through `->` or `.`, as in
# `sink->diagnose(`.
#
REPORTING_METHOD_CALL_PATTERN = re.compile(
    r"(?:->|\.)\s*(?:" + "|".join(REPORTING_METHOD_NAMES) + r")\s*\("
)

# The definition of a function-like macro, through the lines that it
# continues onto with a backslash, as in
# `#define SLANG_DIAGNOSE_UNEXPECTED(sink, pos, message) (sink)->diagnose(...)`.
#
FUNCTION_LIKE_MACRO_DEFINITION_PATTERN = re.compile(
    r"^[ \t]*#[ \t]*define[ \t]+(?P<name>\w+)\((?:\\.|[^\\\n])*", re.DOTALL | re.MULTILINE
)

# An `#include` directive with a quoted path whose last directory is
# `ir-passes`, as in `#include "slang/ir-passes/slang-ir-inline.h"`.
#
PASS_HEADER_INCLUDE_PATTERN = re.compile(
    r'^[ \t]*#[ \t]*include[ \t]*"(?:[^"\n]*/)?ir-passes/(?P<header_name>[^"/\n]+)"',
    re.MULTILINE,
)


def measure_pass_file_diagnostic_sites(trees: SourceTrees) -> dict[str, int]:
    """Measure the diagnostic sites in the pass files of each category, and the files with sites.

    Returns the nine values of the group, as `MetricGroup.measure` describes.
    """
    site_pattern = read_diagnostic_site_pattern(trees)

    # We first learn which pass headers each of the two drivers includes.
    #
    front_end_header_names = read_included_pass_header_names(trees.front_end_driver)
    back_end_header_names = read_included_pass_header_names(trees.back_end_driver)

    # We then add the sites of each pass file to the tally of its category.
    #
    tallies = {category: DiagnosticSiteTally() for category in PassFileCategory}
    neither_driver_autodiff_site_count = 0
    for path in get_pass_files(trees):
        site_count = count_diagnostic_sites(path, site_pattern)
        header_name = path.stem + ".h"
        category = get_pass_file_category(
            front_end_driver_includes_header=header_name in front_end_header_names,
            back_end_driver_includes_header=header_name in back_end_header_names,
        )
        tallies[category].add_file(site_count)

        # Automatic differentiation is a feature that can be removed as a
        # whole. Among the pass files that neither driver includes, we also
        # keep a separate count of the sites in the ones whose names contain
        # `autodiff`, to show how much of the total for that category would
        # go with the feature. The count is for this category alone because
        # the estimates at planning gave the number for it alone. The sites
        # of the other pass files for automatic differentiation count in
        # the categories of those files.
        #
        if category is not PassFileCategory.NEITHER_DRIVER:
            continue
        if "autodiff" in path.name:
            neither_driver_autodiff_site_count += site_count

    # The keys of the two metrics of each category are the ones that
    # `get_metric_groups` lists. We form them from the value of the
    # category, which is the part of a key that names the category.
    #
    values = {"diagnostic_sites_neither_driver_autodiff": neither_driver_autodiff_site_count}
    for category, tally in tallies.items():
        values[f"diagnostic_sites_{category.value}"] = tally.site_count
        values[f"pass_files_with_diagnostic_sites_{category.value}"] = tally.file_with_sites_count
    return values


def measure_emission_diagnostic_sites(trees: SourceTrees) -> dict[str, int]:
    """Measure the number of diagnostic sites in the C++ files under `source/slang/emission`.

    Returns the one value of the group, as `MetricGroup.measure` describes.
    """
    # The emitters run only in the back end, so their files need no
    # classifying.
    #
    site_pattern = read_diagnostic_site_pattern(trees)
    directory = require_directory(trees.emission_directory)
    site_count = sum(
        count_diagnostic_sites(path, site_pattern) for path in get_cpp_files(directory)
    )
    return {"diagnostic_sites_emission": site_count}


def measure_optimize_and_pray_sites(trees: SourceTrees) -> dict[str, int]:
    """Measure the two totals of optimize-and-pray sites.

    One total leaves out the pass files that both drivers include, and the
    other has them.

    Returns the two values of the group, as `MetricGroup.measure` describes.
    """
    # The two totals are sums of metrics that other groups measure, so we
    # measure those groups again. Reading the files a second time costs
    # little, and a total then has a value exactly when all of its parts do.
    #
    pass_file_values = measure_pass_file_diagnostic_sites(trees)
    emission_values = measure_emission_diagnostic_sites(trees)

    # We count the sites of the emitters as optimize-and-pray sites, because
    # only the back end runs the emitters. We count the sites of the pass
    # files that only the back-end driver includes as well, on the proxy
    # that a driver runs the passes whose headers it includes. We also count
    # the sites of the pass files that neither driver includes, on the
    # expectation that code of the back end is the main user of those files,
    # which nobody has checked file by file. A pass in a file that both
    # drivers include runs in the front end and in the back end, and only a
    # reading of each of its sites can tell which diagnostics the back end
    # alone can report, so we give the total without those files and with
    # them.
    #
    site_count_excluding_both_drivers_pass_files = (
        pass_file_values["diagnostic_sites_back_end_driver_only"]
        + pass_file_values["diagnostic_sites_neither_driver"]
        + emission_values["diagnostic_sites_emission"]
    )
    return {
        "optimize_and_pray_sites_excluding_both_drivers_pass_files": (
            site_count_excluding_both_drivers_pass_files
        ),
        "optimize_and_pray_sites_including_both_drivers_pass_files": (
            site_count_excluding_both_drivers_pass_files
            + pass_file_values["diagnostic_sites_both_drivers"]
        ),
    }


def read_diagnostic_site_pattern(trees: SourceTrees) -> re.Pattern[str]:
    """Read the names that mark a diagnostic site, and get a pattern for the start of a site.

    The pattern matches the start of a call to a reporting method, and the
    start of a use of a reporting macro of the Slang checkout.

    Raises `NotMeasuredError` as `require_reporting_methods` and
    `read_reporting_macro_names` do, and when the checkout defines no
    reporting macro.
    """
    # A diagnostic site is recognized by the name of a method or of a macro.
    # If a change renamed a reporting method, or moved the reporting macros
    # to another header, the sites that use them would silently stop
    # counting. So we require the methods to be declared, and at least one
    # reporting macro to be defined where we look.
    #
    # The second check passes while one reporting macro is left, and neither
    # check notices a new reporting method. The document lists the methods
    # and the macros at the latest measurement point, and whoever adds a
    # measurement point checks those lists against the two headers.
    #
    require_reporting_methods(trees)
    macro_names = read_reporting_macro_names(trees)
    if not macro_names:
        raise NotMeasuredError(
            f"{trees.reporting_macro_header} defines no macro that calls a reporting method"
        )

    any_macro_name_pattern = "|".join(sorted(macro_names))
    return re.compile(
        REPORTING_METHOD_CALL_PATTERN.pattern + r"|\b(?:" + any_macro_name_pattern + r")\s*\("
    )


def require_reporting_methods(trees: SourceTrees) -> None:
    """Require `DiagnosticSink` to declare every reporting method.

    Raises `NotMeasuredError` when the header of the class is absent, when
    the header does not define the class, or when the class does not declare
    a method for each name in `REPORTING_METHOD_NAMES`.
    """
    path = trees.diagnostic_sink_header
    code = read_cpp_code(path)
    with naming_file_in_reason(path):
        # We know a class by its name alone. If the header held two
        # definitions with the name, as conditional compilation can give a
        # class, a method that either of them declares would do.
        #
        sink_definitions = [
            definition
            for definition in get_type_definitions(code)
            if definition.name == DIAGNOSTIC_SINK_CLASS_NAME
        ]
        if not sink_definitions:
            raise NotMeasuredError(
                f"the file does not define the class {DIAGNOSTIC_SINK_CLASS_NAME}"
            )

        # The members of the class itself are what is left of the body of a
        # definition once its braces are collapsed.
        #
        declared_method_names: set[str] = set()
        for definition in sink_definitions:
            own_member_text = collapse_braces(definition.body)
            declared_method_names.update(
                get_method_names(definition.name, own_member_text)
            )

        missing_method_names = set(REPORTING_METHOD_NAMES) - declared_method_names
        if missing_method_names:
            raise NotMeasuredError(
                f"{DIAGNOSTIC_SINK_CLASS_NAME} declares no method called "
                + " or ".join(sorted(missing_method_names))
            )


def read_reporting_macro_names(trees: SourceTrees) -> set[str]:
    """Read the header of the reporting macros, and get the names of the macros.

    A reporting macro is a function-like macro whose definition holds a call
    to a reporting method.

    Raises `NotMeasuredError` as `read_text` does.
    """
    # A definition is a preprocessor directive, so we look for the macros in
    # the text of the header with only its comments removed.
    #
    text = remove_comments(read_text(trees.reporting_macro_header))
    return {
        definition_match.group("name")
        for definition_match in FUNCTION_LIKE_MACRO_DEFINITION_PATTERN.finditer(text)
        if REPORTING_METHOD_CALL_PATTERN.search(definition_match.group()) is not None
    }


def count_diagnostic_sites(path: Path, site_pattern: re.Pattern[str]) -> int:
    """Count the diagnostic sites in a C++ file.

    `site_pattern` is the pattern of `read_diagnostic_site_pattern`.

    Raises `NotMeasuredError` as `read_text` does.
    """
    return len(site_pattern.findall(read_cpp_code(path)))


def read_included_pass_header_names(path: Path) -> set[str]:
    """Read a C++ file, and get the file names of the headers of `ir-passes` that it includes.

    A header counts when the file includes it by a quoted path whose last
    directory is `ir-passes`. A directive inside a comment does not count.

    Raises `NotMeasuredError` as `read_text` does.
    """
    # A directive is not code, so we look for the directives in the text of
    # the file with only its comments removed.
    #
    text = remove_comments(read_text(path))
    return {
        include_match.group("header_name")
        for include_match in PASS_HEADER_INCLUDE_PATTERN.finditer(text)
    }


class PassFileCategory(Enum):
    """A category of pass file, by which of the two drivers include the header of the file.

    The comment at the start of this section defines the header of a pass
    file. A pass file can be without one, as an implementation file with no
    header of its name is, and then no driver includes its header. The value
    of each member is the part of the keys of the metrics that names the
    category.
    """

    FRONT_END_DRIVER_ONLY = "front_end_driver_only"
    """Only the front-end driver includes the header."""

    BOTH_DRIVERS = "both_drivers"
    """Both drivers include the header."""

    BACK_END_DRIVER_ONLY = "back_end_driver_only"
    """Only the back-end driver includes the header."""

    NEITHER_DRIVER = "neither_driver"
    """Neither driver includes the header."""


def get_pass_file_category(
    front_end_driver_includes_header: bool,
    back_end_driver_includes_header: bool,
) -> PassFileCategory:
    """Get the category of a pass file from which drivers include its header."""
    # Two facts decide among four categories, so we branch on one fact and
    # then on the other.
    #
    if front_end_driver_includes_header:
        if back_end_driver_includes_header:
            return PassFileCategory.BOTH_DRIVERS
        return PassFileCategory.FRONT_END_DRIVER_ONLY
    if back_end_driver_includes_header:
        return PassFileCategory.BACK_END_DRIVER_ONLY
    return PassFileCategory.NEITHER_DRIVER


@dataclass
class DiagnosticSiteTally:
    """A running count of the diagnostic sites in a set of files."""

    site_count: int = 0
    """The number of diagnostic sites in the files."""

    file_with_sites_count: int = 0
    """The number of the files that hold at least one diagnostic site."""

    def add_file(self, site_count: int) -> None:
        """Add to the set a file that holds `site_count` diagnostic sites."""
        self.site_count += site_count
        if site_count != 0:
            self.file_with_sites_count += 1


# ## IR Opcodes
#
# `slang-ir-insts.lua` defines the IR instructions as a tree, written as one
# Lua table. An entry of the tree that has entries nested in it is a
# category of instructions, and an entry that has none is an instruction
# with an opcode of its own. We count the entries of the second kind.
#


# The text that comes before the opening brace of the table of instructions.
#
INSTRUCTION_TABLE_HEAD_PATTERN = re.compile(r"^local insts = (?=\{)", re.MULTILINE)


def measure_ir_opcodes(trees: SourceTrees) -> dict[str, int]:
    """Measure the number of instructions, as opposed to categories, that the IR defines.

    Returns the one value of the group, as `MetricGroup.measure` describes.
    """
    path = trees.instruction_definition_file
    text = read_text(path)
    with naming_file_in_reason(path):
        table_head_match = INSTRUCTION_TABLE_HEAD_PATTERN.search(text)
        if table_head_match is None:
            raise NotMeasuredError("the file has no table called insts")
        instruction_tree = parse_lua_table(text, table_head_match.end())
        return {"ir_opcodes": count_instructions(instruction_tree)}


def count_instructions(entries: LuaTable) -> int:
    """Count the instructions, as opposed to the categories, in a table of instruction entries.

    Each positional field of `entries` is a table with one named field. The
    name of that field is the name of an instruction or of a category, and
    its value is a table that describes the instruction or the category. The
    positional fields of that description are the entries nested in it, in
    the same form as the positional fields of `entries`.

    Raises `NotMeasuredError` when an entry has another form.
    """
    # An entry whose description holds entries of its own is a category, and
    # its instructions are the ones among those entries. Any other entry is
    # an instruction.
    #
    instruction_count = 0
    for entry in entries.positional_fields:
        description = get_entry_description(entry)
        if description.positional_fields:
            instruction_count += count_instructions(description)
        else:
            instruction_count += 1
    return instruction_count


def get_entry_description(entry: LuaValue) -> LuaTable:
    """Get the table that describes an instruction or a category, from its entry in the tree.

    `entry` is a positional field of a table of instruction entries, as
    `count_instructions` describes them.

    Raises `NotMeasuredError` when `entry` does not have that form.
    """
    # The definitions are data that another program reads, and this script
    # depends on their form. We check the form here, so that after a change
    # to it the script reports the metric as not measured, and not as a
    # wrong number.
    #
    malformed_entry_error = NotMeasuredError(
        "an entry of the insts table is not of the form { name = { ... } }"
    )
    if not isinstance(entry, LuaTable):
        raise malformed_entry_error
    if len(entry.named_fields) != 1:
        raise malformed_entry_error
    (description,) = entry.named_fields.values()
    if not isinstance(description, LuaTable):
        raise malformed_entry_error
    return description


# ## AST Node Classes
#
# The classes of the AST are defined in the headers of `source/slang/ast`.
# Their root is `NodeBase`, and every other one of them derives from it.
# Those headers also define classes that are not AST nodes, so we count
# `NodeBase` and the classes that derive from it, directly or through other
# classes.
#


# The name of the root class of the AST node classes.
#
AST_ROOT_CLASS_NAME = "NodeBase"


def measure_ast_node_classes(trees: SourceTrees) -> dict[str, int]:
    """Measure the number of class names of the AST headers that are `NodeBase` or derive from it.

    Returns the one value of the group, as `MetricGroup.measure` describes.
    """
    directory = require_directory(trees.ast_directory)

    # We collect the first base class that each definition of a class names.
    # We know a class by its name alone, without the scope that it is
    # defined in, so two definitions with one name add to one entry.
    #
    first_base_names_of_class: dict[str, set[str | None]] = {}
    for path in get_cpp_files(directory):
        if path.suffix != ".h":
            continue
        code = read_cpp_code(path)
        with naming_file_in_reason(path):
            for definition in get_type_definitions(code):
                first_base_names = first_base_names_of_class.setdefault(definition.name, set())
                first_base_names.add(definition.first_base_name)

    if AST_ROOT_CLASS_NAME not in first_base_names_of_class:
        raise NotMeasuredError(f"no header in {directory} defines {AST_ROOT_CLASS_NAME}")

    # The AST node classes are the root class, the classes whose first base
    # is the root class, the classes whose first base is one of those, and
    # so on. We add classes to the set until a pass over all the classes
    # finds no more to add.
    #
    node_class_names = {AST_ROOT_CLASS_NAME}
    while True:
        derived_class_names = {
            name
            for name, first_base_names in first_base_names_of_class.items()
            if not node_class_names.isdisjoint(first_base_names)
        }
        if derived_class_names <= node_class_names:
            return {"ast_node_classes": len(node_class_names)}
        node_class_names |= derived_class_names


# ## Command-Line Options
#
# `slang-options.cpp` describes the command-line options in several arrays
# of `Option` records, one array for each category of the help text. An
# option is one record, however many spellings the record gives it.
#


# The start of the definition of an array of `Option` records, up to the
# opening brace of its initializer, as in `const Option generalOpts[] = {`.
# The brackets can hold the size of the array.
#
OPTION_ARRAY_HEAD_PATTERN = re.compile(r"\bconst\s+Option\s+\w+\s*\[[^\]]*\]\s*=\s*(?=\{)")

# The initializer of an array of `Option` records, once `collapse_braces`
# has reduced each record to `{}`: the records with commas between them,
# and optionally a comma after the last record.
#
COLLAPSED_OPTION_RECORDS_PATTERN = re.compile(r"\s*(?:\{\}\s*,\s*)*(?:\{\}\s*)?")


def measure_command_line_options(trees: SourceTrees) -> dict[str, int]:
    """Measure the number of records in the arrays of `Option` records.

    Returns the one value of the group, as `MetricGroup.measure` describes.
    """
    path = trees.option_definition_file
    code = read_cpp_code(path)
    with naming_file_in_reason(path):
        array_head_matches = list(OPTION_ARRAY_HEAD_PATTERN.finditer(code))
        if not array_head_matches:
            raise NotMeasuredError("the file has no array of Option records")

        # Each record of an array is written in braces of its own, directly
        # inside the braces of the array. Once the text of an array has its
        # braces collapsed, each `{}` that is left is one record. We could
        # not count the records of an array that held anything else, such
        # as a record that is given by the name of a constant.
        #
        option_count = 0
        for array_head_match in array_head_matches:
            array_text, _ = get_bracketed_text(code, array_head_match.end())
            collapsed_records = collapse_braces(array_text)
            if COLLAPSED_OPTION_RECORDS_PATTERN.fullmatch(collapsed_records) is None:
                raise NotMeasuredError(
                    "an array of Option records holds something other than records in braces"
                )
            option_count += collapsed_records.count("{}")
        return {"command_line_options": option_count}


# ## Public API
#
# We measure three layers of the public API:
#
# - The COM interfaces of `include/slang.h`: the types that declare a GUID
#   with the `SLANG_COM_INTERFACE` macro.
#
# - The reflection types of `include/slang.h`. They are types without data,
#   whose methods forward to the `spReflection*` functions.
#
# - The flat `sp*` functions: the functions that the headers of `include`
#   export from the library with the `SLANG_API` macro, and whose names
#   begin with `sp` and an upper-case letter. The `spReflection*` functions
#   are the ones among them whose names begin with `spReflection`.
#
# The three layers are not the whole of the API. The exported functions
# whose names begin with `slang_`, for example, are in none of them, and no
# metric counts them.
#
# For the first two layers we count *method names*. A *method* of a type is
# a member function that the type declares, and the method names of a layer
# are the distinct names of the methods of its types. A name that two
# types of a layer declare, or that one type overloads, counts once. The
# name is the unit because the metrics for use of the API can only look for
# calls by name.
#


# The name of the macro that gives a COM interface its GUID.
#
COM_INTERFACE_MACRO_NAME = "SLANG_COM_INTERFACE"

# The start of a use of that macro.
#
COM_INTERFACE_MARKER_PATTERN = re.compile(r"\b" + COM_INTERFACE_MACRO_NAME + r"\s*\(")

# The name of the macro that exports a function from the library.
#
EXPORT_MACRO_NAME = "SLANG_API"

# A declaration of a flat `sp*` function, up to the parenthesis that opens
# its parameter list: the export macro, a result type, and the name of the
# function, as in `SLANG_API const char* spGetBuildTagString(`. The pattern
# does not match a declaration that has a parenthesis between the macro and
# the name.
#
FLAT_SP_FUNCTION_PATTERN = re.compile(
    r"\b" + EXPORT_MACRO_NAME + r"\b[^;{}()]*?\b(?P<name>sp[A-Z]\w*)\s*\("
)

# The start of the name of every `spReflection*` function.
#
SP_REFLECTION_FUNCTION_PREFIX = "spReflection"


def measure_public_api(trees: SourceTrees) -> dict[str, int]:
    """Measure the size of each layer of the public API.

    The sizes are the number of COM interfaces, the numbers of method names
    of the COM interfaces and of the reflection types, and the numbers of
    flat `sp*` functions and of `spReflection*` functions. Returns the five
    values of the group, as `MetricGroup.measure` describes.
    """
    # Four of the five sizes are the sizes of the sets that
    # `read_public_api` returns. The `spReflection*` functions are the flat
    # `sp*` functions with the longer prefix.
    #
    api = read_public_api(trees)
    sp_reflection_function_count = sum(
        1 for name in api.flat_sp_function_names if name.startswith(SP_REFLECTION_FUNCTION_PREFIX)
    )
    return {
        "public_api_com_interfaces": len(api.com_interface_names),
        "public_api_com_interface_method_names": len(api.com_interface_method_names),
        "public_api_reflection_method_names": len(api.reflection_method_names),
        "public_api_flat_sp_functions": len(api.flat_sp_function_names),
        "public_api_flat_sp_reflection_functions": sp_reflection_function_count,
    }


@dataclass(frozen=True)
class PublicAPI:
    """The parts of the public API that the metrics count."""

    com_interface_names: frozenset[str]
    """The names of the COM interfaces."""

    com_interface_method_names: frozenset[str]
    """The method names of the COM interfaces."""

    reflection_method_names: frozenset[str]
    """The method names of the reflection types."""

    flat_sp_function_names: frozenset[str]
    """The names of the flat `sp*` functions."""


def read_public_api(trees: SourceTrees) -> PublicAPI:
    """Read the headers of the public API, and get the parts of the API that they declare.

    Raises `NotMeasuredError` when a header is absent or cannot be read, when
    `slang.h` lacks a definition of either of the two macros that mark the
    API, or when it defines no reflection type.
    """
    include_directory = require_directory(trees.include_directory)
    main_header_path = trees.main_api_header

    # An interface is recognized by one macro and a flat `sp*` function by
    # another. If a change renamed either macro, the declarations that use
    # the new name would silently stop counting.
    #
    require_macro_definition(main_header_path, COM_INTERFACE_MACRO_NAME)
    require_macro_definition(main_header_path, EXPORT_MACRO_NAME)

    # The interfaces and the reflection types are all defined in `slang.h`.
    # We recognize each kind by what the body of a type holds: an interface
    # has the macro that declares its GUID among its own members, and a
    # reflection type calls the `spReflection*` functions in its methods.
    #
    com_interface_names: set[str] = set()
    com_interface_method_names: set[str] = set()
    reflection_type_names: set[str] = set()
    reflection_method_names: set[str] = set()
    main_header_code = read_cpp_code(main_header_path)
    with naming_file_in_reason(main_header_path):
        for definition in get_type_definitions(main_header_code):
            own_member_text = collapse_braces(definition.body)
            if COM_INTERFACE_MARKER_PATTERN.search(own_member_text):
                com_interface_names.add(definition.name)
                com_interface_method_names.update(
                    get_method_names(definition.name, own_member_text)
                )
            elif SP_REFLECTION_FUNCTION_PREFIX in definition.body:
                reflection_type_names.add(definition.name)
                reflection_method_names.update(
                    get_method_names(definition.name, own_member_text)
                )

        # The reflection types are recognized by the prefix of the functions
        # that they call. If they stopped forwarding to functions of that
        # name, we would find none, and their method names would silently
        # stop counting.
        #
        if not reflection_type_names:
            raise NotMeasuredError(
                f"the file defines no type that calls a {SP_REFLECTION_FUNCTION_PREFIX} function"
            )

    # The flat `sp*` functions are spread over the headers. Such a function
    # has no overloads, so the set of the declared names is the set of
    # functions.
    #
    flat_sp_function_names: set[str] = set()
    for path in get_cpp_files(include_directory):
        for declaration_match in FLAT_SP_FUNCTION_PATTERN.finditer(read_cpp_code(path)):
            flat_sp_function_names.add(declaration_match.group("name"))

    return PublicAPI(
        com_interface_names=frozenset(com_interface_names),
        com_interface_method_names=frozenset(com_interface_method_names),
        reflection_method_names=frozenset(reflection_method_names),
        flat_sp_function_names=frozenset(flat_sp_function_names),
    )


# ## Public API in Use
#
# We mean to cut the public API down to what its clients use. The *clients*
# are the three bodies of code whose use of the API the fork has chosen to
# keep working: slang-rhi, the render test tool and the examples. A method
# name of the API is *in use* when some C++ file of a client calls a member
# function of that name.
#
# Matching by name cannot tell a call to `TypeReflection::getName` from a
# call to a `getName` that a client defines for itself, so a count of names
# in use is usually too high. It can also be too low: we recognize a call
# only in the form of `METHOD_CALL_PATTERN`, and a client uses a method
# without calling it when the client implements the method for the compiler
# to call.
#


# A call to a method through `->` or `.`, as in `module->getName(`.
#
METHOD_CALL_PATTERN = re.compile(r"(?:->|\.)\s*(?P<name>[A-Za-z_]\w*)\s*\(")


def measure_public_api_in_use(trees: SourceTrees) -> dict[str, int]:
    """Measure the number of method names of the public API that are in use.

    A method name is in use when a C++ file of a client calls a member
    function of that name. Returns the two values of the group, as
    `MetricGroup.measure` describes.
    """
    api = read_public_api(trees)

    # slang-rhi is a submodule, and a checkout can be without the content of
    # its submodules, so for that directory the reason names the remedy.
    #
    if not trees.slang_rhi_source_directory.is_dir():
        raise NotMeasuredError(
            f"the slang-rhi source tree is absent: {trees.slang_rhi_source_directory} is not a "
            "directory; pass --slang-rhi with the root of a slang-rhi checkout"
        )
    client_directories = [
        trees.slang_rhi_source_directory,
        require_directory(trees.render_test_directory),
        require_directory(trees.example_directory),
    ]

    # A client can make a call in the definition of a macro, so here we keep
    # the preprocessor directives, and remove only the comments and the
    # quoted literals.
    #
    called_names: set[str] = set()
    for directory in client_directories:
        for path in get_cpp_files(directory):
            text = remove_comments_and_quoted_literals(read_text(path))
            for call_match in METHOD_CALL_PATTERN.finditer(text):
                called_names.add(call_match.group("name"))

    return {
        "public_api_com_interface_method_names_in_use": len(
            api.com_interface_method_names & called_names
        ),
        "public_api_reflection_method_names_in_use": len(
            api.reflection_method_names & called_names
        ),
    }


# ## `.slang` Files under `tests`


def measure_slang_files_under_tests(trees: SourceTrees) -> dict[str, int]:
    """Measure the number of `.slang` files under `tests`.

    Returns the one value of the group, as `MetricGroup.measure` describes.
    """
    # The test runner looks for tests in the `.slang` files under `tests`,
    # among other files. The count includes the `.slang` files there that
    # hold no test of their own, such as a module that a test imports.
    #
    directory = require_directory(trees.test_directory)
    file_count = sum(1 for path in get_files(directory) if path.suffix == ".slang")
    return {"slang_files_under_tests": file_count}


# ## Reading Files


def require_directory(path: Path) -> Path:
    """Require `path` to be a directory, and return it.

    Raises `NotMeasuredError` when `path` is not a directory.
    """
    if not path.is_dir():
        raise NotMeasuredError(f"{path} is not a directory")
    return path


def get_files(directory: Path) -> Iterator[Path]:
    """Get every file in `directory` and in the directories nested in it."""
    for path in directory.rglob("*"):
        if path.is_file():
            yield path


# The suffixes of the names of C++ files.
#
CPP_FILE_SUFFIXES = frozenset({".h", ".cpp"})


def get_cpp_files(directory: Path) -> list[Path]:
    """Get every C++ file in `directory` and in the directories nested in it.

    A C++ file is a header or an implementation file: one with the suffix
    `.h` or `.cpp`.
    """
    return [path for path in get_files(directory) if path.suffix in CPP_FILE_SUFFIXES]


def read_text(path: Path) -> str:
    """Read the text of a file.

    Raises `NotMeasuredError` when `path` is not a file, or when the file is
    not text in UTF-8. The reason names the file.
    """
    if not path.is_file():
        raise NotMeasuredError(f"{path} is not a file")

    # We expect every file that we read to be UTF-8, as every one is at the
    # fork point. A file in another encoding, such as UTF-16, would match
    # none of our patterns, and what it holds would silently be missing from
    # the counts.
    #
    try:
        return path.read_text(encoding="utf-8")
    except UnicodeDecodeError:
        raise NotMeasuredError(f"{path} is not text in UTF-8") from None


def read_cpp_code(path: Path) -> str:
    """Read a C++ file, and get its code, as `remove_non_code` defines it.

    Raises `NotMeasuredError` as `read_text` does.
    """
    return remove_non_code(read_text(path))


@contextmanager
def naming_file_in_reason(path: Path) -> Iterator[None]:
    """Name `path` in the reason of a `NotMeasuredError` that a block of code raises.

    The functions that work on text do not know which file the text is
    from, and their reasons do not name a file. A function that knows the
    file runs them in this context, which puts the path in front of the
    reason. The functions that take a path name it in their own reasons, so
    they are called outside the context.
    """
    try:
        yield
    except NotMeasuredError as error:
        raise NotMeasuredError(f"{path}: {error}") from None


# ## Reading C++ Text
#
# Nearly everything that we count in C++ is code, so before matching a
# pattern we remove the parts of a file that are not: comments, preprocessor
# directives, and *quoted literals*, which are the string literals and the
# character literals. A pattern can then match a name or a bracket without
# being misled by one that appears in a comment, in a string, or in the
# definition of a macro.
#
# The removal is textual, and it has two limits:
#
# - We do not expand macros. A use of a macro counts as the text of the
#   use, whatever the macro expands to.
#
# - We do not evaluate conditional compilation. Code between `#if` and
#   `#endif` counts whether or not any configuration compiles it. Where the
#   branches of a conditional each open a bracket that one later bracket
#   closes, the brackets of the text do not pair up, and the functions below
#   either raise `NotMeasuredError` or pair the wrong brackets. We know of
#   no such place in the files that the script reads.
#
# In the functions of this section and of its subsections, a name that ends
# in `_index` is the index of one character, a name that ends in `_start` is
# the index of the first character of a span of text, and a name that ends
# in `_end` is the index after the last character of a span of text.
#


# The number of characters of the text that an error message quotes to show
# where in a file the script stopped.
#
ERROR_EXCERPT_LENGTH = 40

# A comment or a quoted literal. A regular expression tries the alternatives
# at each position in turn and resumes after a match, so a quote inside a
# comment starts no literal, and a comment marker inside a literal starts no
# comment. The group `comment` matches when the text is a comment.
#
# Two of the alternatives need an explanation:
#
# - A raw string literal begins with an optional encoding prefix and `R`.
#   The look-behind keeps an identifier that ends in those letters, as in
#   `PREFIXR"..."`, from starting one.
#
# - A character literal holds either one character or an escape, and an
#   escape can run to several characters, as in `'\x41'`. An apostrophe
#   that separates the digits of a number, as in `1'000'000`, starts no
#   literal, because no second apostrophe follows it one character later.
#   Where one digit stands between two separators, as in `1'0'0`, the
#   pattern does take `'0'` for a literal. That changes no count, because
#   no metric counts anything in a number.
#
COMMENT_OR_QUOTED_LITERAL_PATTERN = re.compile(
    r"""
      (?P<comment>
          //[^\n]*                      # A line comment.
        | /\*.*?\*/                     # A block comment.
      )
    | (?<![A-Za-z0-9_])(?:u8|u|U|L)?R"(?P<delimiter>[^()\\\s]*)\(.*?\)(?P=delimiter)"
                                        # A raw string literal.
    | "(?:\\.|[^"\\\n])*"               # A string literal.
    | '(?:\\.[^'\n]*|[^'\\\n])'         # A character literal.
    """,
    re.DOTALL | re.VERBOSE,
)

# A preprocessor directive: a line that begins with `#`, together with the
# lines that it continues onto with a backslash at the end of a line.
#
PREPROCESSOR_DIRECTIVE_PATTERN = re.compile(r"^[ \t]*#(?:\\.|[^\\\n])*", re.DOTALL | re.MULTILINE)


def remove_comments(text: str) -> str:
    """Remove the comments from C++ `text`, and put a space in the place of each."""
    # A quoted literal has to be matched even though we keep it, because a
    # comment marker inside one starts no comment.
    #
    return COMMENT_OR_QUOTED_LITERAL_PATTERN.sub(
        lambda match: " " if match.group("comment") is not None else match.group(), text
    )


def remove_comments_and_quoted_literals(text: str) -> str:
    """Remove the comments and the quoted literals from C++ `text`, with a space for each."""
    return COMMENT_OR_QUOTED_LITERAL_PATTERN.sub(" ", text)


def remove_non_code(text: str) -> str:
    """Remove from C++ `text` everything that is not code, and get the code.

    The code is the text with each comment, each quoted literal and each
    preprocessor directive replaced by a space.
    """
    # Comments go first, as they do when a C++ compiler reads the text. A
    # block comment that starts in a directive can run on to later lines, as
    # in a `#define` whose line ends with `/* a comment` and whose comment
    # closes two lines below. The comment is then part of the directive, and
    # the directive ends at the end of the line on which the comment closes.
    # In the other order, the pattern for a directive would stop at the end
    # of the first line, and the rest of the comment would be left as code.
    #
    return PREPROCESSOR_DIRECTIVE_PATTERN.sub(" ", remove_comments_and_quoted_literals(text))


def require_macro_definition(path: Path, macro_name: str) -> None:
    """Require a C++ file to define a macro called `macro_name`.

    Raises `NotMeasuredError` when the file has no `#define` directive for
    the macro outside comments, and as `read_text` does.
    """
    definition_pattern = r"^[ \t]*#[ \t]*define[ \t]+" + re.escape(macro_name) + r"\b"
    if re.search(definition_pattern, remove_comments(read_text(path)), re.MULTILINE) is None:
        raise NotMeasuredError(f"{path} does not define the macro {macro_name}")


def skip_whitespace(text: str, index: int) -> int:
    """Skip the whitespace at `text[index]`, and get the index of the first character after it.

    Returns the length of `text` when only whitespace remains.
    """
    while index < len(text) and text[index].isspace():
        index += 1
    return index


# The bracket that closes each kind of opening bracket.
#
CLOSING_BRACKET_OF = {"(": ")", "[": "]", "{": "}"}

# The opening brackets of every kind.
#
OPENING_BRACKETS = frozenset(CLOSING_BRACKET_OF)


def get_closing_bracket_index(code: str, opening_index: int) -> int:
    """Get the index of the bracket that closes the opening bracket at `code[opening_index]`.

    `code` must be without comments and quoted literals, so that every
    bracket in it is a bracket of the code.

    Raises `NotMeasuredError` when no bracket closes that one.
    """
    # Brackets of one kind pair up among themselves in C++ code, whatever
    # brackets of other kinds stand between them, so we only need to count
    # the kind that we were given. The comment at the start of this section
    # says where code that we have not preprocessed can break that rule.
    #
    opening_bracket = code[opening_index]
    closing_bracket = CLOSING_BRACKET_OF[opening_bracket]
    depth = 0
    for index in range(opening_index, len(code)):
        if code[index] == opening_bracket:
            depth += 1
        elif code[index] == closing_bracket:
            depth -= 1
            if depth == 0:
                return index
    following_text = code[opening_index + 1 : opening_index + 1 + ERROR_EXCERPT_LENGTH].strip()
    raise NotMeasuredError(
        f"the '{opening_bracket}' before '{following_text}' has no closing bracket"
    )


def get_bracketed_text(code: str, opening_index: int) -> tuple[str, int]:
    """Get the text between the bracket at `code[opening_index]` and the bracket that closes it.

    Returns the text, and the index after the closing bracket.

    Raises `NotMeasuredError` when no bracket closes the opening bracket.
    """
    closing_index = get_closing_bracket_index(code, opening_index)
    return code[opening_index + 1 : closing_index], closing_index + 1


def collapse_braces(code: str) -> str:
    """Collapse each outermost pair of braces of `code`, and the text in it, to `{}`.

    Raises `NotMeasuredError` when a brace of `code` has no closing brace.
    """
    # We copy the text that is outside every pair of braces, and write `{}`
    # for each outermost pair.
    #
    kept_parts = []
    index = 0
    while True:
        opening_brace_index = code.find("{", index)
        if opening_brace_index == -1:
            kept_parts.append(code[index:])
            return "".join(kept_parts)
        kept_parts.append(code[index:opening_brace_index])
        kept_parts.append("{}")
        index = get_closing_bracket_index(code, opening_brace_index) + 1


def get_indexes_outside_brackets(code: str, start: int) -> Iterator[int]:
    """Get the index of each character from `code[start]` on that is outside every pair of brackets.

    The indexes come in order. A pair of brackets is one whose opening
    bracket is at or after `code[start]`, and neither bracket of a pair is
    outside the pair.

    Raises `NotMeasuredError`, once the caller reaches it, for an opening
    bracket that has no closing bracket.
    """
    # We pass over each outermost pair of brackets, and the text in it, as a
    # unit.
    #
    index = start
    while index < len(code):
        if code[index] in OPENING_BRACKETS:
            index = get_closing_bracket_index(code, index) + 1
            continue
        yield index
        index += 1


def get_function_body(code: str, function_name: str) -> str:
    """Get the text between the braces of the one definition of a function in `code`.

    The function is known by its name alone.

    Raises `NotMeasuredError` when `code` holds no definition of a function
    called `function_name`, or more than one, and when a bracket of `code`
    has no closing bracket.
    """
    # The name of a function is followed by a parameter list in a definition
    # and by an argument list in a call. Only in a definition does an opening
    # brace come next.
    #
    bodies = []
    for name_match in re.finditer(r"\b" + re.escape(function_name) + r"\s*\(", code):
        _, parameters_end = get_bracketed_text(code, name_match.end() - 1)
        opening_brace_index = skip_whitespace(code, parameters_end)
        if code.startswith("{", opening_brace_index):
            body, _ = get_bracketed_text(code, opening_brace_index)
            bodies.append(body)

    # With two definitions, as overloading or conditional compilation can
    # give a function, we could not tell which one a metric is about.
    #
    if not bodies:
        raise NotMeasuredError(f"the file has no definition of {function_name}")
    if len(bodies) > 1:
        raise NotMeasuredError(f"the file has more than one definition of {function_name}")
    return bodies[0]


# ### Types and Their Members
#
# Several metrics count types, or the methods that types declare: the AST
# node classes, and the COM interfaces and the reflection types of the public
# API. The check that `DiagnosticSink` declares its reporting methods finds
# them in the same way. We find types and methods in code in four steps:
#
# - A pattern finds the head of each definition of a `class` or a `struct`,
#   and the braces that follow the head hold the body of the type.
#
# - `collapse_braces` reduces a body to the type's own members, without the
#   members of the types nested in it and without the bodies of its
#   functions.
#
# - `split_member_text` cuts that text after each semicolon and each
#   collapsed pair of braces, which are the places where a declaration can
#   end. We call the text between two cuts a *piece*.
#
# - `get_declared_method_name` takes a piece for the declaration of a method
#   when the piece has the form that the function describes.
#
# These steps recognize a declaration by its form. They pass over a
# declaration that is written in another form, and do not report it:
#
# - A definition of a type that has a macro between the keyword and the name
#
# - A method whose parameter list is followed by something other than the
#   tail that `METHOD_TAIL_PATTERN` describes, such as `override`, `noexcept`
#   or a trailing result type
#
# A constructor, a destructor and an operator are methods without a name of
# their own, and we leave them out on purpose.
#


@dataclass(frozen=True)
class TypeDefinition:
    """A definition of a `class` or a `struct` in C++ code."""

    name: str
    """The name of the type, without any namespace."""

    first_base_name: str | None
    """The name of the first base class, without any namespace, or `None` for no base class."""

    body: str
    """The text between the braces of the definition."""


# The head of a definition of a `class` or a `struct`, up to its opening
# brace, as in `class VarDecl : public VarDeclBase`. The group
# `enum_keyword` matches the `enum` of a scoped enumeration, which is not a
# class. The group `first_base_name` is the name of the first base class,
# after any access specifier and any namespace.
#
TYPE_DEFINITION_HEAD_PATTERN = re.compile(
    r"""
    (?P<enum_keyword>\benum\s+)?                 # The `enum` of a scoped enumeration.
    \b(?:class|struct)\s+                        # The keyword.
    (?P<name>\w+)\s*                             # The name of the type.
    (?:final\s*)?                                # An optional `final`.
    (?:                                          # An optional list of base classes:
        :\s*
        (?:(?:public|protected|private)\s+)?     #   An access specifier.
        (?:\w+\s*::\s*)*                         #   The namespaces of the first base class.
        (?P<first_base_name>\w+)                 #   The name of the first base class.
        [^{;]*                                   #   The rest of the list.
    )?
    (?=\{)                                       # The opening brace of the body.
    """,
    re.VERBOSE,
)


def get_type_definitions(code: str) -> Iterator[TypeDefinition]:
    """Get each definition of a `class` or a `struct` in `code`, nested ones included.

    A definition that has a macro between the keyword and the name of the
    type is not recognized.

    Raises `NotMeasuredError`, once the caller reaches it, for a definition
    whose opening brace has no closing brace.
    """
    # The pattern finds the head of each definition, and the body is the
    # text in the braces that follow the head.
    #
    for head_match in TYPE_DEFINITION_HEAD_PATTERN.finditer(code):
        if head_match.group("enum_keyword") is not None:
            continue
        body, _ = get_bracketed_text(code, head_match.end())
        yield TypeDefinition(
            name=head_match.group("name"),
            first_base_name=head_match.group("first_base_name"),
            body=body,
        )


# The name of a function in a declaration, with the last character of the
# token before it and the parenthesis that opens the parameter list after it.
# In `virtual SLANG_NO_THROW size_t SLANG_MCALL getBufferSize() = 0;` the
# pattern matches `L getBufferSize(`, and the group is `getBufferSize`.
# Requiring a token before the name keeps out a name that begins a piece, as
# the name of the macro does in a use of `SLANG_COM_INTERFACE(...)`.
#
METHOD_NAME_PATTERN = re.compile(r"[\w*&>]\s*\b(?P<name>[A-Za-z_]\w*)\s*\(")

# What follows the parameter list of a method, through the end of its
# declaration: an optional `const`, and then a body, a semicolon, or the
# `= 0` of a pure virtual function. A body appears as `{}`, because the text
# that we search has its braces collapsed.
#
METHOD_TAIL_PATTERN = re.compile(r"\s*(?:const\b\s*)?(?:\{\}|;|=\s*0\s*;)\s*")

# The keyword that declares an operator.
#
OPERATOR_KEYWORD_PATTERN = re.compile(r"\boperator\b")


def get_method_names(type_name: str, own_member_text: str) -> set[str]:
    """Get the names of the methods that the body of a type declares.

    `type_name` is the name of the type. `own_member_text` is the text
    between the braces of the definition of the type, after
    `collapse_braces`. That text holds the type's own members, without the
    members of the types nested in it and without the bodies of its
    functions.

    The constructors, the destructor and the operators of the type have no
    name of their own, and are left out.

    Raises `NotMeasuredError` when a parenthesis of the text has no closing
    parenthesis.
    """
    names = set()
    for piece in split_member_text(own_member_text):
        name = get_declared_method_name(piece)
        if name is None:
            continue

        # A constructor that a specifier precedes, as in `explicit
        # Type(int);`, has the form of a method whose name is the name of the
        # type.
        #
        if name == type_name:
            continue
        names.add(name)
    return names


def split_member_text(own_member_text: str) -> list[str]:
    """Split the text of the members of a type into pieces, at the ends of the declarations.

    `own_member_text` is as `get_method_names` describes. A piece ends with a
    semicolon or with a collapsed pair of braces, and the pieces together are
    the whole text up to the last of those. A piece holds at most one
    declaration of a method. It can hold other text ahead of that
    declaration, such as a use of a macro that has no semicolon, and it can
    hold no declaration at all: a nested type, which has braces and then a
    semicolon, gives a second piece that is the semicolon alone.

    Raises `NotMeasuredError` when a parenthesis of the text has no closing
    parenthesis.
    """
    pieces = []
    piece_start = 0
    index = 0
    while index < len(own_member_text):
        # Neither a semicolon nor a pair of braces ends a declaration when
        # it stands inside parentheses, as the `{}` of a default argument
        # does, so we pass over each parenthesized part as a unit. We pass
        # over no other kind of bracket here: the braces of this text are
        # collapsed pairs, and each of them outside parentheses ends a
        # declaration.
        #
        if own_member_text[index] == "(":
            index = get_closing_bracket_index(own_member_text, index) + 1
            continue

        terminator_length = get_declaration_terminator_length(own_member_text, index)
        if terminator_length == 0:
            index += 1
            continue

        index += terminator_length
        pieces.append(own_member_text[piece_start:index])
        piece_start = index
    return pieces


def get_declaration_terminator_length(own_member_text: str, index: int) -> int:
    """Get the length of the text at `own_member_text[index]` that ends a declaration, or zero.

    A semicolon ends a declaration, and so does a collapsed pair of braces:
    the body of a function, the body of a nested type, or an initializer.
    """
    if own_member_text[index] == ";":
        return 1
    if own_member_text.startswith("{}", index):
        return 2
    return 0


def get_declared_method_name(piece: str) -> str | None:
    """Get the name of the method that a piece of member text declares, or `None`.

    `piece` is one of the pieces of `split_member_text`. The result is `None`
    when the piece does not have the form of a declaration of a method with a
    name of its own: when it declares an operator, a destructor, a
    constructor that no specifier precedes, a data member or a type, when it
    declares a method in a form that we do not recognize, and when it
    declares nothing. For a constructor that a specifier precedes, the result
    is the name of the type.

    Raises `NotMeasuredError` when a parenthesis of the text has no closing
    parenthesis.
    """
    # An operator has no name of its own. In `operator bool() const;`, the
    # word before the parameter list is the name of a type.
    #
    if OPERATOR_KEYWORD_PATTERN.search(piece) is not None:
        return None

    # A declaration of a method is at least one token, then a name, a
    # parameter list in parentheses, and then nothing but the tail that
    # `METHOD_TAIL_PATTERN` describes.
    #
    name_match = METHOD_NAME_PATTERN.search(piece)
    if name_match is None:
        return None

    # A data member can have an initializer that calls a function, as in
    # `int scale = 2 * getDefaultScale();`. The call there has the shape of
    # a declared function, and the `=` before it shows that it is not one.
    #
    if "=" in piece[: name_match.start()]:
        return None

    # A data member whose type is a pointer to a function, as in `static void
    # (*callback)(int);`, has a second pair of parentheses where a method has
    # its tail.
    #
    _, parameters_end = get_bracketed_text(piece, name_match.end() - 1)
    if METHOD_TAIL_PATTERN.fullmatch(piece, parameters_end) is None:
        return None

    return name_match.group("name")


# ### Statements
#
# To tell which conditions a part of a function body is nested in, we read
# the body as a tree of statements. We follow the structure of the
# statements that can gate other statements or hold them, and we treat every
# other statement as a unit.
#
# The *control clause* of an `if`, a `switch`, a `for` or a `while`
# statement is the text in the parentheses after its keyword.
#


@dataclass(frozen=True)
class Statement:
    """One statement of a C++ function body, reduced to what decides the nesting of its parts."""

    own_text: str
    """The code of the statement that is outside the statements nested in it.

    For a statement that we treat as a unit, the own text is the whole
    statement without its semicolon. For an `if`, a `switch`, a `for` or a
    `while` statement, it is the control clause. For a `do` loop, it is the
    text in the parentheses of the `while` clause. A compound statement has
    no own text.
    """

    gating_condition: str | None
    """The text that decides whether the nested statements run, or `None`.

    For an `if`, a `for` or a `while` statement, the gating condition is the
    control clause. For a `switch` statement, it is the control clause
    followed by each `case` or `default` label of the `switch`, because the
    labels say which values of the clause reach which statements. A compound
    statement, a `do` loop, and a statement that we treat as a unit have no
    gating condition: the body of a `do` loop runs at least once whatever
    its condition is.
    """

    nested_statements: tuple[Statement, ...]
    """The statements nested directly in this one.

    They are the statements between the braces of a compound statement, the
    branches of an `if` statement, with the `else` branch last, and the one
    statement that is the body of a `switch` statement or of a loop.
    """


# A keyword that begins a statement whose structure we follow, or that
# begins a `case` or `default` label.
#
STATEMENT_KEYWORD_PATTERN = re.compile(r"(?P<keyword>if|switch|for|while|do|case|default)\b")

# A keyword that cannot stand outside all the brackets of a single statement
# that we treat as a unit. Such a keyword there shows that the text that we
# took for one unit is something else: it holds a statement whose structure
# we follow, a label, or a `try` block, which we do not read.
#
NON_UNIT_KEYWORD_PATTERN = re.compile(
    r"\b(?:if|else|switch|for|while|do|case|default|try|catch)\b"
)

# The `else` that can follow the first branch of an `if` statement.
#
ELSE_PATTERN = re.compile(r"\s*else\b")

# The `while` that follows the body of a `do` loop.
#
DO_LOOP_WHILE_PATTERN = re.compile(r"\s*while\b")


def parse_function_body(code: str) -> tuple[Statement, ...]:
    """Parse the body of a function into its statements.

    `code` is the code between the braces of the function: zero or more
    complete statements.

    Raises `NotMeasuredError` when `code` does not have a form that these
    functions read: for example, when it holds a `try` block, or a `case`
    label with no `switch` statement around it.
    """
    return parse_statement_sequence(code, switch_labels=None)


def parse_statement_sequence(
    code: str,
    switch_labels: list[str] | None,
) -> tuple[Statement, ...]:
    """Parse a sequence of statements: the whole of `code`, which is zero or more statements.

    `code` is the body of a function, or the text between the braces of a
    compound statement. `switch_labels` is as `parse_statement` describes
    it. The error is as `parse_function_body` describes it.
    """
    # Whitespace separates the statements, and each call to
    # `parse_statement` takes one statement.
    #
    statements = []
    index = skip_whitespace(code, 0)
    while index < len(code):
        statement, index = parse_statement(code, index, switch_labels)
        statements.append(statement)
        index = skip_whitespace(code, index)
    return tuple(statements)


def parse_statement(
    code: str,
    start: int,
    switch_labels: list[str] | None,
) -> tuple[Statement, int]:
    """Parse the statement that starts at `code[start]`.

    Returns the statement, and the index after it. `code` is as
    `parse_function_body` describes it, and `start` must be the index
    of a character that is not whitespace.

    `switch_labels` is the list that collects the labels of the innermost
    `switch` statement that encloses `code[start]`, or `None` when no
    `switch` statement encloses it. The function appends to the list the
    text of each `case` or `default` label that belongs to that `switch`.

    Raises `NotMeasuredError` as `parse_function_body` does.
    """
    #
    # We tell the kinds of statement apart by how they begin.
    #

    # A compound statement holds a sequence of statements.
    #
    if code[start] == "{":
        block_text, end = get_bracketed_text(code, start)
        compound_statement = Statement(
            own_text="",
            gating_condition=None,
            nested_statements=parse_statement_sequence(block_text, switch_labels),
        )
        return compound_statement, end

    # A statement with none of the keywords is one that we treat as a unit.
    #
    keyword_match = STATEMENT_KEYWORD_PATTERN.match(code, start)
    if keyword_match is None:
        semicolon_index = get_unit_statement_semicolon_index(code, start)
        unit_statement = Statement(
            own_text=code[start:semicolon_index], gating_condition=None, nested_statements=()
        )
        return unit_statement, semicolon_index + 1
    keyword = keyword_match.group("keyword")

    # A `case` or `default` label marks a place in the body of a `switch`
    # statement and is no statement of its own, so the statement at `start`
    # is the one that the label stands in front of. The text of the label
    # goes to the `switch` that the label belongs to. C++ allows such a
    # label only inside a `switch` statement, so meeting one anywhere else
    # means that we have misread the code.
    #
    if keyword in ("case", "default"):
        colon_index = get_label_colon_index(code, start)
        if switch_labels is None:
            raise NotMeasuredError(f"a '{keyword}' label stands outside every 'switch'")
        switch_labels.append(code[start:colon_index])
        return parse_required_statement(
            code, colon_index + 1, switch_labels, predecessor_description="a label"
        )

    # The body of a `do` loop comes directly after the keyword, and the
    # `while` clause that ends the loop comes after the body.
    #
    if keyword == "do":
        body, body_end = parse_required_statement(
            code, keyword_match.end(), switch_labels, predecessor_description="'do'"
        )
        while_match = DO_LOOP_WHILE_PATTERN.match(code, body_end)
        if while_match is None:
            raise NotMeasuredError("a 'do' loop has no 'while' after its body")
        condition, condition_end = parse_control_clause(code, while_match.end(), keyword="while")
        semicolon_index = skip_whitespace(code, condition_end)
        if not code.startswith(";", semicolon_index):
            raise NotMeasuredError("a 'do' loop has no ';' after its 'while' clause")
        do_loop = Statement(own_text=condition, gating_condition=None, nested_statements=(body,))
        return do_loop, semicolon_index + 1

    # Every other kind of statement has a control clause, and then a body
    # that the clause gates.
    #
    control_clause, control_clause_end = parse_control_clause(code, keyword_match.end(), keyword)
    clause_description = f"the parentheses of '{keyword}'"

    # The labels in the body of a `switch` statement belong to it, so its
    # body gets a new list for them. The gating condition is complete once
    # the whole body has been read.
    #
    if keyword == "switch":
        own_labels: list[str] = []
        body, end = parse_required_statement(
            code, control_clause_end, own_labels, clause_description
        )
        switch_statement = Statement(
            own_text=control_clause,
            gating_condition=" ".join([control_clause] + own_labels),
            nested_statements=(body,),
        )
        return switch_statement, end

    if keyword in ("for", "while"):
        body, end = parse_required_statement(
            code, control_clause_end, switch_labels, clause_description
        )
        loop = Statement(
            own_text=control_clause, gating_condition=control_clause, nested_statements=(body,)
        )
        return loop, end

    # What remains is an `if` statement. Its `else` branch is nested in the
    # same condition as its first branch, because the one condition decides
    # between them. An `else if` needs no case of its own: it is an `else`
    # branch that happens to be another `if` statement.
    #
    assert keyword == "if"
    branches = []
    first_branch, end = parse_required_statement(
        code, control_clause_end, switch_labels, clause_description
    )
    branches.append(first_branch)
    else_match = ELSE_PATTERN.match(code, end)
    if else_match is not None:
        else_branch, end = parse_required_statement(
            code, else_match.end(), switch_labels, predecessor_description="'else'"
        )
        branches.append(else_branch)
    if_statement = Statement(
        own_text=control_clause,
        gating_condition=control_clause,
        nested_statements=tuple(branches),
    )
    return if_statement, end


def parse_required_statement(
    code: str,
    index: int,
    switch_labels: list[str] | None,
    predecessor_description: str,
) -> tuple[Statement, int]:
    """Parse the first statement at or after `code[index]`, and raise an error when there is none.

    Returns the statement, and the index after it. The statement is one
    that the keyword, the control clause or the label before it requires,
    such as the body of a loop. `predecessor_description` says what the
    statement has to follow, in words for the message of the error. The
    other parameters are as `parse_statement` describes them.

    Raises `NotMeasuredError` when `code` ends before the statement, and as
    `parse_statement` does.
    """
    start = skip_whitespace(code, index)
    if start == len(code):
        raise NotMeasuredError(f"no statement follows {predecessor_description}")
    return parse_statement(code, start, switch_labels)


def parse_control_clause(code: str, index: int, keyword: str) -> tuple[str, int]:
    """Parse the parentheses that `keyword` requires at or after `code[index]`.

    Returns the text between the parentheses, and the index after the
    closing one.

    Raises `NotMeasuredError` when something other than an opening
    parenthesis comes first, or when the parenthesis has no closing one.
    """
    opening_parenthesis_index = skip_whitespace(code, index)
    if not code.startswith("(", opening_parenthesis_index):
        raise NotMeasuredError(f"'{keyword}' has no '(' after it")
    return get_bracketed_text(code, opening_parenthesis_index)


def get_label_colon_index(code: str, start: int) -> int:
    """Get the index of the colon that ends the `case` or `default` label at `code[start]`.

    Raises `NotMeasuredError` when no colon ends the label, and when the
    label holds a conditional operator outside every pair of brackets.
    """
    # The label ends at the first colon outside every pair of brackets that
    # is not part of another operator. The expression of a `case` label can
    # name an enumerator with the `::` operator, so we pass over both colons
    # of one. The expression can also hold a conditional operator. Inside
    # brackets the colon of one is out of our way. Outside them we could not
    # tell that colon from the end of the label, so we refuse the label.
    #
    scope_operator_end = start
    for index in get_indexes_outside_brackets(code, start):
        if index < scope_operator_end:
            continue
        if code.startswith("::", index):
            scope_operator_end = index + 2
            continue
        if code[index] == "?":
            raise NotMeasuredError(
                "a label holds a conditional operator outside every pair of brackets"
            )
        if code[index] == ":":
            return index
    raise NotMeasuredError("a label has no colon after it")


def get_unit_statement_semicolon_index(code: str, start: int) -> int:
    """Get the index of the semicolon that ends the statement at `code[start]`.

    The statement is one that we treat as a unit: an expression statement,
    a declaration, or a jump such as `return`.

    Raises `NotMeasuredError` when no semicolon ends the statement, or when
    the text up to the semicolon holds, outside every pair of brackets, a
    keyword that `NON_UNIT_KEYWORD_PATTERN` matches.
    """
    # A statement can hold brackets with semicolons inside them, as a lambda
    # does, so the statement ends at the first semicolon that is outside
    # every pair of brackets. On the way there we keep the characters that
    # are outside the brackets, for the check below. We put a space where
    # the walk passed over a bracketed part, so that the words on the two
    # sides of the part stay apart, as in `SLANG_UNUSED(x)if`.
    #
    semicolon_index = None
    characters_outside_brackets = []
    previous_index = start - 1
    for index in get_indexes_outside_brackets(code, start):
        if code[index] == ";":
            semicolon_index = index
            break
        if index != previous_index + 1:
            characters_outside_brackets.append(" ")
        characters_outside_brackets.append(code[index])
        previous_index = index
    excerpt = code[start : start + ERROR_EXCERPT_LENGTH].strip()
    if semicolon_index is None:
        raise NotMeasuredError(f"the statement that starts with '{excerpt}' has no ';'")

    # Some text that we take for a unit is more than one statement: a `try`
    # block and its handlers have no semicolon, and neither has a use of a
    # macro that supplies its own. The walk above then runs on into the
    # statement that follows. When that statement gates others, we would
    # miss its condition, and its keyword shows us that: it stands outside
    # the brackets of what we took for one statement. When that statement
    # is a unit as well, we do not notice, and nothing is lost, because two
    # units side by side have the same nesting.
    #
    text_outside_brackets = "".join(characters_outside_brackets)
    if NON_UNIT_KEYWORD_PATTERN.search(text_outside_brackets) is not None:
        raise NotMeasuredError(
            f"the statement that starts with '{excerpt}' does not end where this script expects"
        )
    return semicolon_index


# ## Reading a Lua Table
#
# The IR instruction definitions are a Lua table constructor that holds only
# other table constructors, names, strings, numbers and booleans, with
# comments among them. We read that much of Lua with a reader that gives
# out tokens and one recursive function.
#


@dataclass
class LuaTable:
    """The content of a Lua table constructor."""

    named_fields: dict[str, LuaValue]
    """The value of each field that is written with a name, by the name."""

    positional_fields: list[LuaValue]
    """The values of the fields that are written without a name, in order."""


# A value in a Lua table constructor: a table constructor, or the text of
# the single token that makes up any other value.
#
LuaValue = Union[LuaTable, str]


def parse_lua_table(text: str, opening_brace_index: int) -> LuaTable:
    """Parse the Lua table constructor whose opening brace is at `text[opening_brace_index]`.

    Raises `NotMeasuredError` when the table is outside the subset of Lua
    that this script reads, or has no closing brace.
    """
    table = parse_lua_value(LuaTokenReader(text, opening_brace_index))
    assert isinstance(table, LuaTable)
    return table


def parse_lua_value(tokens: LuaTokenReader) -> LuaValue:
    """Parse one Lua value, taking its tokens from `tokens`.

    Raises `NotMeasuredError` as `parse_lua_table` does.
    """
    token = tokens.take()
    if token.text != "{":
        if token.kind == "punctuation":
            raise NotMeasuredError(f"the Lua table has '{token.text}' where a value should be")
        return token.text

    # The value is a table constructor. A field of one is `name = value`,
    # `["name"] = value`, or a value alone. Fields are separated by `,` or
    # `;`, and the last field can have a separator after it.
    #
    table = LuaTable(named_fields={}, positional_fields=[])
    while True:
        token = tokens.peek()
        if token.text == "}":
            tokens.take()
            return table
        if token.text in (",", ";"):
            tokens.take()
            continue

        # The bracketed form of a named field gives the name as a string,
        # which lets the name be a Lua keyword or hold punctuation.
        #
        if token.text == "[":
            tokens.take()
            name = take_lua_string(tokens)
            take_lua_punctuation(tokens, "]")
            take_lua_punctuation(tokens, "=")
            table.named_fields[name] = parse_lua_value(tokens)
            continue

        if does_lua_named_field_follow(tokens):
            name = tokens.take().text
            take_lua_punctuation(tokens, "=")
            table.named_fields[name] = parse_lua_value(tokens)
            continue

        table.positional_fields.append(parse_lua_value(tokens))


def does_lua_named_field_follow(tokens: LuaTokenReader) -> bool:
    """Do the next tokens of `tokens` begin a field of the form `name = value`?"""
    # A name can begin a named field, or be a value on its own, such as
    # `true`. Only the token after the name tells the two apart.
    #
    if tokens.peek().kind != "name":
        return False
    return tokens.peek(1).text == "="


def take_lua_string(tokens: LuaTokenReader) -> str:
    """Take a string literal from `tokens`, and get the characters between its quotes.

    Raises `NotMeasuredError` when the next token is not a string literal.
    """
    token = tokens.take()
    if token.kind != "string":
        raise NotMeasuredError(f"the Lua table has '{token.text}' where a string should be")
    return token.text[1:-1]


def take_lua_punctuation(tokens: LuaTokenReader, expected_text: str) -> None:
    """Take from `tokens` a punctuation token that must be `expected_text`.

    Raises `NotMeasuredError` when the next token is anything else.
    """
    token = tokens.take()
    if token.text != expected_text:
        raise NotMeasuredError(
            f"the Lua table has '{token.text}' where '{expected_text}' should be"
        )


@dataclass(frozen=True)
class LuaToken:
    """One token of Lua text."""

    kind: str
    """The kind of the token: `"string"`, `"number"`, `"name"` or `"punctuation"`."""

    text: str
    """The characters of the token. For a string, they include the quotes."""


# One token of the subset of Lua that the instruction definitions use, or a
# comment. Each of the five outer groups matches one kind of text: the four
# kinds of token, and a comment. A comment has a group so that the reader
# can recognize a comment and skip it: either a block comment, which runs
# from `--[[` to `]]` with any number of `=` between the brackets of each
# end, or a line comment. The group `level`, inside `comment`, only makes
# the two ends of a block comment hold the same number of `=`.
#
LUA_TOKEN_PATTERN = re.compile(
    r"""
      (?P<comment>--\[(?P<level>=*)\[(?s:.*?)\](?P=level)\]|--[^\n]*)
    | (?P<string>"(?:\\.|[^"\\\n])*"|'(?:\\.|[^'\\\n])*')
    | (?P<number>0[xX][0-9a-fA-F]+|\d+(?:\.\d+)?)
    | (?P<name>[A-Za-z_]\w*)
    | (?P<punctuation>[{}\[\]=,;])
    """,
    re.VERBOSE,
)


class LuaTokenReader:
    """A reader that gives out the tokens of a piece of Lua text in order.

    The reader can show a token before it gives the token out.

    The methods that read a token raise `NotMeasuredError` when the text
    ends, or when it holds something that is not a token of the subset of
    Lua that this script reads.
    """

    def __init__(self, text: str, start: int) -> None:
        """Make a reader whose first token is the first one at or after `text[start]`."""
        self._text = text
        self._index = start

        # The tokens that `peek` has read from the text and `take` has not
        # yet given out, in order.
        #
        self._peeked_tokens: list[LuaToken] = []

    def peek(self, distance: int = 0) -> LuaToken:
        """Get the token that is `distance` tokens after the next one, without taking any."""
        while len(self._peeked_tokens) <= distance:
            self._peeked_tokens.append(self._read_token())
        return self._peeked_tokens[distance]

    def take(self) -> LuaToken:
        """Take the next token: get it, and move past it."""
        token = self.peek()
        del self._peeked_tokens[0]
        return token

    def _read_token(self) -> LuaToken:
        """Read the first token at or after the reader's index in the text, and move past it."""
        # Whitespace and comments separate tokens and mean nothing more, so
        # we pass over them until we reach a token.
        #
        while True:
            self._index = skip_whitespace(self._text, self._index)
            if self._index == len(self._text):
                raise NotMeasuredError("the Lua text ends where a token should be")
            token_match = LUA_TOKEN_PATTERN.match(self._text, self._index)
            if token_match is None:
                unread_text = self._text[self._index : self._index + ERROR_EXCERPT_LENGTH]
                raise NotMeasuredError(
                    f"the Lua text holds something that this script cannot read: '{unread_text}'"
                )
            self._index = token_match.end()

            # `lastgroup` is the name of the group that closed last, so it
            # is the outer group that matched the text, and never the group
            # `level` inside a comment.
            #
            kind = token_match.lastgroup
            assert kind is not None
            if kind != "comment":
                return LuaToken(kind=kind, text=token_match.group())


if __name__ == "__main__":
    sys.exit(main())
