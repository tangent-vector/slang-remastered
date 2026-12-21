#!/usr/bin/env python3
"""Tests for the script that measures the Slang Remastered metrics.

The tests run when this file runs:

```bash
python extras/tests/test-measure-remastered-metrics.py
```

`docs/remastered/metrics.md` defines each metric, and the tests are of five
kinds:

- Most tests give the script a few lines of source text that were written
  for the test, and check that the script gives the count that the
  definition of a metric gives for them.
- Some tests check the text or the names that a function of the script gets
  from such lines, where a count would not show a mistake.
- The tests whose names end in `not_measured` check that the script
  refuses to measure what it cannot read, or what lacks something that a
  metric requires.
- One test reads the document itself, and compares the names of the rows of
  its table with the labels of the script, so an edit to that table can
  fail it.
- The tests of `TestOutput` check the two forms of output and the command
  line of the script.
"""

from __future__ import annotations

import contextlib
import importlib.util
import io
import json
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

REPOSITORY_ROOT = Path(__file__).resolve().parents[2]

# The script has dashes in its name, as the scripts of `extras` do, so an
# `import` statement cannot name it. We load it as a module by its path.
#
SCRIPT_PATH = REPOSITORY_ROOT / "extras" / "measure-remastered-metrics.py"
SCRIPT_SPEC = importlib.util.spec_from_file_location("measure_remastered_metrics", SCRIPT_PATH)

# For a path that ends in `.py`, Python always returns a specification that
# has a loader. The types of `spec_from_file_location` and of the `loader`
# attribute both allow `None`, so we state what we expect before we use
# them.
#
assert SCRIPT_SPEC is not None and SCRIPT_SPEC.loader is not None
script = importlib.util.module_from_spec(SCRIPT_SPEC)

# The script's data classes look their module up by name when Python creates
# them, so the module has to be registered before its code runs.
#
sys.modules[SCRIPT_SPEC.name] = script
SCRIPT_SPEC.loader.exec_module(script)


class TestDocument(unittest.TestCase):
    """Tests that the script and the document that defines the metrics agree."""

    def test_rows_of_the_table_are_named_for_the_metrics(self) -> None:
        """The table of the document begins with one row for each metric, in the script's order."""
        document_path = REPOSITORY_ROOT / "docs" / "remastered" / "metrics.md"

        # The table is the first run of lines of the document that begin
        # with `|`. Its first two lines are the heading and the rule under
        # it, and the name of a row is the text of its first cell.
        #
        table_lines: list[str] = []
        for line in document_path.read_text(encoding="utf-8").splitlines():
            if line.startswith("|"):
                table_lines.append(line)
            elif table_lines:
                break
        row_names = [line.split("|")[1].strip() for line in table_lines[2:]]

        labels = [
            label for group in script.get_metric_groups() for label in group.label_of_key.values()
        ]
        self.assertEqual(row_names[: len(labels)], labels)


class TestReadingCPPText(unittest.TestCase):
    """Tests of the functions that read the structure of C++ text."""

    # One example of each thing that is not code, around three statements
    # that are. The directive `#define ONE` ends on the line where its
    # comment closes, so the text after the comment on that line is part of
    # the directive.
    #
    TEXT_WITH_NON_CODE = "\n".join(
        [
            "int before = 1; // a line comment with a brace { and SLANG_PASS(x)",
            "/* a block comment",
            "   that runs on } */ int between = 2;",
            'const char* text = "a string with } and // and \\" in it";',
            "char open = '{'; char quote = '\\'';",
            'const char* raw = R"delimiter(a raw string with " and ) and { in it)delimiter";',
            "#define TWO_LINES(x) \\",
            "    { x }",
            "#define ONE 1 /* a block comment that starts in a directive",
            "   and closes on a later line { */ + NOT_CODE",
            "int after = 3;",
        ]
    )

    def test_non_code_is_removed(self) -> None:
        """Comments, quoted literals and directives go, and the code around them stays."""
        code = script.remove_non_code(self.TEXT_WITH_NON_CODE)

        for kept_text in ("int before = 1;", "int between = 2;", "int after = 3;"):
            self.assertIn(kept_text, code)
        for removed_text in (
            "{",
            "}",
            '"',
            "'",
            "//",
            "SLANG_PASS",
            "TWO_LINES",
            "raw string",
            "NOT_CODE",
        ):
            self.assertNotIn(removed_text, code)

    def test_comments_alone_are_removed(self) -> None:
        """`remove_comments` keeps the quoted literals and the directives."""
        text = script.remove_comments(self.TEXT_WITH_NON_CODE)

        for kept_text in ('"a string with } and // and \\" in it"', "'{'", "#define TWO_LINES"):
            self.assertIn(kept_text, text)
        for removed_text in ("a line comment", "a block comment", "SLANG_PASS"):
            self.assertNotIn(removed_text, text)

    def test_method_names(self) -> None:
        """Only a declaration of a method with a name of its own yields a name."""
        # The first four members are methods, one for each way in
        # which a declaration of one can end, and one with braces in its
        # parameter list.
        #
        # The members of the second group are not methods: a use of
        # a macro, a nested type, a data member whose initializer calls a
        # function, and a data member that points to a function.
        #
        # The members of the third group have no name of their own: two
        # constructors, a destructor and two operators.
        #
        # The last member is a method in a form that the script
        # does not recognize.
        #
        body = """
            virtual SLANG_NO_THROW SlangResult SLANG_MCALL pureVirtual(int a, void (*b)(int)) = 0;
            const char* definedInline() const { return helper(1); }
            Kind declaredOnly();
            void withDefaultArgument(Options options = {});

            SLANG_COM_INTERFACE(0x1, 0x2, 0x3, {0xC0});
            enum class Kind { None, Some };
            int scale = 2 * getDefaultScale();
            static void (*callback)(int);

            Widget();
            explicit Widget(int size);
            virtual ~Widget() {}
            operator bool() const;
            bool operator==(const Widget& other) const;

            void declaredWithOverride() override;
        """

        names = script.get_method_names("Widget", script.collapse_braces(body))

        self.assertEqual(
            names, {"pureVirtual", "definedInline", "declaredOnly", "withDefaultArgument"}
        )

    def test_function_body(self) -> None:
        """The body of a function is the text in the braces of its one definition."""
        code = """
            int f(int x);
            int g() { return f(1); }
            int f(int x) { return x; }
        """

        self.assertEqual(script.get_function_body(code, "f").strip(), "return x;")

    def test_function_without_one_definition_is_not_measured(self) -> None:
        """A function with no definition, or with two, has no body that the script can choose."""
        cases = [
            ("no definition", "int f(int x); int g() { return f(1); }"),
            ("two definitions", "int f(int x) { return x; } int f(float x) { return 0; }"),
        ]
        for description, code in cases:
            with self.subTest(description):
                with self.assertRaises(script.NotMeasuredError):
                    script.get_function_body(code, "f")


# The recognizer of target-identity references that the tests of pass call
# sites and of target-identity references use.
#
TARGET_IDENTITY_REFERENCE_RECOGNIZER = script.TargetIdentityReferenceRecognizer(
    ["isKhronosTarget", "isMetalTarget"]
)


class TestPassCallSites(unittest.TestCase):
    """Tests of which uses of `SLANG_PASS` count, and which of them are target-gated."""

    def count_call_sites(self, statements: str) -> tuple[int, int]:
        """Count the pass call sites in `statements`, and the target-gated ones among them."""
        counts = script.count_pass_call_sites(
            script.remove_non_code(statements), TARGET_IDENTITY_REFERENCE_RECOGNIZER
        )
        return counts["pass_call_sites"], counts["pass_call_sites_target_gated"]

    def test_nesting_decides_target_gating(self) -> None:
        """The statements that a call site is nested in decide whether it is target-gated.

        A call site is target-gated when it is nested in a statement whose
        gating condition holds a target-identity reference.
        """
        # Each case is a description, the statements, and the expected
        # numbers of pass call sites and of target-gated ones.
        #
        cases = [
            (
                "no condition",
                "SLANG_PASS(a);",
                (1, 0),
            ),
            (
                "a condition that does not mention the target",
                "if (options.flag) SLANG_PASS(a);",
                (1, 0),
            ),
            (
                "a condition that names a target",
                "if (target == CodeGenTarget::HLSL) SLANG_PASS(a);",
                (1, 1),
            ),
            (
                "a condition that calls a target-family predicate",
                "if (isKhronosTarget(targetRequest) && options.flag) { SLANG_PASS(a); }",
                (1, 1),
            ),
            (
                "the else branches of a condition that names a target",
                """
                if (target == CodeGenTarget::HLSL) {}
                else if (options.flag) SLANG_PASS(a);
                else { SLANG_PASS(b); }
                """,
                (2, 2),
            ),
            (
                "a statement after a target-gated statement",
                "if (target == CodeGenTarget::HLSL) SLANG_PASS(a); SLANG_PASS(b);",
                (2, 1),
            ),
            (
                "a call site in the parentheses of a statement",
                """
                if (isMetalTarget(target))
                {
                    if (SLANG_PASS(a)) changed = true;
                }
                if (SLANG_PASS(b) && isMetalTarget(target)) changed = true;
                """,
                (2, 1),
            ),
            (
                "a switch over the target, with a call site before the label that names a target",
                """
                switch (target)
                {
                default:
                    SLANG_PASS(a);
                    break;
                case CodeGenTarget::SPIRV:
                case CodeGenTarget::SPIRVAssembly:
                    SLANG_PASS(b);
                    break;
                }
                """,
                (2, 2),
            ),
            (
                "a switch over something else",
                "switch (stage) { case Stage::Compute: SLANG_PASS(a); break; }",
                (1, 0),
            ),
            (
                "a switch over the target inside a switch over something else",
                """
                switch (stage)
                {
                case Stage::Compute:
                    switch (target) { case CodeGenTarget::HLSL: SLANG_PASS(a); break; }
                    SLANG_PASS(b);
                    break;
                }
                """,
                (2, 1),
            ),
            (
                "a label with a conditional operator in parentheses",
                """
                switch (kind)
                {
                case (wide ? 0 : int(CodeGenTarget::Metal)):
                    SLANG_PASS(a);
                    break;
                }
                """,
                (1, 1),
            ),
            (
                "a condition on a property of the target",
                "if (doesTargetSupportClassInstances(targetRequest)) SLANG_PASS(a);",
                (1, 0),
            ),
            (
                "a condition on an enumerator that names no target",
                "if (target == CodeGenTarget::Unknown) SLANG_PASS(a);",
                (1, 0),
            ),
            (
                "loops whose parentheses do not mention the target",
                """
                do { SLANG_PASS(a); } while (changed);
                for (auto inst : insts) SLANG_PASS(b);
                while (changed) { SLANG_PASS(c); }
                """,
                (3, 0),
            ),
            (
                "for and while loops whose parentheses name a target",
                """
                for (int i = 0; isMetalTarget(target) && i < 2; i++) SLANG_PASS(a);
                while (target == CodeGenTarget::HLSL) { SLANG_PASS(b); }
                """,
                (2, 2),
            ),
            (
                "a do loop, whose body runs at least once whatever its condition is",
                "do { SLANG_PASS(a); } while (isMetalTarget(target));",
                (1, 0),
            ),
            (
                "a do loop as a branch of an if, with a call site in its while clause",
                """
                if (isMetalTarget(target)) do SLANG_PASS(a); while (SLANG_PASS(b));
                else SLANG_PASS(c);
                """,
                (3, 3),
            ),
        ]
        for description, statements, expected_counts in cases:
            with self.subTest(description):
                self.assertEqual(self.count_call_sites(statements), expected_counts)

    def test_unreadable_statements_are_not_measured(self) -> None:
        """The script does not measure the call sites of statements whose nesting it cannot read."""
        cases = [
            (
                "a use of a macro with no semicolon, which runs on into an if statement",
                "SLANG_UNUSED(x) if (isMetalTarget(target)) SLANG_PASS(a);",
            ),
            (
                "the same, with no space between the macro and the keyword",
                "SLANG_UNUSED(x)if (isMetalTarget(target)) SLANG_PASS(a);",
            ),
            (
                "a try block",
                "try { SLANG_PASS(a); } catch (...) { }",
            ),
            (
                "a call site in the body of a lambda",
                "auto run = [&]() { if (isMetalTarget(target)) SLANG_PASS(a); };",
            ),
            (
                "a case label outside every switch",
                "case 1: SLANG_PASS(a);",
            ),
            (
                "a case label with a conditional operator outside parentheses",
                "switch (kind) { case wide ? 0 : 1: SLANG_PASS(a); }",
            ),
            (
                "an if with no statement after its parentheses",
                "if (options.flag)",
            ),
            (
                "a brace that is never closed",
                "if (options.flag) { SLANG_PASS(a);",
            ),
        ]
        for description, statements in cases:
            with self.subTest(description):
                with self.assertRaises(script.NotMeasuredError):
                    self.count_call_sites(statements)


class TestTargetIdentityReferences(unittest.TestCase):
    """Tests of what counts as a target-identity reference."""

    def test_forms_that_count(self) -> None:
        """Enumerators that name a target and calls to predicates count, and nothing else does."""
        text = """
            bool isMetalTarget(CodeGenTarget target);
            bool isMetalTarget(CodeGenTarget target)
            {
                return target == CodeGenTarget::Metal;
            }
            void f(CodeGenTarget target)
            {
                // A comment that mentions CodeGenTarget::GLSL and isMetalTarget(target).
                if (isMetalTarget(target) || isKhronosTarget(target)) {}
                auto none = CodeGenTarget::Unknown;
                auto count = CodeGenTarget::CountOf;
                bool supported = doesTargetSupportClassInstances(request);
            }
        """

        code = script.remove_non_code(text)
        reference_count = TARGET_IDENTITY_REFERENCE_RECOGNIZER.count_references(code)

        # The references are `CodeGenTarget::Metal`, in the body of the
        # definition of a predicate, and the two calls in the condition of
        # the `if`.
        #
        self.assertEqual(reference_count, 3)


class TestLuaTable(unittest.TestCase):
    """Tests of reading the IR instruction definitions."""

    def test_instructions_are_counted(self) -> None:
        """An entry with nested entries is a category, and every other entry is an instruction."""
        text = """
            local insts = {
                { nop = {} },
                -- A line comment with a brace { in it.
                --[[ A block comment that holds an entry:
                { removed = {} },
                --]]
                {
                    Type = {
                        hoistable = true,
                        { Void = { struct_name = "VoidType" } },
                        { ["and"] = { operands = { { "left" }, { "right" } } } },
                    },
                },
                { Call = { operands = { { "callee" }, { "args", variadic = true } } } };
            }
        """

        table = script.parse_lua_table(text, text.index("{"))

        # The instructions are `nop`, `Void`, `and` and `Call`. `Type` is a
        # category, and `removed` is in a comment.
        #
        self.assertEqual(script.count_instructions(table), 4)

    def test_unreadable_table_is_not_measured(self) -> None:
        """The script does not measure a table that its reader cannot read to the end."""
        cases = [
            ("text outside the subset of Lua", "{ { a = function() end } }"),
            ("a table with no closing brace", "{ { a = {} }"),
        ]
        for description, text in cases:
            with self.subTest(description):
                with self.assertRaises(script.NotMeasuredError):
                    script.parse_lua_table(text, 0)

    def test_malformed_entry_is_not_measured(self) -> None:
        """The script does not count a table with an entry that is not `{ name = { ... } }`."""
        cases = [
            ("an entry that is not a table", '{ "nop" }'),
            ("an entry with two names", "{ { a = {}, b = {} } }"),
            ("an entry whose description is not a table", "{ { a = 1 } }"),
        ]
        for description, text in cases:
            with self.subTest(description):
                table = script.parse_lua_table(text, 0)
                with self.assertRaises(script.NotMeasuredError):
                    script.count_instructions(table)


class TestMeasuringSourceTrees(unittest.TestCase):
    """Tests that measure small source trees, which each test writes for itself."""

    def setUp(self) -> None:
        """Choose the places of two source trees in a new, empty directory.

        Neither tree exists until a test writes a file in it.
        """
        self.temporary_directory = tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary_directory.cleanup)
        root = Path(self.temporary_directory.name)
        self.trees = script.SourceTrees(slang=root / "slang", slang_rhi=root / "slang-rhi")

    def write_file(self, root: Path, relative_path: str, text: str) -> None:
        """Write a file of a source tree, and make the directories that it needs."""
        path = root / relative_path
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8", newline="\n")

    def test_absent_trees_are_not_measured(self) -> None:
        """When neither source tree exists, every metric has a reason and no value."""
        measurements = script.measure_all_metrics(self.trees)

        expected_keys = [key for group in script.get_metric_groups() for key in group.label_of_key]
        self.assertEqual([measurement.key for measurement in measurements], expected_keys)
        for measurement in measurements:
            with self.subTest(measurement.key):
                self.assertIsNone(measurement.value)
                self.assertTrue(measurement.reason_not_measured)

    def test_lines(self) -> None:
        """The lines of files of every type count, through nested directories."""
        slang = self.trees.slang
        self.write_file(slang, "source/slang/a.cpp", "one\ntwo\n")
        self.write_file(slang, "source/slang/ir/notes.md", "one\nno newline at the end")
        self.write_file(slang, "source/other/b.cpp", "not under source/slang\n")

        # The first file has two newline characters and the second has one.
        #
        self.assertEqual(script.measure_source_slang_lines(self.trees), {"source_slang_lines": 3})

    def test_ir_pass_file_pairs(self) -> None:
        """A name counts when it has both a header and an implementation file."""
        pass_directory = "source/slang/ir-passes/"
        self.write_file(self.trees.slang, pass_directory + "slang-ir-paired.h", "")
        self.write_file(self.trees.slang, pass_directory + "slang-ir-paired.cpp", "")
        self.write_file(self.trees.slang, pass_directory + "slang-ir-header-only.h", "")
        self.write_file(self.trees.slang, pass_directory + "slang-ir-implementation-only.cpp", "")

        self.assertEqual(script.measure_ir_pass_file_pairs(self.trees), {"ir_pass_file_pairs": 1})

    def test_nested_pass_directory_is_not_measured(self) -> None:
        """The script does not measure pass files when a nested directory holds a C++ file."""
        # The measurement of the diagnostic sites reads the declarations of
        # the sink and of the macros, and the two drivers, before it reads
        # the pass files. We write those files so that the nested file is
        # the only thing that the script can object to.
        #
        self.write_diagnostic_declarations()
        pass_directory = "source/slang/ir-passes/"
        self.write_file(self.trees.slang, pass_directory + "slang-ir-paired.h", "")
        self.write_file(self.trees.slang, pass_directory + "slang-ir-paired.cpp", "")
        self.write_file(self.trees.slang, pass_directory + "nested/slang-ir-other.cpp", "")
        self.write_file(self.trees.slang, "source/slang/lower-to-ir/slang-lower-to-ir.cpp", "")
        self.write_file(self.trees.slang, "source/slang/slang-emit.cpp", "")

        for measure in (
            script.measure_ir_pass_file_pairs,
            script.measure_pass_file_diagnostic_sites,
        ):
            with self.subTest(measure.__name__):
                with self.assertRaises(script.NotMeasuredError) as raised:
                    measure(self.trees)
                self.assertIn("nested", str(raised.exception))

    def test_ir_opcodes(self) -> None:
        """The script finds the table of instructions in its file, and counts the instructions."""
        self.write_file(
            self.trees.slang,
            "source/slang/ir/slang-ir-insts.lua",
            "local other = { { notAnInstruction = {} } }\n"
            "local insts = {\n"
            "    { nop = {} },\n"
            "    { Type = { { Void = {} }, { Bool = {} } } },\n"
            "}\n"
            "return insts\n",
        )

        # The instructions are `nop`, `Void` and `Bool`. The entry of the
        # other table is not in the table called `insts`.
        #
        self.assertEqual(script.measure_ir_opcodes(self.trees), {"ir_opcodes": 3})

    def test_file_without_the_instruction_table_is_not_measured(self) -> None:
        """The script does not count opcodes in a file that has no table called `insts`."""
        self.write_file(
            self.trees.slang,
            "source/slang/ir/slang-ir-insts.lua",
            "local instructions = { { nop = {} } }\n",
        )

        with self.assertRaises(script.NotMeasuredError) as raised:
            script.measure_ir_opcodes(self.trees)

        self.assertIn("no table called insts", str(raised.exception))

    def test_slang_files_under_tests(self) -> None:
        """A file under `tests` counts when its name ends in `.slang`."""
        self.write_file(self.trees.slang, "tests/a.slang", "")
        self.write_file(self.trees.slang, "tests/nested/b.slang", "")
        self.write_file(self.trees.slang, "tests/nested/b.slang.expected", "")
        self.write_file(self.trees.slang, "tests/nested/c.hlsl", "")

        self.assertEqual(
            script.measure_slang_files_under_tests(self.trees), {"slang_files_under_tests": 2}
        )

    def test_file_that_is_not_utf8_is_not_measured(self) -> None:
        """The script does not measure a metric that reads a C++ file that is not UTF-8."""
        # The measurement reads the target header before any other file, so
        # we write a header that it accepts.
        #
        self.write_target_header()
        path = self.trees.slang / "source" / "slang" / "latin1.cpp"
        path.write_bytes(b"// caf\xe9\nint x;\n")

        with self.assertRaises(script.NotMeasuredError) as raised:
            script.measure_target_identity_references(self.trees)

        self.assertIn("UTF-8", str(raised.exception))

    # The declarations of a target header: two overloads of one predicate, a
    # second predicate, a function that asks about a property, and a
    # function whose name begins with `is` and that takes no target.
    #
    TARGET_DECLARATIONS = """
        bool isMetalTarget(TargetRequest* targetReq);
        bool isMetalTarget(CodeGenTarget target);
        bool isKhronosTarget(CodeGenTarget target);
        bool doesTargetSupportClassInstances(TargetRequest* targetReq);
        bool isValidVersion(int version);
    """

    def write_target_header(
        self,
        enumeration_head: str = "enum class CodeGenTarget : int",
        enumerators: str = "Unknown, None, HLSL, Metal, CountOf",
        declarations: str = TARGET_DECLARATIONS,
    ) -> None:
        """Write a target header that defines `CodeGenTarget` and declares some functions."""
        self.write_file(
            self.trees.slang,
            "source/slang/slang-target.h",
            f"{enumeration_head} {{ {enumerators} }};\n{declarations}",
        )

    def test_target_identity_references(self) -> None:
        """The count covers every C++ file under `source/slang`, the target header included."""
        # The header holds one reference, in the body of an inline function.
        # Its declarations of the predicates are not references.
        #
        self.write_target_header(
            declarations=self.TARGET_DECLARATIONS
            + "inline bool isHLSL(CodeGenTarget t) { return t == CodeGenTarget::HLSL; }\n"
        )

        # A file in a nested directory holds two references: a call to a
        # predicate and an enumerator. The reference in its comment does not
        # count, and neither does anything in a file that is not C++.
        #
        slang = self.trees.slang
        self.write_file(
            slang,
            "source/slang/emission/nested/emit.cpp",
            "// isMetalTarget(target)\n"
            "bool f(CodeGenTarget t) { return isMetalTarget(t) || t == CodeGenTarget::Metal; }\n",
        )
        self.write_file(slang, "source/slang/notes.md", "CodeGenTarget::HLSL\n")

        self.assertEqual(
            script.measure_target_identity_references(self.trees),
            {"target_identity_references": 3},
        )

    def test_target_family_predicates_are_read_from_the_header(self) -> None:
        """A predicate is a `bool` function whose name begins with `is` and that takes a target."""
        self.write_target_header()

        reference_recognizer = script.read_target_identity_reference_recognizer(self.trees)

        self.assertEqual(
            reference_recognizer.predicate_names, {"isMetalTarget", "isKhronosTarget"}
        )

    def test_changed_target_header_is_not_measured(self) -> None:
        """The script does not count references when the target header lacks what they rest on."""
        # Each case is a description, the arguments that write the header,
        # and a word that the reason has to hold.
        #
        cases = [
            (
                "an enumerator that names no target has another name",
                {"enumerators": "Invalid, None, HLSL, Metal, CountOf"},
                "Unknown",
            ),
            (
                "the header declares no predicate",
                {"declarations": "bool doesTargetSupportClassInstances(TargetRequest* t);"},
                "predicate",
            ),
            (
                "the enumeration is not an enum class",
                {"enumeration_head": "enum CodeGenTarget"},
                "CodeGenTarget",
            ),
        ]
        for description, header_arguments, expected_word in cases:
            with self.subTest(description):
                self.write_target_header(**header_arguments)

                with self.assertRaises(script.NotMeasuredError) as raised:
                    script.measure_target_identity_references(self.trees)

                self.assertIn(expected_word, str(raised.exception))

    def write_back_end_driver(self, macro_definition: str) -> None:
        """Write a back-end driver whose `linkAndOptimizeIR` has two pass call sites.

        `macro_definition` is the `#define` directive that the driver holds
        inside the body of the function, where the real driver defines
        `SLANG_PASS`. The driver also declares the function ahead of its
        definition and calls it afterward, so that a test of the call sites
        also shows that the script takes the body from the definition alone.
        """
        self.write_file(
            self.trees.slang,
            "source/slang/slang-emit.cpp",
            f"""
            Result linkAndOptimizeIR(CodeGenContext* context);

            Result linkAndOptimizeIR(CodeGenContext* context)
            {{
            {macro_definition}
                SLANG_PASS(always);
                if (isMetalTarget(context->getTargetReq()))
                    SLANG_PASS(onlyForMetal);
                return SLANG_OK;
            }}

            Result emit(CodeGenContext* context) {{ return linkAndOptimizeIR(context); }}
            """,
        )

    def test_pass_call_sites(self) -> None:
        """The call sites are the uses of the macro in the body of `linkAndOptimizeIR`."""
        self.write_target_header()
        self.write_back_end_driver("#define SLANG_PASS(pass, ...) run(#pass, pass, ##__VA_ARGS__)")

        self.assertEqual(
            script.measure_pass_call_sites(self.trees),
            {"pass_call_sites": 2, "pass_call_sites_target_gated": 1},
        )

    def test_pass_call_site_outside_the_function_is_not_measured(self) -> None:
        """The script does not count call sites when another function uses the macro as well."""
        self.write_target_header()
        self.write_file(
            self.trees.slang,
            "source/slang/slang-emit.cpp",
            """
            #define SLANG_PASS(pass, ...) run(#pass, pass, ##__VA_ARGS__)
            void runEarlyPasses() { SLANG_PASS(early); }
            Result linkAndOptimizeIR(CodeGenContext* context)
            {
                runEarlyPasses();
                SLANG_PASS(late);
                return SLANG_OK;
            }
            """,
        )

        with self.assertRaises(script.NotMeasuredError) as raised:
            script.measure_pass_call_sites(self.trees)

        self.assertIn("outside linkAndOptimizeIR", str(raised.exception))

    def test_renamed_pass_macro_is_not_measured(self) -> None:
        """A driver that does not define `SLANG_PASS` has no pass call sites to count."""
        self.write_target_header()
        self.write_back_end_driver("#define RUN_PASS(pass, ...) run(#pass, pass, ##__VA_ARGS__)")

        with self.assertRaises(script.NotMeasuredError) as raised:
            script.measure_pass_call_sites(self.trees)

        self.assertIn("SLANG_PASS", str(raised.exception))

    # One function that holds one diagnostic site.
    #
    ONE_SITE = "void f(DiagnosticSink* sink) { sink->diagnose(Diagnostics::A{}); }\n"

    # The members of `DiagnosticSink` that report a diagnostic.
    #
    SINK_MEMBERS = """
        bool diagnose(Diagnostic const& diagnostic);
        void diagnoseRaw(Severity severity, char const* message);
        bool diagnoseWithoutSourceView(Diagnostic const& diagnostic);
    """

    # A header of macros: two reporting macros, the second of which
    # continues onto another line, and a macro that reports nothing.
    #
    MACRO_HEADER_TEXT = (
        "#define SLANG_DIAGNOSE_UNEXPECTED(sink, pos, message) (sink)->diagnose(message)\n"
        "#define SLANG_UNIMPLEMENTED(sink, pos, what) \\\n"
        "    (sink)->diagnose(Unimplemented{(what), (pos)})\n"
        "#define SLANG_STRINGIFY(x) #x\n"
    )

    def write_diagnostic_declarations(
        self,
        sink_members: str = SINK_MEMBERS,
        macro_header_text: str = MACRO_HEADER_TEXT,
    ) -> None:
        """Write the headers that declare the names by which a diagnostic site is recognized."""
        self.write_file(
            self.trees.slang,
            "source/compiler-core/slang-diagnostic-sink.h",
            f"class DiagnosticSink {{ public: {sink_members} }};\n",
        )
        self.write_file(self.trees.slang, "source/slang/slang-diagnostics.h", macro_header_text)

    def write_pass_files_with_diagnostic_sites(self) -> None:
        """Write two drivers, pass files of every category and one emitter, with their sites."""
        slang = self.trees.slang
        one_site = self.ONE_SITE
        self.write_diagnostic_declarations()

        # The front-end driver includes `slang-ir-front.h` and
        # `slang-ir-both.h` from `ir-passes`. Its third directive includes
        # a `slang-ir-autodiff-back.h` from another directory, which is not
        # the header of a pass file.
        #
        self.write_file(
            slang,
            "source/slang/lower-to-ir/slang-lower-to-ir.cpp",
            '#include "slang/ir-passes/slang-ir-front.h"\n'
            '#include "../ir-passes/slang-ir-both.h"\n'
            '#include "slang/ir/slang-ir-autodiff-back.h"\n',
        )

        # The back-end driver includes `slang-ir-autodiff-back.h` and
        # `slang-ir-both.h` from `ir-passes`. Its two directives for
        # `slang-ir-unincluded.h` are in comments.
        #
        self.write_file(
            slang,
            "source/slang/slang-emit.cpp",
            '#include "slang/ir-passes/slang-ir-autodiff-back.h"\n'
            '#include "slang/ir-passes/slang-ir-both.h"\n'
            '// #include "slang/ir-passes/slang-ir-unincluded.h"\n'
            "/*\n"
            '#include "slang/ir-passes/slang-ir-unincluded.h"\n'
            "*/\n",
        )

        # Only the front-end driver includes the header of
        # `slang-ir-front.cpp`, which has one site. Its use of a macro that
        # reports nothing is not a site. `slang-ir-front.h` is in the same
        # category, and has no site.
        #
        pass_directory = "source/slang/ir-passes/"
        self.write_file(
            slang,
            pass_directory + "slang-ir-front.cpp",
            one_site + "const char* name = SLANG_STRINGIFY(front);\n",
        )
        self.write_file(
            slang, pass_directory + "slang-ir-front.h", "void f(DiagnosticSink* sink);\n"
        )

        # Both drivers include the header of `slang-ir-both.cpp`, which has
        # two sites: a call and a use of a reporting macro. Its header has
        # no site.
        #
        self.write_file(
            slang,
            pass_directory + "slang-ir-both.cpp",
            one_site
            + 'void g(DiagnosticSink* sink) { SLANG_UNIMPLEMENTED(sink, loc, "g"); }\n',
        )
        self.write_file(slang, pass_directory + "slang-ir-both.h", "")

        # Only the back-end driver includes the header of
        # `slang-ir-autodiff-back.cpp`, which has two sites: a call and a
        # use of the other reporting macro. A call in a comment is not a
        # site. Its header has no site. The file has `autodiff` in its name,
        # and its sites are still no part of the metric for autodiff pass
        # files, which is for another category.
        #
        self.write_file(
            slang,
            pass_directory + "slang-ir-autodiff-back.cpp",
            one_site
            + 'void g(DiagnosticSink* sink) { SLANG_DIAGNOSE_UNEXPECTED(sink, loc, "g"); }\n'
            + "// sink->diagnose(Diagnostics::InAComment{});\n",
        )
        self.write_file(slang, pass_directory + "slang-ir-autodiff-back.h", "")

        # Two files are pass files that neither driver includes, with one
        # site each. The site of `slang-ir-unincluded.h` is a call through
        # `.`, and `slang-ir-autodiff-unincluded.cpp` has `autodiff` in its
        # name.
        #
        self.write_file(
            slang,
            pass_directory + "slang-ir-unincluded.h",
            "inline void h(DiagnosticSink& sink) { sink.diagnoseRaw(Severity::Error, text); }\n",
        )
        self.write_file(slang, pass_directory + "slang-ir-autodiff-unincluded.cpp", one_site)

        # The one emitter has one site.
        #
        self.write_file(slang, "source/slang/emission/slang-emit-x.cpp", one_site)

    def test_pass_file_diagnostic_sites(self) -> None:
        """A pass file is classified by which of the two drivers include its header."""
        self.write_pass_files_with_diagnostic_sites()

        self.assertEqual(
            script.measure_pass_file_diagnostic_sites(self.trees),
            {
                "diagnostic_sites_front_end_driver_only": 1,
                "pass_files_with_diagnostic_sites_front_end_driver_only": 1,
                "diagnostic_sites_both_drivers": 2,
                "pass_files_with_diagnostic_sites_both_drivers": 1,
                "diagnostic_sites_back_end_driver_only": 2,
                "pass_files_with_diagnostic_sites_back_end_driver_only": 1,
                "diagnostic_sites_neither_driver": 2,
                "pass_files_with_diagnostic_sites_neither_driver": 2,
                "diagnostic_sites_neither_driver_autodiff": 1,
            },
        )

    def test_emission_and_optimize_and_pray_sites(self) -> None:
        """Each total adds the sites of the emitters to those of some categories of pass file."""
        self.write_pass_files_with_diagnostic_sites()

        self.assertEqual(
            script.measure_emission_diagnostic_sites(self.trees), {"diagnostic_sites_emission": 1}
        )

        # The pass file that only the back-end driver includes has two
        # sites, the pass files that neither driver includes have two, and
        # the emitter has one. The pass file that both drivers include adds
        # two more.
        #
        self.assertEqual(
            script.measure_optimize_and_pray_sites(self.trees),
            {
                "optimize_and_pray_sites_excluding_both_drivers_pass_files": 5,
                "optimize_and_pray_sites_including_both_drivers_pass_files": 7,
            },
        )

    def test_renamed_reporting_method_is_not_measured(self) -> None:
        """The script does not count sites when the sink lacks one of the reporting methods."""
        self.write_pass_files_with_diagnostic_sites()
        self.write_diagnostic_declarations(
            sink_members=self.SINK_MEMBERS.replace("diagnoseRaw", "reportRaw")
        )

        for measure in (
            script.measure_pass_file_diagnostic_sites,
            script.measure_emission_diagnostic_sites,
            script.measure_optimize_and_pray_sites,
        ):
            with self.subTest(measure.__name__):
                with self.assertRaises(script.NotMeasuredError) as raised:
                    measure(self.trees)
                self.assertIn("diagnoseRaw", str(raised.exception))

    def test_header_without_the_sink_is_not_measured(self) -> None:
        """The script does not count sites when the header does not define `DiagnosticSink`."""
        self.write_pass_files_with_diagnostic_sites()
        self.write_file(
            self.trees.slang,
            "source/compiler-core/slang-diagnostic-sink.h",
            f"class DiagnosticReporter {{ public: {self.SINK_MEMBERS} }};\n",
        )

        with self.assertRaises(script.NotMeasuredError) as raised:
            script.measure_emission_diagnostic_sites(self.trees)

        self.assertIn("does not define the class DiagnosticSink", str(raised.exception))

    def test_header_without_reporting_macros_is_not_measured(self) -> None:
        """The script does not count sites when the header defines no reporting macro."""
        self.write_pass_files_with_diagnostic_sites()
        self.write_diagnostic_declarations(macro_header_text="#define SLANG_STRINGIFY(x) #x\n")

        with self.assertRaises(script.NotMeasuredError) as raised:
            script.measure_pass_file_diagnostic_sites(self.trees)

        self.assertIn("macro", str(raised.exception))

    def test_ast_node_classes(self) -> None:
        """A class counts when its chain of first base classes reaches `NodeBase`."""
        # The two headers each define a nested `Iterator`. The first has no
        # base class, and the second derives from `Decl`. The script knows a
        # class by its name alone, so `Iterator` counts, and counts once.
        #
        self.write_file(
            self.trees.slang,
            "source/slang/ast/slang-ast-base.h",
            """
            class Unrelated;
            enum class Kind { A, B };
            class NodeBase {};
            class Decl : public NodeBase { struct Iterator {}; };
            class VarDecl final : public Decl {};
            """,
        )
        self.write_file(
            self.trees.slang,
            "source/slang/ast/slang-ast-support-types.h",
            """
            class Helper : public RefObject { struct Iterator : public Decl {}; };
            struct Plain {};
            """,
        )

        # The names that count are `NodeBase`, `Decl`, `VarDecl` and
        # `Iterator`.
        #
        self.assertEqual(script.measure_ast_node_classes(self.trees), {"ast_node_classes": 4})

    def test_ast_headers_without_the_root_class_are_not_measured(self) -> None:
        """The script does not count AST node classes when no header defines `NodeBase`."""
        self.write_file(
            self.trees.slang,
            "source/slang/ast/slang-ast-base.h",
            "class Decl : public NodeBase {};\n",
        )

        with self.assertRaises(script.NotMeasuredError) as raised:
            script.measure_ast_node_classes(self.trees)

        self.assertIn("NodeBase", str(raised.exception))

    def test_command_line_options(self) -> None:
        """Each record of each `Option` array is one option, with or without a size on the array."""
        self.write_file(
            self.trees.slang,
            "source/slang/slang-options.cpp",
            """
            const Option generalOpts[] = {
                {OptionKind::Help, "-h,-help,--help", "-h or -h <category>", "Print { this }."},
                {OptionKind::Target, "-target", nullptr, "Choose the target."},
            };
            const Option otherOpts[1] = {{OptionKind::Stage, "-stage"}};
            void parse(OptionKind kind) { switch (kind) { case OptionKind::Help: break; } }
            """,
        )

        self.assertEqual(
            script.measure_command_line_options(self.trees), {"command_line_options": 3}
        )

    def test_file_without_option_arrays_is_not_measured(self) -> None:
        """The script does not count options in a file that holds no array of `Option` records."""
        self.write_file(
            self.trees.slang,
            "source/slang/slang-options.cpp",
            'const OptionInfo generalOpts[] = {{OptionKind::Help, "-h"}};\n',
        )

        with self.assertRaises(script.NotMeasuredError) as raised:
            script.measure_command_line_options(self.trees)

        self.assertIn("no array of Option records", str(raised.exception))

    def test_option_array_with_another_form_is_not_measured(self) -> None:
        """The script does not count an array that holds more than records in braces."""
        self.write_file(
            self.trees.slang,
            "source/slang/slang-options.cpp",
            'const Option generalOpts[] = {{OptionKind::Help, "-h"}, kTargetOption};\n',
        )

        with self.assertRaises(script.NotMeasuredError) as raised:
            script.measure_command_line_options(self.trees)

        self.assertIn("records in braces", str(raised.exception))

    # A header that declares a small public API of every layer: two COM
    # interfaces, one reflection type, one type that is neither, and two
    # exported functions.
    #
    MAIN_HEADER_TEXT = """
        #define SLANG_API
        #define SLANG_COM_INTERFACE(a, b, c, d) static Guid getTypeGuid();

        struct ISlangUnknown
        {
            SLANG_COM_INTERFACE(0x0, 0x0, 0x0, {0xC0})

            virtual SLANG_NO_THROW SlangResult SLANG_MCALL queryInterface(void** out) = 0;
            virtual SLANG_NO_THROW uint32_t SLANG_MCALL addRef() = 0;
        };
        struct ISlangBlob : public ISlangUnknown
        {
            SLANG_COM_INTERFACE(0x1, 0x0, 0x0, {0xC0});
            virtual SLANG_NO_THROW size_t SLANG_MCALL getSize() = 0;
            size_t getSize(size_t unit) { return getSize() / unit; }
        };
        struct TypeReflection
        {
            enum class Kind { None };
            const char* getName() { return spReflectionType_GetName(this); }
            Kind getKind() const;
            size_t getSize() { return 0; }
        };
        struct NotPartOfTheAPI
        {
            int getValue() { return 1; }
        };
        SLANG_API const char* spGetBuildTagString();
        SLANG_API void slang_shutdown();
    """

    def write_public_api(self, main_header_text: str = MAIN_HEADER_TEXT) -> None:
        """Write the headers of a public API, with `main_header_text` as the text of `slang.h`."""
        self.write_file(self.trees.slang, "include/slang.h", main_header_text)
        self.write_file(
            self.trees.slang,
            "include/slang-deprecated.h",
            """
            SLANG_API const char* spReflectionType_GetName(SlangReflectionType* type);
            SLANG_API SlangResult
            spCompile(SlangCompileRequest* request);
            """,
        )

    def test_public_api(self) -> None:
        """The script counts each layer: interfaces, method names, and flat `sp*` functions."""
        self.write_public_api()

        # The interfaces are `ISlangUnknown` and `ISlangBlob`, and their
        # method names are `queryInterface`, `addRef` and `getSize`. The one
        # reflection type is `TypeReflection`, and its method names are
        # `getName`, `getKind` and `getSize`. The flat `sp*` functions are
        # the three exported functions whose names begin with `sp`, and one
        # of those names begins with `spReflection`. The exported function
        # `slang_shutdown` is in no layer.
        #
        self.assertEqual(
            script.measure_public_api(self.trees),
            {
                "public_api_com_interfaces": 2,
                "public_api_com_interface_method_names": 3,
                "public_api_reflection_method_names": 3,
                "public_api_flat_sp_functions": 3,
                "public_api_flat_sp_reflection_functions": 1,
            },
        )

    def test_public_api_without_its_marks_is_not_measured(self) -> None:
        """The script does not measure an API whose header lacks a name that marks the API."""
        # Each case is the name that the reason has to mention, the text of
        # the header that makes the name present, and the text that takes
        # its place.
        #
        cases = [
            ("SLANG_COM_INTERFACE", "#define SLANG_COM_INTERFACE", "#define SLANG_INTERFACE"),
            ("SLANG_API", "#define SLANG_API", "#define SLANG_EXPORT"),
            ("spReflection", "spReflectionType_GetName(this)", "getNameOfType(this)"),
        ]
        for name, present_text, replacement_text in cases:
            with self.subTest(name):
                self.assertIn(present_text, self.MAIN_HEADER_TEXT)
                self.write_public_api(
                    self.MAIN_HEADER_TEXT.replace(present_text, replacement_text)
                )

                with self.assertRaises(script.NotMeasuredError) as raised:
                    script.measure_public_api(self.trees)

                self.assertIn(name, str(raised.exception))

    def test_public_api_in_use(self) -> None:
        """A method name is in use when a client calls a method of that name."""
        self.write_public_api()
        slang = self.trees.slang

        # slang-rhi calls `getSize` and `getName`, the second of them in the
        # definition of a macro. Its call to `addRef` is in a comment.
        #
        self.write_file(
            self.trees.slang_rhi,
            "src/device.cpp",
            "#define NAME_OF(type) type.getName()\n"
            "void f() { blob->getSize(); /* unknown->addRef(); */ }\n",
        )

        # The render test tool calls a `getKind` that is not a member
        # function, and an example calls `queryInterface`.
        #
        self.write_file(slang, "tools/render-test/main.cpp", "void g() { getKind(); }\n")
        self.write_file(slang, "examples/hello/main.cpp", "void h() { x.queryInterface(0); }\n")

        # `getSize` is a method name of both layers, so the calls put two
        # method names of each layer in use.
        #
        self.assertEqual(
            script.measure_public_api_in_use(self.trees),
            {
                "public_api_com_interface_method_names_in_use": 2,
                "public_api_reflection_method_names_in_use": 2,
            },
        )

    def test_absent_slang_rhi_is_not_measured(self) -> None:
        """Without the slang-rhi source tree, use of the API has no value."""
        # The other two clients are present, so the absence of slang-rhi is
        # the one thing that keeps the script from measuring.
        #
        self.write_public_api()
        slang = self.trees.slang
        self.write_file(slang, "tools/render-test/main.cpp", "void g() { blob->getSize(); }\n")
        self.write_file(slang, "examples/hello/main.cpp", "void h() { blob->getSize(); }\n")

        with self.assertRaises(script.NotMeasuredError) as raised:
            script.measure_public_api_in_use(self.trees)

        self.assertIn("slang-rhi", str(raised.exception))


class TestOutput(unittest.TestCase):
    """Tests of the two forms of output, and of the command line."""

    # One metric that was measured, and one that was not.
    #
    MEASUREMENTS = [
        script.Measurement(key="first", label="First metric", value=1234, reason_not_measured=None),
        script.Measurement(
            key="second", label="Second metric", value=None, reason_not_measured="x is absent"
        ),
    ]

    def test_text_output(self) -> None:
        """Each line holds a value and a label, or a label and the reason for no value."""
        self.assertEqual(
            script.format_measurements_as_text(self.MEASUREMENTS),
            "1234  First metric\n      Second metric: not measured (x is absent)",
        )

    def test_json_output(self) -> None:
        """The JSON document holds the four fields of every metric, in order."""
        document = json.loads(script.format_measurements_as_json(self.MEASUREMENTS))

        self.assertEqual(
            document,
            {
                "metrics": [
                    {
                        "key": "first",
                        "label": "First metric",
                        "value": 1234,
                        "reason_not_measured": None,
                    },
                    {
                        "key": "second",
                        "label": "Second metric",
                        "value": None,
                        "reason_not_measured": "x is absent",
                    },
                ]
            },
        )

    def test_command_line(self) -> None:
        """The script measures the checkout that `--checkout` names, and prints every metric."""
        with tempfile.TemporaryDirectory() as directory:
            checkout = Path(directory) / "slang"
            command_line = ["measure-remastered-metrics.py", "--checkout", str(checkout), "--json"]
            output = io.StringIO()
            with mock.patch.object(sys, "argv", command_line):
                arguments = script.parse_arguments()
                with contextlib.redirect_stdout(output):
                    exit_status = script.main()

        # Without `--slang-rhi`, the slang-rhi source tree is the submodule
        # of the checkout. The checkout is absent, so the script measures
        # nothing, and still reports on every metric and succeeds.
        #
        self.assertEqual(arguments.slang_rhi, checkout / "external" / "slang-rhi")
        self.assertEqual(exit_status, 0)
        expected_keys = [key for group in script.get_metric_groups() for key in group.label_of_key]
        metrics = json.loads(output.getvalue())["metrics"]
        self.assertEqual([metric["key"] for metric in metrics], expected_keys)
        for metric in metrics:
            with self.subTest(metric["key"]):
                self.assertIsNone(metric["value"])
                self.assertTrue(metric["reason_not_measured"])


if __name__ == "__main__":
    unittest.main()
