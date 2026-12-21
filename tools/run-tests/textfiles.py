"""Reading text in one way throughout `run-tests`.

`read_text_file` gives the text of a file in one form, whatever the encoding
and the line endings of the file on disk are. `split_like_slang_test` and
`strip_spaces_and_tabs` split and trim a piece of text as `slang-test` does.
"""

import codecs
from pathlib import Path

#
# The files of a test suite for a compiler are not all plain UTF-8 text. Some of
# them exist to show how the compiler treats an unusual input: UTF-16 text, a
# byte-order mark, or bytes that are not valid in any encoding. A checkout on
# Windows can also have carriage returns that a checkout on Linux does not have.
# A program that reads such files must get the same text for the same content
# on every machine, so it reads every file through the one function below.
#


def read_text_file(path: Path) -> str:
    """Read the text of a file, and turn every line ending into a line feed.

    The file may be UTF-8, with or without a byte-order mark, or UTF-16 with a
    byte-order mark. The result does not include the byte-order mark. A sequence of
    bytes that is not valid in the encoding of the file becomes the replacement
    character, U+FFFD.

    Raises `OSError` when the file cannot be read.
    """
    data = path.read_bytes()

    # Only a byte-order mark tells us that a file is UTF-16. Without one we take the
    # file to be UTF-8, and the "utf-8-sig" codec skips a UTF-8 byte-order mark when
    # the file has one.
    #
    # We replace invalid bytes instead of raising an error, so that a file with a
    # few such bytes can still be read for the rest of its text.
    #
    if data.startswith((codecs.BOM_UTF16_LE, codecs.BOM_UTF16_BE)):
        text = data.decode("utf-16", errors="replace")
    else:
        text = data.decode("utf-8-sig", errors="replace")

    # A line of a text file can end with a carriage return and a line feed, with a
    # line feed alone, or with a carriage return alone. We replace the two-character
    # ending first, so that it does not become two line feeds.
    #
    return text.replace("\r\n", "\n").replace("\r", "\n")


def split_like_slang_test(text: str, separator: str) -> list[str]:
    """Split a text at a separator into the pieces that `slang-test` gets from
    it.

    The pieces are those between the separators, with one difference from
    `str.split`: the text after the last separator is a piece only when it is
    not empty, so an empty text has no pieces. `StringUtil::split` in
    `slang-test` works in this way. For a text of lines that each end with a
    line feed, the pieces are the lines.
    """
    pieces = text.split(separator)
    if pieces[-1] == "":
        pieces.pop()
    return pieces


def strip_spaces_and_tabs(text: str) -> str:
    """Get a text without the spaces and tabs at its ends.

    `slang-test` removes exactly these two characters where it trims a piece of
    a test file (`UnownedStringSlice::trim`). `str.strip` without an argument
    would also remove carriage returns, form feeds and other white space, and
    the two test runners would then read some test files differently.
    """
    return text.strip(" \t")
