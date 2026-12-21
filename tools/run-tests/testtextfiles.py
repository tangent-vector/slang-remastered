"""Tests of `textfiles.read_text_file`."""

import unittest
from pathlib import Path

from fixtures import TemporaryDirectoryTestCase
from textfiles import read_text_file, split_like_slang_test, strip_spaces_and_tabs


class ReadingTextFiles(TemporaryDirectoryTestCase):
    """`read_text_file` gives the same text for every encoding and line ending
    that it accepts."""

    def _read_file_with_bytes(self, data: bytes) -> str:
        """Read the text of a file that has the given bytes, which the
        function writes to a file first."""
        path = Path(self._get_path("a.slang"))
        path.write_bytes(data)
        return read_text_file(path)

    def test_utf8_text_is_read_as_it_is(self):
        text = "//TEST:SIMPLE:\nπ\n"
        self.assertEqual(self._read_file_with_bytes(text.encode("utf-8")), text)

    def test_utf8_byte_order_mark_is_not_part_of_the_text(self):
        self.assertEqual(
            self._read_file_with_bytes(b"\xef\xbb\xbf//TEST:SIMPLE:\n"),
            "//TEST:SIMPLE:\n",
        )

    def test_utf16_with_a_byte_order_mark_is_decoded(self):
        for encoding in ("utf-16-le", "utf-16-be"):
            with self.subTest(encoding=encoding):
                data = "\ufeff//TEST:SIMPLE:\n".encode(encoding)
                self.assertEqual(self._read_file_with_bytes(data), "//TEST:SIMPLE:\n")

    def test_every_line_ending_becomes_a_line_feed(self):
        self.assertEqual(
            self._read_file_with_bytes(b"one\r\ntwo\rthree\nfour\r\n\r\n"),
            "one\ntwo\nthree\nfour\n\n",
        )

    def test_invalid_bytes_become_the_replacement_character(self):
        self.assertEqual(
            self._read_file_with_bytes(b"//TEST:SIMPLE:\n\xc3\n"),
            "//TEST:SIMPLE:\n\ufffd\n",
        )

    def test_missing_file_is_an_error(self):
        with self.assertRaises(OSError):
            read_text_file(Path(self._get_path("missing.slang")))


class SplittingAndStrippingText(unittest.TestCase):
    """`split_like_slang_test` and `strip_spaces_and_tabs` treat a piece of
    text as `slang-test` does."""

    def test_text_after_the_last_separator_is_a_piece_only_when_not_empty(self):
        self.assertEqual(split_like_slang_test("a\nb\n", "\n"), ["a", "b"])
        self.assertEqual(split_like_slang_test("a\nb", "\n"), ["a", "b"])
        self.assertEqual(split_like_slang_test("a++b+", "+"), ["a", "", "b"])
        self.assertEqual(split_like_slang_test("", "+"), [])

    def test_only_spaces_and_tabs_are_stripped(self):
        self.assertEqual(strip_spaces_and_tabs(" \t a b\t "), "a b")
        self.assertEqual(strip_spaces_and_tabs("\r a \n"), "\r a \n")


if __name__ == "__main__":
    unittest.main()
