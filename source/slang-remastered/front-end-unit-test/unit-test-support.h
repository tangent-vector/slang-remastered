// unit-test-support.h
#pragma once

///
/// This file declares helpers for the unit tests of the front end:
///
/// - `getDiagnosticIDs`, which reads the diagnostics that a sink holds
/// - `checkEqual` and `SLANG_CHECK_RENDERING`, which report a comparison of two strings
///   as a result of the running test
/// - `ParsedModule`, which lexes and parses the text of a module
///

#include "slang-remastered/front-end/cst/slang-remastered-syntax-tree.h"
#include "slang-remastered/front-end/lexer/slang-remastered-lexer.h"
#include "slang-remastered/front-end/parser/slang-remastered-parser.h"
#include "slang-remastered/front-end/slang-remastered-diagnostics.h"

namespace SlangRemasteredUnitTest
{

using namespace SlangRemastered;

/// Get the diagnostic IDs of the diagnostics that `sink` holds, in the order in which
/// they were reported, with a space between two IDs.
///
String getDiagnosticIDs(const DiagnosticSink& sink);

/// Report whether `actual` is `expected`, as a result of the running test.
///
/// `what` says what was computed, for the message of a failure, and `file` and `line`
/// give the place of the check in the source of the test.
///
void checkEqual(
    const String& actual,
    const char* expected,
    const char* what,
    const char* file,
    int line);

/// Check that `function`, applied to the string literal `text`, returns `expected`.
///
/// `function` takes an `UnownedStringSlice` and returns a `String`. The text is the
/// whole of the literal, so it can hold NUL bytes.
///
#define SLANG_CHECK_RENDERING(function, text, expected)           \
    ::SlangRemasteredUnitTest::checkEqual(                        \
        function(::Slang::UnownedStringSlice::fromLiteral(text)), \
        expected,                                                 \
        #function "(" #text ")",                                  \
        __FILE__,                                                 \
        __LINE__)

/// A module that the parser has parsed, with everything that owns a part of the result.
///
/// The constructors fill every member, and nothing changes a member after that: the
/// trees refer to the token lists by their addresses, and to the nodes in the arena.
///
struct ParsedModule
{
    /// The source manager that holds the texts of the source units. The sink refers
    /// to it, so it is declared before the sink.
    ///
    SourceManager sourceManager;

    /// The sink that holds the diagnostics of the lexer and of the parser.
    ///
    DiagnosticSink sink;

    /// The pool that holds the tokens and the trivia of the token lists.
    ///
    TokenPool pool;

    /// The arena that holds the nodes of the trees.
    ///
    MemoryArena arena;

    /// The token list of each source unit.
    ///
    List<TokenList> tokenLists;

    /// What the parser made of each source unit, in the order of `tokenLists`.
    ///
    List<ParsedSourceUnit> sourceUnits;

    /// Lex and parse a module of one source unit, whose text is `text`.
    ///
    explicit ParsedModule(UnownedStringSlice text);

    /// Lex and parse a module with one source unit for each text of `texts`.
    ///
    explicit ParsedModule(ConstArrayView<UnownedStringSlice> texts);

    /// Get the tree of the first source unit.
    ///
    const SyntaxTree& getTree() const { return sourceUnits[0].tree; }

    /// Get the problem that `verifySyntaxTree` finds in the tree of the first source
    /// unit whose tree has one, with `INVALID TREE: ` before it. The result does not
    /// say which source unit that is. The result is an empty string when the tree of
    /// every source unit has the properties that `verifySyntaxTree` checks.
    ///
    String findProblem() const;

private:
    /// Lex and parse a module with one source unit for each text of `texts`, and fill
    /// the members with the result. Each constructor calls the function once, and
    /// nothing else calls it.
    ///
    void parse(ConstArrayView<UnownedStringSlice> texts);
};

} // namespace SlangRemasteredUnitTest
