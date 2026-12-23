"""What the unit tests of `run-tests` share."""

import tempfile
import unittest
from pathlib import Path

from command import RunSettings

SETTINGS = RunSettings(
    slangc_path=Path(__file__).resolve().with_name("slangc"),
    filecheck_path=None,
    timeout_in_seconds=60,
)
"""Settings for a unit test: no `FileCheck`, and the absolute path of a
compiler that does not exist, for the tests that do not run it."""


class TemporaryDirectoryTestCase(unittest.TestCase):
    """A test case whose tests work on files in a directory of their own."""

    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self._directory = Path(directory.name)

    def _get_path(self, name: str) -> str:
        """Get the path of the file with a given name in the directory of the
        test.

        The path has forward slashes. The file does not have to exist.
        """
        return (self._directory / name).as_posix()

    def _write_file(self, name: str, text: str = "") -> str:
        """Write a text file in the directory of the test, and get its path.

        The path has forward slashes. The file gets the text as it is, without
        a change to its line endings, and is empty when no text is given.
        """
        path = self._directory / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8", newline="")
        return path.as_posix()
