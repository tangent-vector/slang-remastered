"""The test manifest: a file that says which test files a run leaves out.

A *test manifest* is a table of test files that the people who maintain the
test suite keep. A row of it gives the path of a test file, a word that is the
*disposition* of the file, and the reasons for the disposition:

```
path<TAB>disposition<TAB>reasons
tests/a.slang<TAB>keep<TAB>as-is
tests/b.slang<TAB>deferred<TAB>cut-autodiff
```

`docs/remastered/tests.md` describes `tests/manifest.tsv`, the manifest of the
fork, and defines the reason codes that its rows give as their reasons.

`run-tests` takes one fact from a manifest. Two dispositions mark a file whose
tests the compiler is not meant to pass: `deferred`, when it is expected to pass
them at a later time, and `drop`, when it is not. A run *leaves out* a file with
one of those two dispositions: it does not run the tests of the file. The tests
of a file with any other disposition run, and so do the tests of a file without
a row.

This module reads a manifest only to find the files that a run leaves out. It
does not know the other dispositions, so it accepts any word as a disposition,
and it does not read the reasons.

A manifest is a text file that `textfiles.read_text_file` can read. Its first
row is the header that the example shows, and the fields of a row are separated
by tabs. A path is relative to the root of the repository and has forward
slashes.
"""

from pathlib import Path

from textfiles import read_text_file, split_like_slang_test

#
# A run needs very little of a manifest, and `read_manifest` could get it from
# the first two fields of each row without looking at the rest. We check the
# form of every row nevertheless, and reject a file with a row of another form.
# People edit a manifest by hand, and a run would test the wrong files, without
# telling anybody, if `read_manifest` misread a row.
#
# We do not check that the path of a row names a test file. A row for a file
# that does not exist has no effect on a run.
#

DISPOSITIONS_OF_FILES_LEFT_OUT = ("deferred", "drop")
"""The dispositions of the files that a run leaves out."""

# The header row that every manifest starts with.
#
_HEADER = "path\tdisposition\treasons"


class ManifestError(Exception):
    """The error that `read_manifest` reports for a file that does not have the
    format of a manifest."""


def read_manifest(path: Path) -> dict[str, str]:
    """Read the disposition of each file that a manifest has a row for, by the
    path of the file.

    Raises `OSError` when the file at `path` cannot be read, and `ManifestError`
    when it is not a well-formed manifest.
    """
    lines = split_like_slang_test(read_text_file(path), "\n")

    # We check the header so that a file of another format, or a manifest whose
    # columns have changed, is reported instead of being misread.
    #
    if not lines or lines[0] != _HEADER:
        raise ManifestError(
            f"{path}:1: the first row must be the header 'path', 'disposition', "
            "'reasons', with a tab between the names"
        )

    dispositions = {}
    for line_number, line in enumerate(lines[1:], start=2):
        location = f"{path}:{line_number}"

        fields = line.split("\t")
        if len(fields) != 3:
            raise ManifestError(
                f"{location}: a row must have three fields with a tab between them"
            )
        file_path, disposition, _reasons = fields

        # A row without a disposition says nothing about its file, so it is a
        # mistake. Any word is a disposition: only the people who keep the
        # manifest know which words they use.
        #
        if not disposition:
            raise ManifestError(f"{location}: the row has no disposition")
        if file_path in dispositions:
            raise ManifestError(f"{location}: '{file_path}' has more than one row")
        dispositions[file_path] = disposition

    return dispositions


def is_left_out(dispositions: dict[str, str], file_path: str) -> bool:
    """Does a run leave a test file out, according to the dispositions of a
    manifest?

    A file without a row is not left out. A new test file is then tested from
    the start, before anybody has given it a row.
    """
    return dispositions.get(file_path) in DISPOSITIONS_OF_FILES_LEFT_OUT
