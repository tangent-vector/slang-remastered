# `run-tests`

`run-tests` is a Python program that runs the tests of the test suite under `tests/`, or the tests under another directory, and reports which of them pass.
It starts the compiler, `slangc`, as a separate process for each test.

## The Two Test Runners

The repository has two programs that run the test suite: `slang-test`, whose code is in `tools/slang-test`, and `run-tests`.

`slang-test` is built on the compile-request interface of the Slang library, which `include/slang-deprecated.h` declares and, as the name of that file says, deprecates.
For most tests it does not start `slangc`: it compiles a test inside its own process, or inside a test server that it starts, with its own copy of the entry point of `slangc` (`tools/slang-test/slangc-tool.cpp`).
`slang-test` therefore cannot be built without that interface, whichever way it runs a test.
`run-tests` uses no interface of the Slang library: it starts the `slangc` executable, and judges a test by what that program does.
When the programming interface of the library changes, `slangc` has to follow, and `run-tests` and the test files do not.
That independence is the reason for a second program, and with it for a second copy of the rules that say what a test file means: `run-tests` is the test runner that still works when the deprecated interface changes or goes away.
A person runs it by hand, to test `slangc` in that way. `slang-test` remains the reference, and it is the test runner that the guidance for contributors in `CLAUDE.md` and `AGENTS.md` names.

A test file says how it is tested with a _test command_, such as `SIMPLE`, which the documentation of `slang-test` also calls a test type.
`run-tests` does not implement every test command of `slang-test`.
[Commands](#commands) lists the ones that it implements.
A test of any other command can only be run with `slang-test`.

Both programs read the same test files.
For the commands that it implements, `run-tests` follows the rules of `slang-test`, so that a test file means the same to both programs: a test that both programs run passes with both or fails with both.
[Differences from `slang-test`](#differences-from-slang-test) lists the known exceptions.
`slang-test` is the reference: when a test passes with one program and fails with the other, and the list does not account for the difference, `run-tests` has a defect.

No test compares the two programs, so the agreement holds only as far as somebody has checked it.
To check it, run both programs over the same test files and compare what they report for each test by the names of the tests: `slang-test` prints a line for every test, and `run-tests` does so with `-v`.
A change to one of the shared rules in either program needs the same change in the other.
The code of `run-tests` names the functions of `slang-test` that its rules come from.

## Running the Tests

Build the compiler first, and then start `run-tests` with Python 3.10 or later:

```bash
python tools/run-tests/run-tests.py [options] [prefix ...]
```

Without a prefix, a run considers every test file.
With prefixes, it considers the test files whose paths start with one of them:

```bash
# Every test file under tests/diagnostics/
python tools/run-tests/run-tests.py tests/diagnostics/

# Every test file whose path starts with tests/diagnostics/break
python tools/run-tests/run-tests.py tests/diagnostics/break
```

The _test directory_ of a run is the directory that the run takes its test files from.
It is `tests`, which holds the test suite, unless the option `--test-dir` names another directory.
The option is the counterpart of the option `-test-dir` of `slang-test`, which also takes paths that `--test-dir` refuses, such as an absolute path.
It is for test files with tests of a command that `slang-test` does not know: `slang-test` fails such a test, so the files are kept outside `tests/`, where a run of `slang-test` over the test suite does not take them.

The path of a test file is relative to the root of the repository, whichever test directory the file is under, and has each name as the file system lists it.
A row of a test manifest, which [Which Test Files Run](#which-test-files-run) describes, names a test file by that path, and an expected file, which [Checks](#checks) describes, can contain it.
A prefix is compared with that path as well, so a prefix is written from the root of the repository and not from the test directory: in a run with `--test-dir tests/diagnostics`, the prefix `tests/diagnostics/break` selects test files, and the prefix `break` selects none.

The option therefore takes a directory under the root of the repository, by its path relative to that root, with each name as the file system lists it.
A `.` component and an extra slash in the path make no difference.
A slash at the end of the path, as in `tests/diagnostics/`, counts as an extra slash.
A run does not start with any other path:

- A path that names no directory, or that names the root of the repository
- An absolute path
- A path with a `..` component
- A path with a letter in another case than the file system lists, such as `Tests` for `tests`, even where the file system ignores case

`run-tests` can be started from any directory.
It works from the root of the repository, so a relative path on its command line is relative to that root.

| Option                    | Meaning                                                                                                                                                                                                       |
| ------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `--bin-dir DIR`           | The directory of the executables to test. The default is `build/Release/bin`.                                                                                                                                 |
| `--expect-front-end NAME` | The name of the front end that the `slangc` to test must report. Without this option, a run tests whichever front end that `slangc` reports. See [Which Front End a Run Tests](#which-front-end-a-run-tests). |
| `--filecheck PATH`        | The `FileCheck` executable of LLVM. Without this option, the tests that need `FileCheck` are not checked.                                                                                                     |
| `--test-dir DIR`          | The test directory of the run, by its path relative to the root of the repository. The default is `tests`.                                                                                                    |
| `--manifest PATH`         | The test manifest to use. The default is `tests/manifest.tsv`, if that file exists.                                                                                                                           |
| `--jobs N`                | The number of test files to work on at the same time, at least 1. The default is the number of processors.                                                                                                    |
| `--timeout SECONDS`       | How long one run of a tool may take. A test whose tool takes longer fails, and a run whose `slangc` takes longer when asked for the name of its front end does not start. The default is 300.                 |
| `-v`, `--verbose`         | Report every test, and not only the tests that fail.                                                                                                                                                          |

`FileCheck` is a tool of the LLVM project, and it is not part of this repository.
A build of LLVM that includes its utilities installs `FileCheck` in the `bin` directory of LLVM.
The option `--filecheck` must name that program: a reimplementation of `FileCheck` in another language is not guaranteed to accept the same check lines.

## Which Front End a Run Tests

The compiler has two front ends, which [`source/slang-remastered/slang-remastered.md`](../../source/slang-remastered/slang-remastered.md) describes, and the build makes a `slangc` for each of them, in a directory of its own.
A run tests the front end of its `slangc`, which is the `slangc` in the directory that `--bin-dir` names.

Before the first test, a run asks its `slangc` for the name of that front end: a `slangc` whose command line has the argument `-print-front-end` prints the name, `legacy` or `remastered`, and compiles nothing.
The report of the run begins with a line that gives the name.

To make sure that a run tests one front end and not the other, name that front end with the option `--expect-front-end`.
The run then does not start when its `slangc` reports another name:

```bash
python tools/run-tests/run-tests.py --bin-dir build/remastered/Release/bin --expect-front-end remastered
```

With or without the option, a run does not start when it gets no name of a front end from its `slangc`, because the report of the run could not say which front end its results are for.
A run gets no name from a `slangc` that does not know the argument, for example, or from a `slangc` that runs for longer than `--timeout` allows.

## Test Files and Directives

A _test file_ of a run is a file under the test directory of the run whose name ends with one of the suffixes of `TEST_FILE_SUFFIXES` in `runner.py`, such as `.slang` or `.hlsl`.
A _test directive_ is a line comment of a test file whose first word is `TEST` or `DISABLE_TEST`.
Each directive is one _test_, so a test file can hold several tests, or none.

```slang
//TEST:SIMPLE(filecheck=CHECK): -target spirv -entry main -stage compute
```

A directive has three parts after its first word:

- The _command_, `SIMPLE` in the example, names the way of testing: which tool is run for the test, and how the test is judged by what the tool does. The documentation of `slang-test` also calls the command the type of the test.
- The _options_, `filecheck=CHECK` in the example, adjust how the test is run and judged.
- The _arguments_, which are the rest of the line, are for the tool that the command runs.

A directive whose first word is `DISABLE_TEST` is _disabled_, and its test does not run.
A line comment whose first word is `TEST_IGNORE_FILE` says that its file has no tests.

The _name_ of a test is the path of its test file for the first directive of the file.
For any other directive, the name is that path, a dot, and the position of the directive among the directives of the file, counted from zero: `tests/a.slang`, `tests/a.slang.1`, `tests/a.slang.2`.
A disabled directive has a position too.

## Which Test Files Run

A _test manifest_ is a table of test files that the people who maintain the test suite keep.
Each row of the manifest names a test file and gives it one word, the _disposition_ of the file.
Two dispositions, `deferred` and `drop`, mark a file whose tests the compiler is not meant to pass.
A run _leaves out_ such a file: it does not run the tests of the file, and the totals of the report say how many files it left out.
The tests of every other file run, including the tests of a file without a row.

A run reads the manifest `tests/manifest.tsv`, or the file that the option `--manifest` names.
A checkout without `tests/manifest.tsv` is valid, and a run then leaves out no file.
The option `--test-dir` does not change which manifest a run reads, because a row names a test file by its path relative to the root of the repository, whichever test directory the file is under.
`tests/manifest.tsv` has rows only for files under `tests/`, so with that manifest a run leaves out no file of a test directory outside `tests/`.
`manifest.py` describes the format of the file.

## What a Test Does

### Commands

`run-tests` implements four commands, and each of them runs `slangc`.
The _output_ of `slangc` is its exit code, its standard error and its standard output together.

| Command               | What the test does                                                                                                                                         |
| --------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `SIMPLE`              | Compiles the test file with the arguments of the directive, and checks the output of `slangc`.                                                             |
| `SIMPLE_EX`           | The same as `SIMPLE`, without the test file on the command line. The arguments of the directive name every input.                                          |
| `COMMAND_LINE_SIMPLE` | The same as `SIMPLE`, with the two differences that [The Command `COMMAND_LINE_SIMPLE`](#the-command-command_line_simple) describes.                       |
| `COMPILE`             | Runs `slangc` with the arguments of the directive alone, and passes when `slangc` succeeds. A test file uses it to build a file that its other tests read. |

The first three are the _simple commands_.
A test of a command that is not in the table is reported as not run.

### The Command Line of `slangc`

The command line of a failed test in the report shows every argument that `slangc` got.
For a test of a simple command, the arguments are these, in this order:

1. `-treat-stdout-as-console`, for `SIMPLE` and `SIMPLE_EX`. It makes `slangc` write binary code to its standard output in a readable form, as it does on a console: for example the disassembly of SPIR-V for `-target spirv`. Only `run-tests` passes this argument. A directive must not have it among its arguments, where `slangc` does not recognize it.
2. `-O0`, when the directive does not choose an optimization level.
3. The path of the test file, for `SIMPLE` and `COMMAND_LINE_SIMPLE`.
4. `-enable-machine-readable-diagnostics`, for a directive with `diag=`.
5. The arguments of the directive, with the changes that the list below describes.
6. `-validate-with-downstream-compiler`, when the first `-target` of the directive is SPIR-V, GLSL or LLVM IR, so that `slangc` validates the code that it emits. A directive with the option `no-downstream-validation` does not get this argument, and for SPIR-V it gets `-skip-spirv-validation` in its place.

For a test of `COMPILE`, the arguments are the second, the fifth and the sixth of that list.

The arguments of a directive are changed in these ways before `slangc` gets them:

- `$dirname` in an argument is replaced by the directory of the test file.
- A file name alone after `-o` or `-separate-debug-info-output` gets the directory of the test file in front, so that the file is written beside the test file. An absolute path in that place is an error of the directive.
- An argument in double quotes keeps its quotes for a simple command, and loses them for `COMPILE`.
- The argument `-preserve-embedded-source` of a simple command is taken out. [Checks](#checks) says what it is for.

### Checks

A directive of a simple command chooses, with its options, one of three ways to check the output of `slangc`:

- With `filecheck=PREFIX`, `FileCheck` checks the output against the check lines of the test file that have the prefix, such as `// PREFIX: OpEntryPoint`.
- With `diag=PREFIX`, the diagnostics that `slangc` reports must be the ones that the test file announces in comments with the prefix. [`docs/diagnostics.md`](../../docs/diagnostics.md) describes these annotations.
- With neither option, the output must be equal to the text of an _expected file_.

A directive cannot have both `filecheck=` and `diag=`.
Two more options adjust the first two checks:

| Option           | Meaning                                                                                                                                                                                                                                                                                                                                                                                                                                |
| ---------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `exit-code=N`    | With `filecheck=` or `diag=`, the exit code that `slangc` must have: 0, 1 or 2. The default is 0 with `filecheck=`, and 2 with `diag=`, because 2 is the exit code of a compilation with errors.                                                                                                                                                                                                                                       |
| `non-exhaustive` | With `diag=`, allows `slangc` to report more than the test file announces. Without the option, everything that `slangc` reports needs an annotation: every diagnostic, every note, and every span with a label, unless the span is one of a diagnostic and repeats the location and the message of an earlier diagnostic or note. With the option, the test fails if `slangc` reports something and the test file announces all of it. |

The expected file of a test has the name of the test and the suffix `.expected`, for example `tests/a.slang.1.expected`.
For a test without such a file, the expected file is the one that is named after the test file, `tests/a.slang.expected`, and a test that has neither file expects `slangc` to succeed and to write nothing.

The expected file is compared with the _output text_, which is also what `FileCheck` reads.
The output text holds the three parts of the output in this form:

```text
result code = 0
standard error = {
<what slangc wrote to its standard error>
}
standard output = {
<what slangc wrote to its standard output>
}
```

With debug information, the SPIR-V for a program holds the text of the files of the program, which is its _embedded source_.
The embedded source of a test includes the check lines of the test file, and a check line would then match itself.
For a directive of a simple command whose first `-target` is SPIR-V, the embedded source in the standard output is therefore replaced by a notice before the output is checked.
A directive that has the argument `-preserve-embedded-source` keeps the embedded source, and that argument is not passed on to `slangc`.

### The Command `COMMAND_LINE_SIMPLE`

The command differs from `SIMPLE` in two ways.
It differs in the same two ways in `slang-test`, and `run-tests` keeps both differences, because the test files of the command and their expected files depend on them:

- A test does not get `-treat-stdout-as-console`, so `slangc` writes binary code, such as SPIR-V, to its standard output as bytes, which the checks cannot read as text. `slang-test` starts the `slangc` executable for a test of this command, and for no other simple command, and reads its output through a pipe. The tests of the command in the test suite that emit binary code send it to a file with `-o`.
- Every directive of the test file has the same expected file, the one that is named after the test file.

### Other Options

| Option                     | Applies to                              | Meaning                                                                                                                                            |
| -------------------------- | --------------------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------- |
| `no-downstream-validation` | A directive of one of the four commands | `slangc` is not asked to validate the code that it emits. See [The Command Line of `slangc`](#the-command-line-of-slangc).                         |
| `id=NAME`                  | A directive of any command              | Names the test, so that other tests of the file can wait for it.                                                                                   |
| `wait=NAME`                | A directive of any command              | Says that the test needs what the test with the id `NAME` makes. Several ids are separated by `+`. A directive cannot have both `id=` and `wait=`. |

`run-tests` does not know which options exist.
An option that this page does not describe, such as a misspelled one, has no effect.

### Problems of a Directive

`run-tests` fails a test, without running it, when its directive has one of these problems:

- The directive has both `filecheck=` and `diag=`.
- The directive has both `id=` and `wait=`.
- The option `wait=` names an id that no directive of the test file has.
- The directive has `filecheck=` or `diag=`, and the expected file that is named after its test exists, so that its test does not read the file. For the first directive of a test file, the file is no problem when another enabled directive of the test file has neither option and no expected file of its own, because the test of that directive reads it.

These rules hold for a directive of any command, including a command that `run-tests` does not implement.

One more problem is found only after `slangc` has run: a value of `exit-code=` other than 0, 1 or 2 fails a test of a simple command that has `filecheck=` or `diag=`.

### The Order of the Tests

The tests of a test file run one after another: first the tests with an id, and then the others, each group in the order of the file.
A test that waits runs whatever became of the test that it waits for, including a test that failed, that was not run, or that is disabled.

A run works on several test files at the same time.
A test therefore must not read or write a file that a test of another test file writes.
Nothing checks this rule.

## The Report

The report of a run begins with a line that names the `slangc` of the run and the front end that the `slangc` reports.
After that line, a run prints the name of each test that fails, with the command line of the test and the reason for the failure, and then the totals.
The report gives the absolute path of the `slangc`, so the report of a run in a checkout at `/work/slang` looks like this:

```text
/work/slang/build/Release/bin/slangc reports the front end 'legacy'.
FAILED tests/diagnostics/break-outside-loop.slang
    Command line: /work/slang/build/Release/bin/slangc -treat-stdout-as-console -O0 tests/diagnostics/break-outside-loop.slang -enable-machine-readable-diagnostics
    The exit code is 0, and the test expects 2.

7012 passed, 1 failed, 3635 not run, 0 not checked, 622 disabled
  3009 not run: run-tests does not implement the command COMPARE_COMPUTE
  ...
```

A test has one of five outcomes:

- **passed**: The test ran, and the compiler did what the test expects.
- **failed**: The test ran, and the compiler did not do what the test expects. A test whose directive has a problem also fails, as [Problems of a Directive](#problems-of-a-directive) describes, and a test file with a directive that cannot be parsed counts as one failed test.
- **not run**: `run-tests` did not run the test, because it does not implement the command of the test. The totals give the number of such tests for each command.
- **not checked**: `slangc` ran for the test, and its output was not checked, because the test needs `FileCheck` and the command line has no `--filecheck`. `slangc` runs so that it writes the files that other tests of the test file wait for.
- **disabled**: The directive of the test is disabled.

The exit code of `run-tests` says how the run ended:

| Exit code | Meaning                                                                                                                                                                             |
| --------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| 0         | No test failed. Tests that are not run, not checked or disabled do not change the exit code.                                                                                        |
| 1         | At least one test failed.                                                                                                                                                           |
| 2         | The run could not start, for example because the command line is not valid or `--bin-dir` has no `slangc`, or it could not finish, for example because a tool could not be started. |

A run that cannot finish prints the Python traceback of the error in the place of the totals.
The lines for failed tests above the traceback are valid, and the run says nothing about the other tests.

When the output of `slangc` fails the check of a test, the output text is written to a file with the name of the test and the suffix `.actual`, for example `tests/a.slang.1.actual`.
Every test of the command `COMMAND_LINE_SIMPLE` writes the file that is named after its test file, `tests/a.slang.actual`.
The file is not deleted when the test passes in a later run.
Git ignores these files.

## Differences from `slang-test`

For a test of a command that `run-tests` implements, `run-tests` follows the rules of `slang-test`, with the exceptions below.
The list is not known to be complete: it holds the differences that comparing the two programs and reading `slang-test` have shown.

- **The manifest.** `slang-test` does not read a test manifest, so it runs the tests of the files that `run-tests` leaves out.
- **Missing tools.** `slang-test` finds out which downstream tools the machine has. It ignores a test that needs a compiler that is missing, and it takes `-validate-with-downstream-compiler` off the command line of a `SIMPLE` test whose validator is missing. `run-tests` does not find out, so a test that needs a missing tool fails.
- **Validation.** `slang-test` asks for validation of the code of more targets, which `tools/slang-test/README.md` lists, and for each of them only when the machine has its validator. `run-tests` asks for validation of SPIR-V, GLSL and LLVM IR only, whose validators are libraries of the Slang build (`slang-glslang` and `slang-llvm`), and it asks on every machine. A test of one of those targets fails with a build that lacks the library.
- **Internal compiler errors.** When `slang-test` compiles a test without starting `slangc`, a compilation that ends with an internal compiler error has the result code 2, like any failed compilation. `slangc` exits with 3 in that case, so a test that expects 2 fails in `run-tests`.
- **Executables.** `slang-test` runs the program that a `SIMPLE` test with `-target exe` builds, and checks the output of that program. `run-tests` checks the output of `slangc`.
- **NVAPI.** `slang-test` sets up the NVAPI header for a test that defines `NV_SHADER_EXTN_SLOT`. `run-tests` does not.
- **Retries and lists.** `run-tests` runs every test once. It has no list of expected failures, and it cannot select a single test of a file.
- **Keywords.** The deprecated keyword `DIAGNOSTIC_TEST` is an error in `run-tests`. `slang-test` still accepts it with a warning.
- **Directives that cannot be parsed.** `run-tests` rejects two directives that `slang-test` accepts as directives: one with an option that is given twice, and one without a command, as in `//TEST::`. The test file of such a directive counts as one failed test, as it does for any directive that `run-tests` cannot parse. `slang-test` reports the directive without a command as one failed test, and it trips an assertion on the option that is given twice.
- **Options of other commands.** `slang-test` rejects a directive of a simple command or of `COMPILE` that has the option `targets=`, or the option `cache-device=` with a value other than `false`. Those options belong to commands that `run-tests` does not implement, and `run-tests` does not read them.
- **Unknown commands.** `slang-test` fails a test of a command that it does not know. `run-tests` reports the test as not run, like a test of any command that it does not implement.
- **Rows of diagnostics.** For a test with `diag=`, `slang-test` reads the standard error of `slangc` only up to its first line that starts with `}`, and it takes a line or a column that is not a number to be zero. `run-tests` reads the whole standard error, and does not take a line with such a field to be a row of diagnostics.
- **Disabled tests.** `slang-test` counts a disabled test as ignored. `run-tests` counts it as disabled.
- **Encodings.** `run-tests` recognizes a UTF-16 test file by its byte-order mark only. `slang-test` also guesses the encoding of a file without one.

## Unit Tests

`run-tests` has unit tests of its own, in the files whose names start with `test`:

```bash
python -m unittest discover -s tools/run-tests
```

The unit tests need no GPU.
A few of them run `slangc`, to establish that it honors `-treat-stdout-as-console`, and they are skipped when `build/Release/bin` has no `slangc`.
They are the only tests of that argument: `slang-test` cannot pass it as the first argument of `slangc`, because it either compiles without `slangc` or puts arguments of its own in front of the arguments of a directive.
No unit test runs `FileCheck`.
No unit test runs `slangc` with the argument `-print-front-end` either: the tests that [`source/slang-remastered/slang-remastered.md`](../../source/slang-remastered/slang-remastered.md) lists under "Tests" establish what each `slangc` prints for it.

Nothing in the repository starts `run-tests` or its unit tests automatically.
A change to `run-tests`, or to how `slangc` treats `-treat-stdout-as-console`, needs a run of both by hand.

## Adding a Command

A test command is implemented as a function that takes the `Directive` of a test and the `RunSettings` of the run, and returns a `TestResult`.
`directives.py` defines `Directive`, and `command.py` defines the other two types and `TestCommandFunction`, the type of the function, whose documentation says what the function can rely on and what is expected of it.

Adding a command takes three steps:

- Write the function in the module for commands that work like it, or in a new module. `slangc.py` holds the commands that run `slangc`.
- Add the function to the dictionary `COMMAND_FUNCTIONS` of its module, under the name of the command. For a new module, also add its `COMMAND_FUNCTIONS` to the dictionary of the same name in `runner.py`.
- Add the command to the table under [Commands](#commands).

`run_tool_and_check_output` in `tooloutput.py` runs a tool for a test and checks its output with `FileCheck`, with diagnostic annotations, or against an expected file, as the directive of the test asks.

The name of a new module is one lower-case word, without an underscore or a dash, so that the file follows the convention for file names in `docs/design/coding-conventions.md` and Python can still import it.
