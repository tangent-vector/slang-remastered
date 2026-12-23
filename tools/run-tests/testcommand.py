"""Tests of the `command` module."""

import dataclasses
import unittest
from pathlib import Path

from fixtures import SETTINGS


class BuildingTheSettingsOfARun(unittest.TestCase):
    """`RunSettings` asserts that the path of each of its executables is
    absolute."""

    def test_relative_slangc_path_trips_an_assertion(self):
        with self.assertRaises(AssertionError):
            dataclasses.replace(SETTINGS, slangc_path=Path("bin/slangc"))

    def test_relative_filecheck_path_trips_an_assertion(self):
        with self.assertRaises(AssertionError):
            dataclasses.replace(SETTINGS, filecheck_path=Path("bin/FileCheck"))


if __name__ == "__main__":
    unittest.main()
