"""Tests of `directives.parse_directives`."""

import unittest

from directives import DirectiveError, parse_directives

# The path of the test file whose text the helpers below parse. A test of a file
# at another place calls `parse_directives` with its own path.
#
_FILE_PATH = "tests/dir/a.slang"


def _parse(text: str):
    """Parse a text as the test file `_FILE_PATH`."""
    return parse_directives(_FILE_PATH, text)


def _parse_one(text: str):
    """Parse a text that is expected to hold exactly one directive, and get
    that directive."""
    (directive,) = _parse(text)
    return directive


class PartsOfADirective(unittest.TestCase):
    """`parse_directives` splits a directive into its command, its options
    and its arguments."""

    def test_command_options_and_arguments(self):
        directive = _parse_one(
            "//TEST:SIMPLE(filecheck=CHECK): -target spirv -entry main"
        )
        self.assertEqual(directive.command, "SIMPLE")
        self.assertEqual(directive.options, {"filecheck": "CHECK"})
        self.assertEqual(directive.arguments, ("-target", "spirv", "-entry", "main"))
        self.assertTrue(directive.is_enabled)

    def test_directive_without_options_or_arguments(self):
        directive = _parse_one("//TEST:SIMPLE:")
        self.assertEqual(directive.command, "SIMPLE")
        self.assertEqual(directive.options, {})
        self.assertEqual(directive.arguments, ())

    def test_option_without_value_has_empty_value(self):
        directive = _parse_one("//TEST:SIMPLE(diag=CHECK,non-exhaustive):")
        self.assertEqual(directive.options, {"diag": "CHECK", "non-exhaustive": ""})

    def test_spaces_around_options_are_not_part_of_them(self):
        directive = _parse_one("//TEST:SIMPLE( filecheck = CHECK , exit-code = 2 ):")
        self.assertEqual(directive.options, {"filecheck": "CHECK", "exit-code": "2"})

    def test_trailing_comma_and_empty_parentheses_give_no_option(self):
        self.assertEqual(
            _parse_one("//TEST:SIMPLE(diag=CHECK,):").options, {"diag": "CHECK"}
        )
        self.assertEqual(_parse_one("//TEST:SIMPLE():").options, {})

    def test_value_of_an_option_can_have_an_equals_sign(self):
        self.assertEqual(_parse_one("//TEST:SIMPLE(a=b=c):").options, {"a": "b=c"})

    def test_tabs_and_repeated_spaces_separate_arguments(self):
        directive = _parse_one("//TEST:SIMPLE:\t-a   -b\t\t-c  ")
        self.assertEqual(directive.arguments, ("-a", "-b", "-c"))

    def test_quotes_keep_spaces_and_stay_in_the_argument(self):
        directive = _parse_one('//TEST:SIMPLE: -D "A B" -I"x y"/z')
        self.assertEqual(directive.arguments, ("-D", '"A B"', '-I"x y"/z'))


class CommentsThatAreDirectives(unittest.TestCase):
    """`parse_directives` tells the comments that are directives from the
    comments that are not."""

    def test_indented_comment(self):
        self.assertEqual(len(_parse("  \t//TEST:SIMPLE:")), 1)

    def test_extra_slashes_and_spaces_before_the_keyword(self):
        self.assertEqual(len(_parse("///TEST:SIMPLE:")), 1)
        self.assertEqual(len(_parse("// TEST:SIMPLE:")), 1)
        self.assertEqual(len(_parse("//// \tTEST:SIMPLE:")), 1)

    def test_directive_after_code_on_the_same_line_is_not_one(self):
        self.assertEqual(_parse("int x; //TEST:SIMPLE:"), [])

    def test_prose_and_other_tools_comments_are_not_directives(self):
        text = "\n".join(
            [
                "// TEST the compiler: it must not crash",
                "//TESTING:SIMPLE:",
                "//CHECK: OpEntryPoint",
                "//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out",
                "// plain comment",
                "void main() {}",
            ]
        )
        self.assertEqual(_parse(text), [])


class DirectivesOfAFile(unittest.TestCase):
    """`parse_directives` numbers the directives of a file, and applies the
    keywords that are about a whole directive or a whole file."""

    def test_directives_are_numbered_in_the_order_of_their_lines(self):
        text = "//TEST:SIMPLE: -a\nvoid f() {}\n//TEST:COMPILE: -b\n"
        first, second = _parse(text)
        self.assertEqual((first.index, first.command), (0, "SIMPLE"))
        self.assertEqual((second.index, second.command), (1, "COMPILE"))

    def test_name_of_a_test_has_the_index_except_for_the_first(self):
        first, second, third = _parse("//TEST:A:\n//TEST:B:\n//TEST:C:\n")
        self.assertEqual(first.test_name, "tests/dir/a.slang")
        self.assertEqual(second.test_name, "tests/dir/a.slang.1")
        self.assertEqual(third.test_name, "tests/dir/a.slang.2")

    def test_disabled_directive_keeps_its_place(self):
        first, second, third = _parse("//TEST:A:\n//DISABLE_TEST:B:\n//TEST:C:\n")
        self.assertFalse(second.is_enabled)
        self.assertEqual(second.command, "B")
        self.assertEqual(third.index, 2)

    def test_ignore_file_comment_removes_every_directive(self):
        self.assertEqual(_parse("//TEST:A:\n//TEST_IGNORE_FILE:\n//TEST:B:\n"), [])
        self.assertEqual(_parse("//TEST:A:\n//TEST_IGNORE_FILE\n"), [])

    def test_disabled_ignore_file_comment_does_nothing(self):
        self.assertEqual(len(_parse("//TEST:A:\n//DISABLE_TEST_IGNORE_FILE:\n")), 1)


class ChangesToTheArguments(unittest.TestCase):
    """`parse_directives` resolves the parts of the arguments that are relative
    to the test file."""

    def test_dirname_becomes_the_directory_of_the_test_file(self):
        directive = _parse_one("//TEST:SIMPLE: -I $dirname -I$dirname/include")
        self.assertEqual(
            directive.arguments, ("-I", "tests/dir", "-Itests/dir/include")
        )

    def test_bare_output_file_goes_beside_the_test_file(self):
        directive = _parse_one(
            "//TEST:SIMPLE: -o a.spv -separate-debug-info-output a.dbg.spv"
        )
        self.assertEqual(
            directive.arguments,
            (
                "-o",
                "tests/dir/a.spv",
                "-separate-debug-info-output",
                "tests/dir/a.dbg.spv",
            ),
        )

    def test_output_path_with_a_directory_is_unchanged(self):
        directive = _parse_one("//TEST:SIMPLE: -o tests/other/a.spv")
        self.assertEqual(directive.arguments, ("-o", "tests/other/a.spv"))

    def test_standard_output_is_not_a_file_name(self):
        self.assertEqual(_parse_one("//TEST:SIMPLE: -o -").arguments, ("-o", "-"))

    def test_output_option_without_a_path_is_unchanged(self):
        self.assertEqual(
            _parse_one("//TEST:SIMPLE: -target spirv -o").arguments[-1], "-o"
        )

    def test_test_file_at_the_root_keeps_bare_output_file(self):
        (directive,) = parse_directives("a.slang", "//TEST:SIMPLE: -o a.spv")
        self.assertEqual(directive.arguments, ("-o", "a.spv"))

    def test_absolute_output_path_is_an_error(self):
        for path in (
            "/tmp/a.spv",
            "C:\\tmp\\a.spv",
            "c:/tmp/a.spv",
            "\\\\server\\a.spv",
            '"/tmp/a.spv"',
        ):
            with self.subTest(path=path):
                with self.assertRaises(DirectiveError):
                    _parse(f"//TEST:SIMPLE: -o {path}")


class LinesThatAreErrors(unittest.TestCase):
    """`parse_directives` raises `DirectiveError` for a line that was meant as
    a directive and cannot be used as one."""

    def test_misspelled_and_deprecated_keywords(self):
        for keyword in (
            "DISABLED_TEST",
            "TEST_DISABLED",
            "IGNORE_TEST",
            "DIAGNOSTIC_TEST",
        ):
            with self.subTest(keyword=keyword):
                with self.assertRaises(DirectiveError):
                    _parse(f"//{keyword}:SIMPLE:")

    def test_malformed_directives(self):
        for line in (
            "//TEST",
            "//TEST:",
            "//TEST:SIMPLE",
            "//TEST::",
            "//TEST:(filecheck=CHECK):",
            "//TEST(filecheck=CHECK):",
            "//TEST:SIMPLE(filecheck=CHECK: -target spirv",
            "//TEST:SIMPLE(filecheck=CHECK) -target spirv",
        ):
            with self.subTest(line=line):
                with self.assertRaises(DirectiveError):
                    _parse(line)

    def test_option_given_twice(self):
        with self.assertRaises(DirectiveError):
            _parse("//TEST:SIMPLE(filecheck=A,filecheck=B):")

    def test_double_quote_that_is_never_closed(self):
        with self.assertRaises(DirectiveError):
            _parse('//TEST:SIMPLE: -D "A B')

    def test_message_names_the_file_and_the_line(self):
        with self.assertRaises(DirectiveError) as raised:
            _parse("void f() {}\n//TEST:SIMPLE")
        self.assertIn("tests/dir/a.slang:2", str(raised.exception))


if __name__ == "__main__":
    unittest.main()
