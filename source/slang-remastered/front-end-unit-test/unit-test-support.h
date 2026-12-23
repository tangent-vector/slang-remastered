// unit-test-support.h
#pragma once

///
/// This file declares helpers that the unit tests of more than one part of the front end
/// use: one that reads the diagnostics that a sink holds, one that reports a comparison
/// of two strings as a result of the running test, and one that lexes and parses the
/// text of a module.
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

/// A module that the parser has parsed, with everything that owns a part of the result.
///
struct ParsedModule
{
    SourceManager sourceManager;
    DiagnosticSink sink;
    TokenPool pool;
    MemoryArena arena;

    /// The token list of each source unit. The trees refer to these lists, so the list
    /// of them does not change once the module is parsed.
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

    /// Get the problem that `verifySyntaxTree` finds in the tree of a source unit, with
    /// `INVALID TREE: ` before it, or an empty string when the tree of every source
    /// unit has the properties that `verifySyntaxTree` checks.
    ///
    String findProblem() const;

private:
    void parse(ConstArrayView<UnownedStringSlice> texts);
};

} // namespace SlangRemasteredUnitTest
