#!/usr/bin/env python3
"""Check what the C++ and Objective-C++ files of a directory include, and where they hold `Slang::`.

The design of Slang Remastered (`docs/remastered/README.md`, "A separable
front end") has a stated list of what the remastered front end may use from
the rest of the source tree. This script
checks the C++ and Objective-C++ files of one directory against a list of
that kind, by the two rules below. It is written for the remastered front
end, and holds neither the paths of the front end nor its list: the
command line gives them. The exit status says whether the script reported
anything, so that a test can run the script.

Usage, with Python 3.9 or later:

```text
python extras/check-remastered-front-end-uses.py
    --checked-directory DIR
    --include-directories DIR [DIR ...]
    --allowed-paths PATH [PATH ...]
    [--imported-names-headers FILE [FILE ...]]
```

A relative path on the command line is relative to the root of the
repository that holds the script, so that a command line means the same in
every working directory. A repeated option keeps only its last occurrence.

The _checked files_ are the files under `--checked-directory`, at any
depth, whose names end in `.h`, `.cpp`, or `.mm`, in letters of either
case. A file under a subdirectory that is a symbolic link is not a checked
file. The script recognizes an include directive in a line of a checked
file that begins, after any white space, with `#`, any white space, and
the word `include`, or the word `import` of Objective-C++. It has two rules:

- **Allowed headers.** An include directive of a checked file names a
  checked file, an _allowed header_, or a header that is not in the source
  tree, such as a header of the C++ standard library. An allowed header is a
  file at or under one of the _allowed paths_, which `--allowed-paths`
  names. The script looks for the path of a directive in the order of
  GCC: for a path in quotes, in the directory of the checked file, and
  then, for a path of either form, in each directory of
  `--include-directories` in turn. The directive names the first file that
  the script finds. The script takes a header to be in the source tree
  exactly when it finds the header in those directories, wherever they lie.
  `--include-directories` therefore has to name every include directory of
  the build of the checked files, in the order in which the build gives
  them to its compiler: a header in a directory that the command line
  leaves out passes as one that is not in the source tree. A directive also
  breaks the rule when no path in quotes or in angle brackets directly
  follows its word `include` or `import`, as when the directive gives a
  macro in the place of a path, because the script cannot tell which header
  such a directive names.

- **The imported-names headers.** The text `Slang::` appears in no checked
  file but the _imported-names headers_: the checked files, which
  `--imported-names-headers` names, that import what the checked files use
  from the namespace `Slang`. A using-declaration there, such as
  `using Slang::String;`, imports one name, and a namespace alias, such as
  `namespace Diagnostics = Slang::Diagnostics;`, imports a nested namespace
  whole. `Slang` is the namespace in which the Slang compiler's libraries
  declare their names. The allowed headers declare many more names than the
  checked files use, and the imported-names headers say which names, or
  which nested namespaces, those are. The script does not check what an
  imported-names header imports, which is for a person to read. The text
  does not count where `Slang` is the end of a longer identifier, such as
  `NotSlang`. Without `--imported-names-headers`, the script does not apply
  the rule.

The script reads the lines of a checked file as text, and knows nothing of
the syntax of C++. It therefore applies both rules to a comment, to a
string literal, and to code that the preprocessor skips. A pass does not
show that the checked files use nothing else from the rest of the source
tree, because the script has limits such as these:

- The script does not recognize an include directive that is spelled in
  another way, such as one that follows a comment on its line, or
  `#include_next`.
- The script does not find a header that the path of a directive names
  only where the file system ignores the case of letters, as on Windows
  and macOS, unless the script runs on such a file system itself.
- The script does not find a use of a name of `Slang` that lacks the text
  `Slang::`, such as a use that follows the using-directive
  `using namespace Slang;`.
- The script does not find a use of something that a checked file declares
  for itself, in place of including the header that declares it.
- The script reads no file but the checked files, because the rules concern
  only what a checked file names itself. Neither rule reaches what an
  allowed header goes on to include or to declare.

A _violation_ is a breach of one rule by one line of a checked file. The
script prints one line to standard output for each violation: the path of
the file, the number of the line, and what the line does. It cannot judge
a checked file that is not valid UTF-8, or that it reaches through a
symbolic link, and prints one line for such a file, without the number of
a line. Its exit status is 0 when it prints nothing, 1 when it prints a
line, and 2 when the command line is not valid, which it says on standard
error. A command line is not valid when a path on it does not name what
its option requires: a directory for `--checked-directory` and
`--include-directories`, a file or a directory for `--allowed-paths`, and a
checked file for each path of `--imported-names-headers`.
"""

from __future__ import annotations

import argparse
import re
import sys
from dataclasses import dataclass
from pathlib import Path

#
# The script has two parts. A `DirectoryCheck` holds what a command line
# asks for, and finds the violations. `main` makes a `DirectoryCheck` from
# the command line, and prints what the check finds.
#
# Whether a line breaks a rule depends on no other line of its file, so a
# `DirectoryCheck` has one method for each rule, which describes how a
# given line breaks the rule.
#
# We read the checked files as text, and do not ask a compiler which
# headers they include. A compiler can report them, but the option that
# asks for the report and the form of the report differ between the
# compilers that the project supports, and the report needs a compilation
# of every checked file. Reading text needs only the files and the include
# directories of their build.
#

# The root of the repository that holds this script.
#
REPOSITORY_ROOT = Path(__file__).resolve().parents[1]

# The suffixes of the names of the checked files. They are the suffixes of
# the C++ and Objective-C++ files that `slang_glob_sources`, in
# `cmake/Glob.cmake`, collects as the sources of a build target, so the
# script reads every such file that the build of any platform takes from
# the checked directory: like CMake on Windows and macOS, it ignores case.
#
CHECKED_FILE_SUFFIXES = (".h", ".cpp", ".mm")

# An include directive that the script recognizes, with the path of the
# included file when a path in quotes or in angle brackets directly follows
# the word `include` or `import`. GCC and Clang accept `import` in C++ too.
#
INCLUDE_DIRECTIVE_PATTERN = re.compile(
    r"\s*#\s*(?:include|import)\b\s*"
    r'(?:"(?P<quoted_path>[^"]+)"|<(?P<bracketed_path>[^>]+)>)?'
)

# The text `Slang::` where `Slang` is not the end of a longer identifier,
# such as `NotSlang`.
#
SLANG_SCOPE_RESOLUTION_PATTERN = re.compile(r"(?<![A-Za-z0-9_])Slang::")


@dataclass(frozen=True)
class DirectoryCheck:
    """A check of the files of one directory against the two rules that the
    module's documentation states.

    Every path that a check holds is absolute and resolved.
    """

    checked_directory: Path
    """The directory that holds the checked files."""

    include_directories: tuple[Path, ...]
    """The directories that `--include-directories` names, in the order in
    which the script looks in them for the path of an include directive."""

    allowed_paths: tuple[Path, ...]
    """The allowed paths, which `--allowed-paths` names."""

    imported_names_headers: tuple[Path, ...]
    """The imported-names headers, each of which has to be a checked file
    before a call of `get_report_lines`. The tuple is empty when the rule of
    the imported-names headers does not apply."""

    repository_root: Path
    """The root of the repository, which a reported path is relative to."""

    def __post_init__(self) -> None:
        # The methods of the class compare paths, and two paths for one
        # file can compare as unequal unless both are absolute and resolved,
        # so we assert that form of every path that the check holds.
        #
        paths = [self.checked_directory, self.repository_root]
        paths += self.include_directories + self.allowed_paths + self.imported_names_headers
        for path in paths:
            assert path == path.resolve(), f"`{path}` is not absolute and resolved"

    def get_checked_files(self) -> list[Path]:
        """Get the paths of the checked files, sorted as `Path` values."""
        # We sort the paths so that the report, which follows their order,
        # does not depend on the order in which the file system lists them.
        # `rglob` does not look under a subdirectory that is a symbolic
        # link, and neither does `slang_glob_sources`.
        #
        return sorted(
            path
            for path in self.checked_directory.rglob("*")
            if self._is_path_of_checked_file(path) and path.is_file()
        )

    def get_report_lines(self) -> list[str]:
        """Get the lines that the script prints about the checked files.

        Returns one line for each violation, and one for each checked file
        that the script cannot judge, in the order of the paths of the checked
        files, then of the lines of each file, and then of the two rules.
        """
        report_lines: list[str] = []
        for checked_file in self.get_checked_files():
            reported_checked_file = self._get_reported_path(checked_file)

            # Both rules know a checked file by its resolved path: as the
            # file that a directive names, and as an imported-names header.
            # A symbolic link, or a junction of Windows, gives a file a path
            # that is not resolved, so we report the file and do not judge it.
            #
            if checked_file != checked_file.resolve():
                description = "is reached through a symbolic link, which the script does not read"
                report_lines.append(f"{reported_checked_file}: {description}")
                continue

            # A file can begin with a byte order mark, which the `utf-8-sig`
            # encoding keeps out of the first line, where it would hide an
            # include directive from the pattern.
            #
            # We cannot judge the lines of a file that is not valid UTF-8,
            # so we report the file, and do not let it pass unread.
            #
            try:
                text = checked_file.read_text(encoding="utf-8-sig")
            except UnicodeDecodeError:
                description = "is not valid UTF-8, so the script cannot read it"
                report_lines.append(f"{reported_checked_file}: {description}")
                continue

            # `read_text` has turned every line ending into a line feed, and
            # we split the text at line feeds alone, so that a line has the
            # number that an editor and a compiler give it. `str.splitlines`
            # also ends a line at other characters, such as a form feed.
            #
            # A line can break both rules, which is two violations, and
            # then it has a line of the report for each.
            #
            for line_number, line in enumerate(text.split("\n"), start=1):
                for description in (
                    self._describe_allowed_headers_violation(line, checked_file),
                    self._describe_imported_names_headers_violation(line, checked_file),
                ):
                    if description is not None:
                        report_lines.append(
                            f"{reported_checked_file}:{line_number}: {description}"
                        )

        return report_lines

    def _describe_allowed_headers_violation(self, line: str, checked_file: Path) -> str | None:
        """Describe how a line of a checked file breaks the rule of the
        allowed headers.

        Returns `None` for a line that keeps the rule.
        """
        # The rule concerns only a line that holds an include directive.
        #
        directive = INCLUDE_DIRECTIVE_PATTERN.match(line)
        if directive is None:
            return None

        # Only a path in quotes is looked for in the directory of the file
        # that holds the directive. When the pattern finds no path in
        # either form, as when the directive gives a macro, we cannot tell
        # which header the directive names: only the preprocessor knows
        # what a macro expands to.
        #
        quoted_path = directive.group("quoted_path")
        bracketed_path = directive.group("bracketed_path")
        if quoted_path is not None:
            searched_directories = (checked_file.parent, *self.include_directories)
            included_file = self._find_file(quoted_path, searched_directories)
        elif bracketed_path is not None:
            included_file = self._find_file(bracketed_path, self.include_directories)
        else:
            return "has an include directive with no path that the script recognizes"

        # We take a path that names no file in the searched directories to
        # be a header that is not in the source tree, which the rule allows.
        #
        if included_file is None:
            return None

        # The rule allows a checked file, whose own lines the script
        # judges. Any other file, of the checked directory or not, has
        # lines that the script does not read, and needs an allowed path.
        #
        if self._is_path_of_checked_file(included_file):
            return None

        for allowed_path in self.allowed_paths:
            if self._is_at_or_under(included_file, allowed_path):
                return None

        reported_included_file = self._get_reported_path(included_file)
        return (
            f"includes `{reported_included_file}`, "
            "which is neither a checked file nor an allowed header"
        )

    def _describe_imported_names_headers_violation(
        self, line: str, checked_file: Path
    ) -> str | None:
        """Describe how a line of a checked file breaks the rule of the
        imported-names headers.

        Returns `None` for a line that keeps the rule.
        """
        # Without an imported-names header, the rule does not apply, and
        # with one or more, it does not apply to those headers themselves.
        #
        if not self.imported_names_headers:
            return None
        if checked_file in self.imported_names_headers:
            return None

        if SLANG_SCOPE_RESOLUTION_PATTERN.search(line) is None:
            return None

        reported_headers = ", ".join(
            f"`{self._get_reported_path(header)}`" for header in self.imported_names_headers
        )
        return f"has the text `Slang::` outside the imported-names headers ({reported_headers})"

    def _is_path_of_checked_file(self, path: Path) -> bool:
        """Is `path` the path of a checked file, if a file exists there?

        Such a path is under the checked directory, and has the suffix of a
        checked file. `path` is absolute, and holds no `..`.
        """
        if not path.name.lower().endswith(CHECKED_FILE_SUFFIXES):
            return False
        return self.checked_directory in path.parents

    @staticmethod
    def _is_at_or_under(path: Path, ancestor: Path) -> bool:
        """Is `path` equal to `ancestor`, or the path of something under the
        directory `ancestor`?"""
        return path == ancestor or ancestor in path.parents

    @staticmethod
    def _find_file(directive_path: str, searched_directories: tuple[Path, ...]) -> Path | None:
        """Find the file that the path of an include directive names.

        Returns the resolved path of the first file that the path names in
        one of the directories, in their order, or `None` for none. An
        absolute path names the same file in every directory.
        """
        for directory in searched_directories:
            candidate = directory / directive_path
            if candidate.is_file():
                return candidate.resolve()
        return None

    def _get_reported_path(self, path: Path) -> str:
        """Get the form in which the script reports the path of a file.

        The form has forward slashes. For a file under the root of the
        repository it is relative to that root, and so the same on every
        platform and in every checkout. For any other file it is absolute.
        """
        if path.is_relative_to(self.repository_root):
            return path.relative_to(self.repository_root).as_posix()
        return path.as_posix()


def resolve_argument_path(path: Path, repository_root: Path) -> Path:
    """Resolve a path of the command line to its absolute and resolved form.

    A relative path is relative to `repository_root`.
    """
    return (repository_root / path).resolve()


def main(arguments: list[str], repository_root: Path = REPOSITORY_ROOT) -> int:
    """Run the check that a command line describes, print its report, and
    get the exit status of the script.

    `arguments` holds the arguments of the command line, without the name
    of the script. A relative path among them is relative to
    `repository_root`, which is absolute and resolved.

    Returns 0 or 1. For a command line that is not valid, `main` does not
    return: it raises `SystemExit` with the code 2.
    """
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument("--checked-directory", required=True, type=Path, metavar="DIR")
    parser.add_argument(
        "--include-directories", required=True, nargs="+", type=Path, metavar="DIR"
    )
    parser.add_argument("--allowed-paths", required=True, nargs="+", type=Path, metavar="PATH")
    parser.add_argument(
        "--imported-names-headers", nargs="+", default=[], type=Path, metavar="FILE"
    )
    options = parser.parse_args(arguments)

    checked_directory = resolve_argument_path(options.checked_directory, repository_root)
    include_directories = tuple(
        resolve_argument_path(path, repository_root) for path in options.include_directories
    )
    allowed_paths = tuple(
        resolve_argument_path(path, repository_root) for path in options.allowed_paths
    )
    imported_names_headers = tuple(
        resolve_argument_path(path, repository_root) for path in options.imported_names_headers
    )

    check = DirectoryCheck(
        checked_directory=checked_directory,
        include_directories=include_directories,
        allowed_paths=allowed_paths,
        imported_names_headers=imported_names_headers,
        repository_root=repository_root,
    )

    # We refuse a path that does not name what its option requires, because
    # the check would then not do what its caller meant:
    #
    # - Without the checked directory, the script finds no checked file,
    #   and reports nothing.
    # - Without one of the include directories, the script takes each
    #   header that the compiler finds there to be outside the source tree.
    # - An allowed path at which nothing exists allows nothing.
    # - An imported-names header that is not a checked file exempts no file
    #   from the rule of the imported-names headers.
    #
    for directory in (checked_directory, *include_directories):
        if not directory.is_dir():
            parser.error(f"`{directory}` is not a directory")
    for allowed_path in allowed_paths:
        if not allowed_path.exists():
            parser.error(f"the allowed path `{allowed_path}` does not exist")
    checked_files = check.get_checked_files()
    for imported_names_header in imported_names_headers:
        if imported_names_header not in checked_files:
            parser.error(
                f"the imported-names header `{imported_names_header}` is not a checked file"
            )

    report_lines = check.get_report_lines()
    for report_line in report_lines:
        print(report_line)

    if report_lines:
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
