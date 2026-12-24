// slang-remastered-parser.h
#pragma once

///
/// This file declares the parser of the remastered front end, which turns the token
/// lists of the source units of a module into concrete syntax trees. `parser.md`
/// describes the parser, and `../cst/cst.md` describes the trees.
///

#include "slang-remastered/front-end/cst/slang-remastered-syntax-tree.h"
#include "slang-remastered/front-end/parser/slang-remastered-syntax-declarations.h"
#include "slang-remastered/front-end/slang-remastered-imported-diagnostic-names.h"

namespace SlangRemastered
{

/// A record of one use of an identifier at a mixed position, and of what the parser
/// decided there: whether the identifier is a keyword.
///
/// A *mixed position* is a place where the grammar allows a keyword of some syntax class
/// and an ordinary name alike, such as the start of a statement. The parser decides
/// there from the source text of the module alone, and so without the names that the
/// module imports. An imported name could change such a decision, and no declaration of
/// the source text can, so the records hold what a client needs in order to check the
/// decisions against the imports.
///
struct MixedPositionUse
{
    /// The index of the identifier token.
    ///
    TokenIndex token;

    /// The syntax class that the parser looked for at the position. A syntax declaration
    /// of that class has the name of the identifier.
    ///
    SyntaxClass syntaxClass;

    /// Did the parser take the identifier as the keyword? It took the identifier as an
    /// ordinary name instead when the source text of the module declares the name in a
    /// scope around the position.
    ///
    bool wasTakenAsKeyword;
};

/// What the parser makes of one source unit.
///
struct ParsedSourceUnit
{
    /// The concrete syntax tree of the source unit.
    ///
    SyntaxTree tree;

    /// The record of each decision that the parser made at a mixed position about an
    /// identifier that has the name of a syntax declaration of the class that the parser
    /// looked for, in the order of the tokens.
    ///
    List<MixedPositionUse> mixedPositionUses;
};

/// Parse the source units of one module.
///
/// The chapter on syntactic structure of the specification, `spec/specification/parsing.md`,
/// defines the grammar. `tokenLists` holds the token list of each source unit of the
/// module, as `lexSourceUnit` returned it, and the result holds what the parser makes of
/// each, in the same order. The parser takes the source units of a module together
/// because a name that one of them declares at module scope is visible in the others,
/// where it can keep an identifier from being a keyword.
///
/// The function accepts every token list: it reports syntax errors to `sink`, which
/// must not be null, and goes on. It reports one diagnostic for what it takes to be
/// one error of the source, so an error that follows from an earlier one can have no
/// diagnostic of its own. The tree of a source unit covers its token list whatever the
/// tokens are, and `../cst/cst.md` says how a tree represents a syntax error.
///
/// The function reports a construct that is nested more deeply than it allows as a
/// syntax error, and does not parse the tokens of that construct. `parser.md` describes
/// the two limits.
///
/// The function allocates the nodes of the trees from `arena`. Each tree is valid for as
/// long as `arena` and as the token list that it was made from.
///
List<ParsedSourceUnit> parseModule(
    ConstArrayView<const TokenList*> tokenLists,
    MemoryArena& arena,
    DiagnosticSink* sink);

/// Parse a module that has `tokenList` as the token list of its one source unit.
///
/// The function is `parseModule` for a module of one source unit.
///
ParsedSourceUnit parseSourceUnit(
    const TokenList& tokenList,
    MemoryArena& arena,
    DiagnosticSink* sink);

} // namespace SlangRemastered
