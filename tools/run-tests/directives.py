"""Test directives: the comment lines of a test file that say how to test it.

A test file holds its own instructions. A *test directive* is a line comment of
a test file whose first word is `TEST` or `DISABLE_TEST`:

```
//TEST:SIMPLE(filecheck=CHECK): -target spirv -entry main
```

Three parts follow that word:

- The *command*, `SIMPLE` in the example, names a way of testing: which tool is
  run for the test, and how the test is judged by what the tool does.
- The *options*, `filecheck=CHECK` in the example, are a comma-separated list in
  parentheses. They adjust how the test is run and judged. A directive without
  options leaves the parentheses out.
- The *arguments*, `-target spirv -entry main` in the example, are for the tool
  that the command runs.

Every directive of a test file is one *test*, and a test file can have many. A
directive that starts with `DISABLE_TEST` is *disabled*: it keeps its place in
the file, and its test does not run.

`TEST`, `DISABLE_TEST` and `TEST_IGNORE_FILE` are the *test keywords*. A line
comment whose first word is `TEST_IGNORE_FILE` says that its file has no tests
at all.

`parse_directives` turns the text of a test file into a list of `Directive`
values. The constants under "The Names of the Options" are the names of the
options that the code of `run-tests` reads.
"""

import re
from dataclasses import dataclass

from textfiles import strip_spaces_and_tabs

#
# # How Directives Are Parsed
#
# The syntax of a directive is the syntax that `slang-test` accepts, apart from
# the differences that `README.md` in this directory lists, so that both test
# runners find the same directives in a file, with the same parts.
# `README.md` in this directory says how `run-tests` relates to `slang-test`. The
# code of `slang-test` that this module follows is in
# `tools/slang-test/slang-test-main.cpp` (`_gatherTestsForFile`,
# `_gatherTestOptions`, `_parseCommandArguments`, `_parseArg` and
# `applyMacroSubstitution`), in `test-keyword-util.cpp` and in
# `test-output-path-util.cpp`.
#
# The parser works on one line at a time, in three steps:
#
# - It decides whether the line is a comment that starts with a word, and whether
#   that word is a test keyword.
# - For a directive, it splits the rest of the line into the command, the options
#   and the arguments.
# - It makes two changes to the arguments, which "Changes to the Arguments" below
#   describes.
#
# A line that is not a comment with a test keyword is not an error: it is most
# often code, or an ordinary comment. A directive that the parser cannot split is
# an error, and so is a first word that looks like a misspelled test keyword, or
# that is the deprecated keyword `DIAGNOSTIC_TEST`. In
# both cases the author meant to write a test, and a test runner that skipped the
# line would not run that test, and would not tell anybody.
#
# The parser accepts an option with any name. A test file can have a directive
# of a command that `run-tests` does not implement, with options that only that
# command has, so the parser cannot tell a misspelled option from one that it
# does not know. An option that no code reads therefore has no effect, as in
# `slang-test`.
#


class DirectiveError(Exception):
    """The error that the parser reports for a line that was meant as a test
    directive and that cannot be used as one."""


@dataclass(frozen=True)
class Directive:
    """One test directive of a test file, which is also one test."""

    file_path: str
    """The path of the test file, with forward slashes.

    The code that reads the test file, or a file that is named after it, opens
    the path as it is. A relative path is therefore relative to the working
    directory of the process."""

    index: int
    """The index of the directive among the directives of its file, counted
    from zero. Disabled directives are counted too."""

    command: str
    """The command of the test, such as `SIMPLE`. It is never empty."""

    options: dict[str, str]
    """The options of the directive, by name. An option that is written without
    `=` has the empty string as its value. The dictionary holds every option
    that the directive has, whether or not any code reads it. The names of the
    options that are read are the constants under "The Names of the Options"
    below."""

    arguments: tuple[str, ...]
    """The arguments of the directive, after the two changes that the parser
    makes to them: `$dirname` is replaced, and a path after `-o` or
    `-separate-debug-info-output` that is a file name alone has the directory
    of the test file in front.

    The arguments are otherwise as the directive has them. An argument that is
    written with double quotes keeps the quotes, and an argument that a command
    defines for itself, and not for its tool, is among the others."""

    is_enabled: bool
    """False for a directive that starts with `DISABLE_TEST`."""

    @property
    def test_name(self) -> str:
        """The name of the test: the path of the file, then the index for every
        directive but the first, as in `tests/a.slang` and `tests/a.slang.2`.

        `slang-test` gives a test the same name.
        """
        if self.index == 0:
            return self.file_path
        return f"{self.file_path}.{self.index}"


#
# ## The Names of the Options
#
# The options below are the ones that some code of `run-tests` reads. Each
# reader names an option by its constant, so that a misspelled name in the code
# is an error, and not an option that the directive never has.
#

DIAG_OPTION = "diag"
"""`diag=PREFIX`: the test is checked against the diagnostic annotations of the
test file that have the prefix."""

EXIT_CODE_OPTION = "exit-code"
"""`exit-code=N`: the exit code that the tool of the test must have."""

FILECHECK_OPTION = "filecheck"
"""`filecheck=PREFIX`: the test is checked by `FileCheck`, against the check
lines of the test file that have the prefix."""

ID_OPTION = "id"
"""`id=NAME`: a name for the test, by which other tests of its file can wait
for it."""

NO_DOWNSTREAM_VALIDATION_OPTION = "no-downstream-validation"
"""`no-downstream-validation`: the compiler is not asked to validate the code
that it emits for the test."""

NON_EXHAUSTIVE_OPTION = "non-exhaustive"
"""`non-exhaustive`: with `diag=`, the compiler may report more than the test
file announces."""

WAIT_OPTION = "wait"
"""`wait=NAME`: the test needs what the test with the id `NAME` makes. Several
names are separated by `+`."""


def parse_directives(file_path: str, text: str) -> list[Directive]:
    """Parse the directives of a test file, in the order of their lines.

    `file_path` is the path of the file as `Directive.file_path` describes it,
    and `text` is the text of the file, in which every line ending is a line
    feed.

    Returns an empty list for a file that has no directive. The function stops
    at a `TEST_IGNORE_FILE` comment and returns an empty list, whatever the lines
    before the comment are, unless one of them is an error.

    Raises `DirectiveError` for a line that was meant as a directive and cannot
    be used as one: a directive that is malformed, or a comment whose first word
    looks like a misspelled test keyword.
    """
    directives = []
    for line_number, line in enumerate(text.split("\n"), start=1):
        # Most lines of a test file are code. We only look further at a line
        # comment that starts with a word.
        #
        match = _COMMENT_WITH_FIRST_WORD.fullmatch(line)
        if match is None:
            continue
        first_word, rest_of_line = match.groups()

        # A `TEST_IGNORE_FILE` comment removes the directives on the lines before
        # it, and we do not read the lines after it.
        #
        if first_word == "TEST_IGNORE_FILE":
            return []

        # The prefix `DISABLE_` in front of `TEST` makes the other keyword of a
        # directive. We take the prefix off before we compare the word, and
        # remember that it was there.
        #
        is_enabled = not first_word.startswith(_DISABLE_PREFIX)
        word_without_disable_prefix = first_word.removeprefix(_DISABLE_PREFIX)

        location = f"{file_path}:{line_number}"
        if word_without_disable_prefix == "TEST":
            directives.append(
                _parse_directive(
                    file_path, len(directives), is_enabled, rest_of_line, location
                )
            )
        elif _looks_like_misspelled_test_keyword(word_without_disable_prefix):
            raise DirectiveError(
                f"{location}: '{first_word}' is not a test keyword. The test "
                "keywords are TEST, DISABLE_TEST and TEST_IGNORE_FILE."
            )

        #
        # Any other first word makes the line an ordinary comment, or a comment
        # with a meaning for another tool, such as a `//CHECK:` line for
        # `FileCheck`.
        #

    return directives


# The prefix that turns the keyword `TEST` into `DISABLE_TEST`.
#
_DISABLE_PREFIX = "DISABLE_"

# A line comment that starts with a word that could be a test keyword.
#
# The comment can be indented, can start with more than two slashes, and can have
# spaces between the slashes and the word, so that `/// TEST:` is read like
# `//TEST:`. The first group is the word, which has only letters and underscores,
# and which is empty for a comment that does not start with a word.
# The second group is the rest of the line, which is either empty or starts with a
# colon or an opening parenthesis. A word that anything else follows is the start
# of ordinary prose, as in `// TEST the compiler`.
#
_COMMENT_WITH_FIRST_WORD = re.compile(r"[ \t]*//+[ \t]*([A-Za-z_]*)((?:[:(].*)?)")


def _looks_like_misspelled_test_keyword(word: str) -> bool:
    """Does the first word of a comment look like a misspelled test keyword?

    `word` is the first word without the prefix `DISABLE_`, and it is not
    `TEST`. The answer is a guess from the shape of the word, so it can be wrong
    in both directions. The answer is also yes for `DIAGNOSTIC_TEST`, a keyword
    that is deprecated and that the parser treats like a misspelling.
    """
    # Two words that have the shape of a misspelling are correct. `TEST_INPUT`
    # starts a line that describes the input data of a test that runs a shader;
    # such a line is not a directive. `TEST_IGNORE_FILE` reaches this function
    # only when the prefix `DISABLE_` was in front of it, and a disabled
    # `TEST_IGNORE_FILE` comment does nothing.
    #
    if word in ("TEST_INPUT", "TEST_IGNORE_FILE"):
        return False

    # We cannot list the misspellings, so we go by their shape: a misspelling of
    # a test keyword, such as `DISABLED_TEST` or `TEST_DISABLED`, almost always
    # still ends with `_TEST` or starts with `TEST_`, and the first words of
    # other comments rarely do.
    #
    # The shape also covers `DIAGNOSTIC_TEST`, which `slang-test` accepts as a
    # deprecated spelling of `TEST`. We reject it on purpose: no test file needs
    # the old spelling.
    #
    return word.endswith("_TEST") or word.startswith("TEST_")


# The part of a directive that follows the keyword: a colon, the command, the
# options in parentheses if there are any, another colon, and the arguments.
#
# The command ends at the first opening parenthesis or colon, and it has at least one
# character. The options end at the first closing parenthesis, so the value of
# an option cannot have one.
#
_DIRECTIVE_PARTS = re.compile(
    r":(?P<command>[^(:]+)(?:\((?P<options>[^)]*)\))?:(?P<arguments>.*)"
)


def _parse_directive(
    file_path: str, index: int, is_enabled: bool, text: str, location: str
) -> Directive:
    """Parse the part of a directive that follows its keyword.

    `text` is that part of the line. `location` names the file and the line of
    the directive in the message of a `DirectiveError`.

    Raises `DirectiveError`, with a message that starts with `location`, for a
    directive that is malformed.
    """
    parts = _DIRECTIVE_PARTS.fullmatch(text)
    if parts is None:
        raise DirectiveError(
            f"{location}: the test directive is malformed. A directive has the "
            "form //TEST:COMMAND(OPTIONS):ARGUMENTS, and the parentheses with "
            "the options can be left out."
        )

    # The functions that we call for the parts of the directive do not know
    # which line they work on, so the message of an error that one of them
    # raises does not name the line. We put the location in front of it.
    #
    try:
        options = _parse_options(parts["options"] or "")
        arguments = _split_arguments(parts["arguments"])
        arguments = _substitute_directory_name(arguments, file_path)
        arguments = _add_directory_to_bare_output_paths(arguments, file_path)
    except DirectiveError as error:
        raise DirectiveError(f"{location}: {error}") from None

    return Directive(
        file_path=file_path,
        index=index,
        command=parts["command"],
        options=options,
        arguments=tuple(arguments),
        is_enabled=is_enabled,
    )


def _parse_options(text: str) -> dict[str, str]:
    """Parse the options of a directive from the text between its parentheses.

    Raises `DirectiveError`, with a message that does not name the line, for an
    option that is given twice.
    """
    options = {}
    for item in text.split(","):
        # An item with nothing in it, such as the one after a trailing comma, is
        # not an option.
        #
        if not strip_spaces_and_tabs(item):
            continue

        # The name of an option ends at the first `=`, and the rest is the value.
        # For an item without `=`, `partition` gives an empty value.
        #
        name, _, value = item.partition("=")
        name = strip_spaces_and_tabs(name)
        if name in options:
            raise DirectiveError(f"the option '{name}' is given twice")
        options[name] = strip_spaces_and_tabs(value)
    return options


# One argument of a directive: a run of characters with no space or tab outside
# double quotes. The quotes stay part of the argument.
#
_ARGUMENT = re.compile(r'(?:[^ \t"]|"[^"]*")+')


def _split_arguments(text: str) -> list[str]:
    """Split the text after the second colon of a directive into arguments.

    Spaces and tabs separate the arguments. Double quotes keep the spaces between
    them inside one argument, and the quotes remain in the argument: the text
    `-D "A B"` gives the two arguments `-D` and `"A B"`. What a quoted argument
    means is up to the command of the test.

    Raises `DirectiveError`, with a message that does not name the line, for a
    double quote that is never closed.
    """
    # There is no way to write a double quote inside a quoted part, so every
    # double quote opens or closes one. An odd number of them means that the last
    # one was never closed.
    #
    if text.count('"') % 2 != 0:
        raise DirectiveError("an argument has a double quote that is never closed")
    return _ARGUMENT.findall(text)


#
# ## Changes to the Arguments
#
# The working directory of a test is the same for every test file, whichever
# directory the file is in. Two things in the arguments of a directive are
# relative to the test file nevertheless: the word `$dirname`, which stands for
# the directory of the file, and an output path that is a file name alone.
# `slang-test` resolves both when it parses a directive, before the code for any
# command sees the arguments, and so do we.
#


def _substitute_directory_name(arguments: list[str], file_path: str) -> list[str]:
    """Substitute the directory of the test file for `$dirname` in each
    argument."""
    directory = _get_directory(file_path)
    return [argument.replace("$dirname", directory) for argument in arguments]


# The two arguments of `slangc` whose paths the parser changes. An *output
# path* is the argument that follows one of them: the path of a file that
# `slangc` writes. `slangc` has other arguments that name a file to write, and
# the parser leaves their paths as they are, as `slang-test` does.
#
_ARGUMENTS_BEFORE_OUTPUT_PATH = ("-o", "-separate-debug-info-output")


def _add_directory_to_bare_output_paths(
    arguments: list[str], file_path: str
) -> list[str]:
    """Add the directory of the test file to each output path that is a file
    name alone.

    A test that writes a file names it with `-o`, as in `-o module.slang-module`.
    With a file name alone, `slangc` would write the file in its working
    directory, where test files of different directories that choose the same
    name would overwrite each other's files. The result has the directory of
    the test file in front of such a name, so that the file is written beside
    the test file. An output path that has a directory in it is left as it is,
    and so is `-`, which stands for the standard output.

    Raises `DirectiveError`, with a message that does not name the line, for an
    absolute output path, which could not be correct on every machine that runs
    the test.
    """
    directory = _get_directory(file_path)
    result = list(arguments)

    # An output path is the argument that follows `-o` or its like, so we walk
    # the arguments by index, and step over a path once we have dealt with it.
    # The last argument has nothing after it, so the walk ends before it: `-o`
    # in that place has no path, and `slangc` reports it.
    #
    index = 0
    while index + 1 < len(result):
        if result[index] not in _ARGUMENTS_BEFORE_OUTPUT_PATH:
            index += 1
            continue
        path_index = index + 1
        path = result[path_index]
        index += 2

        # The path can be written in double quotes. We decide what kind of path
        # it is without them.
        #
        unquoted_path = path.replace('"', "")
        if unquoted_path == "-":
            continue
        if _is_absolute_on_any_platform(unquoted_path):
            raise DirectiveError(
                f"the output path '{path}' is absolute, so the test cannot run "
                "on another machine. Use a relative path; a file name alone puts "
                "the file beside the test file."
            )

        # A test file whose path has no directory part has an empty directory,
        # and a file name alone is already beside it.
        #
        # We put the directory in front of the argument as it is written. For a
        # file name in double quotes, the directory therefore comes before the
        # opening quote, which is also what `slang-test` produces.
        #
        if directory and not _has_directory(path):
            result[path_index] = f"{directory}/{path}"

    return result


def _get_directory(file_path: str) -> str:
    """Get the directory part of the path of a test file, or an empty string
    for a path without a directory part."""
    return file_path.rpartition("/")[0]


def _has_directory(path: str) -> bool:
    """Does a path name a directory as well as a file?"""
    return "/" in path or "\\" in path


# The start of a path that names a Windows drive, when a slash, a backslash or
# the end of the path follows the drive: `C:\`, `C:/`, or `C:` alone.
#
_WINDOWS_DRIVE_THEN_SEPARATOR_OR_END = re.compile(r"[A-Za-z]:([/\\]|$)")


def _is_absolute_on_any_platform(path: str) -> bool:
    """Is an output path absolute on Windows or on POSIX, in the sense of
    `isAbsoluteOnAnyPlatform` in `tools/slang-test/test-output-path-util.cpp`?

    In that sense, a path is absolute when it starts with a slash or a
    backslash, or with the letter of a drive and a colon that a slash, a
    backslash or the end of the path follows. The answer does not depend on the
    machine that asks, so that a directive that is wrong on one platform is
    rejected on every platform.
    """
    # A leading slash is the root on POSIX. A leading backslash is the root of
    # the current drive, or the start of a network path, on Windows.
    #
    if path.startswith(("/", "\\")):
        return True

    # A path such as `C:name`, which is relative to the current directory of a
    # drive, does not count, although the drive alone does. `slang-test` draws
    # the line in the same place, and we follow it.
    #
    return _WINDOWS_DRIVE_THEN_SEPARATOR_OR_END.match(path) is not None
