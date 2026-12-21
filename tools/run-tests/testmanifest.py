"""Tests of the `manifest` module."""

import unittest
from pathlib import Path

from fixtures import TemporaryDirectoryTestCase
from manifest import ManifestError, is_left_out, read_manifest

# The header row of a manifest, with its line ending.
#
_HEADER = "path\tdisposition\treasons\n"


class ReadingAManifest(TemporaryDirectoryTestCase):
    """`read_manifest` gives the dispositions of a well-formed manifest, and
    rejects a file of another form."""

    def _read_manifest_with_text(self, text: str) -> dict[str, str]:
        """Read a manifest that has the given text, which the function writes
        to a file first."""
        return read_manifest(Path(self._write_file("manifest.tsv", text)))

    def test_rows_give_the_disposition_of_each_file(self):
        dispositions = self._read_manifest_with_text(
            _HEADER
            + "tests/a.slang\tkeep\t\n"
            + "tests/b.slang\tdeferred\tautodiff,dyn\n"
            + "tests/c.slang\tlater\tany text\n"
        )
        self.assertEqual(
            dispositions,
            {
                "tests/a.slang": "keep",
                "tests/b.slang": "deferred",
                "tests/c.slang": "later",
            },
        )

    def test_manifest_with_only_a_header_lists_no_file(self):
        self.assertEqual(self._read_manifest_with_text(_HEADER), {})

    def test_line_endings_of_windows_are_accepted(self):
        text = "path\tdisposition\treasons\r\ntests/a.slang\tdrop\thlsl\r\n"
        self.assertEqual(self._read_manifest_with_text(text), {"tests/a.slang": "drop"})

    def test_last_row_does_not_need_a_line_ending(self):
        self.assertEqual(
            self._read_manifest_with_text(_HEADER + "tests/a.slang\tkeep\t"),
            {"tests/a.slang": "keep"},
        )

    def test_missing_or_wrong_header_is_an_error(self):
        for text in ("", "tests/a.slang\tkeep\t\n", "path\tdisposition\n"):
            with self.subTest(text=text):
                with self.assertRaises(ManifestError):
                    self._read_manifest_with_text(text)

    def test_row_without_three_fields_is_an_error(self):
        for row in (
            "tests/a.slang\tkeep\n",
            "tests/a.slang\tkeep\tx\ty\n",
            "tests/a.slang\n",
        ):
            with self.subTest(row=row):
                with self.assertRaises(ManifestError):
                    self._read_manifest_with_text(_HEADER + row)

    def test_empty_line_is_an_error(self):
        for text in (
            _HEADER + "\n" + "tests/a.slang\tkeep\t\n",
            _HEADER + "tests/a.slang\tkeep\t\n" + "\n",
        ):
            with self.subTest(text=text):
                with self.assertRaises(ManifestError):
                    self._read_manifest_with_text(text)

    def test_any_word_is_a_disposition(self):
        self.assertEqual(
            self._read_manifest_with_text(_HEADER + "tests/a.slang\tlater\t\n"),
            {"tests/a.slang": "later"},
        )

    def test_row_without_a_disposition_is_an_error_that_names_its_row(self):
        with self.assertRaises(ManifestError) as raised:
            self._read_manifest_with_text(
                _HEADER + "tests/a.slang\tkeep\t\ntests/b.slang\t\t\n"
            )
        self.assertIn(":3:", str(raised.exception))

    def test_file_with_two_rows_is_an_error(self):
        with self.assertRaises(ManifestError):
            self._read_manifest_with_text(
                _HEADER + "tests/a.slang\tkeep\t\ntests/a.slang\tdrop\t\n"
            )


class DecidingWhatIsLeftOut(unittest.TestCase):
    """`is_left_out` is true for the files with the dispositions `deferred` and
    `drop`, and for no other file."""

    def test_only_deferred_and_drop_files_are_left_out(self):
        dispositions = {
            "keep.slang": "keep",
            "other.slang": "any other word",
            "deferred.slang": "deferred",
            "drop.slang": "drop",
        }
        self.assertEqual(
            {path: is_left_out(dispositions, path) for path in dispositions},
            {
                "keep.slang": False,
                "other.slang": False,
                "deferred.slang": True,
                "drop.slang": True,
            },
        )

    def test_file_without_a_row_is_not_left_out(self):
        self.assertFalse(is_left_out({}, "new.slang"))
        self.assertFalse(is_left_out({"a.slang": "drop"}, "new.slang"))


if __name__ == "__main__":
    unittest.main()
