// slang-remastered-cst-dump.h
#pragma once

///
/// This file declares the dump of a concrete syntax tree: a rendering of a node, and of
/// everything beneath it, as text, for a person who is debugging the parser and for a
/// test that states the tree that it expects.
///

#include "slang-remastered/front-end/cst/slang-remastered-syntax-tree.h"

namespace SlangRemastered
{

/// What a dump of a node shows, and how it is laid out.
///
struct CSTDumpOptions
{
    /// Does the dump show every token that a node holds?
    ///
    /// Without this option the dump leaves out each token of a field whose tokens all
    /// have one spelling, as `CSTFieldInfo::hasOneSpelling` says, and the separators of
    /// a list of nodes. For a field that is not optional, the name of the class of the
    /// node already tells a reader that such a token is there. For an optional field,
    /// such as the `;` of a function declaration, the dump then does not show whether
    /// the node holds the token.
    ///
    bool shouldShowEveryToken = false;

    /// Does the dump put each field of a node on a line of its own?
    ///
    /// Without this option the dump of a node is one line.
    ///
    bool shouldBreakLines = false;
};

/// Append a dump of `node`, and of the nodes beneath it, to `builder`.
///
/// The dump of a node is the name of its class and then its fields, between parentheses,
/// as in `(NameTerm name:x)`. A node with the flag `IsMissing` is written as the name of
/// its class and the word `missing`, as in `(DoWhileClause missing)`. A field is written
/// as its name, a colon, and what it holds, with no space between them:
///
/// - A token is written as its spelling. A token that the node lacks is written as
///   `<missing>` when the field requires it, and the field is left out otherwise.
/// - A child is written as its own dump. A field that holds no child is left out.
/// - A list of nodes is written as the dumps of the nodes between square brackets, with
///   a space between two of them, and with each separator after its node when the dump
///   shows separators. An empty list is left out.
/// - A list of separated tokens is written as the spellings of its items and of its
///   separators, in the order of the source, with nothing between them, as in `a.b`.
///   An item that the source lacks is written as `<missing>`.
///
/// A dump does not show the flag `ContainsError`, and a separator that the source lacks
/// between two nodes or two items leaves no mark in it.
///
/// The spelling of a token is written as it is, so a character of a string literal, such
/// as a space or a parenthesis, can look like punctuation of the dump. A program cannot
/// read a dump back reliably for that reason.
///
/// With `CSTDumpOptions::shouldBreakLines`, each field begins a line, indented by two
/// spaces more than the node that it belongs to, and so does each node of a list, which
/// is indented by two spaces more than its field.
///
/// `node` must be a node of a tree whose token list is `tokenList`.
///
void dumpCSTNode(
    const CSTNode* node,
    const TokenList& tokenList,
    const CSTDumpOptions& options,
    StringBuilder& builder);

} // namespace SlangRemastered
