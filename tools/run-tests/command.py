"""The interface of a test command: the type of the function that implements a
command, and the types of what that function takes and returns.

A *test command* is a way of running one test and judging it: which tool to run
on the test file, with which arguments, and what the tool must do for the test
to pass. The command of a test is the word that follows `TEST:` in its
directive, such as `SIMPLE`. The documentation of `slang-test` also calls it the
type of the test.

`run-tests` implements a test command as a function of the type
`TestCommandFunction`. Commands that work alike are in one module, which lists
them in a dictionary named `COMMAND_FUNCTIONS`, from the name of each command to
its function.
"""

import enum
from collections.abc import Callable
from dataclasses import dataclass
from pathlib import Path

from directives import Directive

#
# A test command is a plain function, and the commands are found through
# dictionaries, because the commands have nothing in common but their signature:
# each one runs its own tool and applies its own rules. What several commands do
# share, such as a way of checking the output of a tool, is a function that each
# of them calls.
#


class Outcome(enum.Enum):
    """What became of one test in a run."""

    PASSED = "passed"
    """The test ran, and the tool did what the test expects."""

    FAILED = "failed"
    """The test ran, and the tool did not do what the test expects. A test whose
    directive has a problem also fails."""

    NOT_RUN = "not run"
    """`run-tests` did not run the test, because it does not implement the
    command of the test. Such a test says nothing about the compiler, so it is
    counted apart from the tests that pass and the tests that fail."""

    NOT_CHECKED = "not checked"
    """The tool of the test ran, and `run-tests` could not check what it did,
    because the run lacks `FileCheck`, which the test needs. Such a test says
    nothing about the compiler either, and it is counted on its own."""

    DISABLED = "disabled"
    """The directive of the test is disabled, so the test did not run."""


@dataclass(frozen=True)
class TestResult:
    """The outcome of one test, with the explanation that a person needs."""

    outcome: Outcome

    failure_details: str = ""
    """Why the test failed, as text of one or more lines. It is empty for a test
    with any other outcome.

    The functions that judge a test return its *problems*: each problem is one
    reason why the test fails, as a message. The details of a failed test are
    its problems, usually after the command line of the test."""

    not_run_reason: str = ""
    """Why the test was not run, as one line of text. It is empty for a test
    with any other outcome.

    The reason does not name the test, so that two tests that were not run for
    the same reason have equal reasons."""

    def __post_init__(self):
        # A result has the explanation of its own outcome, and no other.
        #
        assert (self.failure_details != "") == (self.outcome is Outcome.FAILED)
        assert (self.not_run_reason != "") == (self.outcome is Outcome.NOT_RUN)
        assert "\n" not in self.not_run_reason


@dataclass(frozen=True)
class RunSettings:
    """What a test command needs to know about the run that its test is part
    of."""

    slangc_path: Path
    """The absolute path of the `slangc` executable to test."""

    filecheck_path: Path | None
    """The absolute path of the `FileCheck` executable of LLVM, or `None` when
    the person who started the run did not say where it is."""

    timeout_in_seconds: float
    """How long one run of a tool may take. A test whose tool takes longer
    fails."""

    def __post_init__(self):
        # A test command starts the `slangc` and `FileCheck` by these paths. The
        # platform searches for a program whose path is a file name alone, in
        # directories of its own choice, such as those of `PATH`, so the command
        # could start another program than the file that the path names, or
        # none. Any path with a directory part rules that out. We require an
        # absolute path, because `pathlib` drops the directory part of a
        # relative path to a file of the working directory: it reads `./slangc`
        # as `slangc`.
        #
        assert self.slangc_path.is_absolute()
        assert self.filecheck_path is None or self.filecheck_path.is_absolute()


TestCommandFunction = Callable[[Directive, RunSettings], TestResult]
"""The type of the function that implements a test command.

The function runs the test of the directive and returns its result, with the
outcome `PASSED`, `FAILED`, `NOT_RUN` or `NOT_CHECKED`.

The function is only called for a directive that is enabled and that has none
of the problems that `run-tests` looks for before it runs a test, such as two
options that exclude each other.

The functions of the commands are called from several threads at the same
time, for tests of different test files. The tests of one test file run one
after another. The working directory is the root of the repository.

The function may raise `subprocess.TimeoutExpired` for a tool that takes longer
than the settings allow, and the test then fails. Any other exception ends the
run.
"""
