// slang-remastered-cst-verifier.h
#pragma once

///
/// This file declares the verifier of a concrete syntax tree, which checks the
/// properties that every tree has, whatever source text the parser made it from, and
/// describes the first of them that a tree lacks.
///

#include "slang-remastered/front-end/cst/slang-remastered-syntax-tree.h"

namespace SlangRemastered
{

/// Check that `tree` has the properties that every tree has. `cst.md` describes them.
///
/// The function checks the following, and nothing that would need it to parse the
/// tokens again, such as whether a term is the term that its tokens spell:
///
/// - **Coverage.** A walk of the tree that visits the fields of each node in their order
///   meets the tokens of the token list in ascending order, and the tokens that it does
///   not meet are exactly the tokens of the skipped ranges. The skipped ranges are as
///   `SyntaxTree::skippedRanges` documents them.
/// - **Fields.** Each token is of a lexeme kind that its field accepts, and has a
///   spelling that its field accepts when the field holds a keyword. Each child is a
///   node of a concrete class that is the class of its field or that the class of its
///   field contains, and a missing node is of the class of its field. A field that
///   requires a token holds one unless its node has the flag `ContainsError`, and a
///   field that requires a child holds one unless its node has the flag `IsMissing`. A
///   list that the schema marks as non-empty holds a node, and a node holds exactly one
///   of two fields that the schema gives as alternatives, unless the node has the flag
///   `ContainsError`. A separator of a list is of the lexeme kind that the field gives,
///   and a list lacks a separator between two of its entries only when its node has the
///   flag `ContainsError`.
/// - **Ranges.** The root holds every token of the list. The tokens of each other node
///   lie among the tokens of the node above it, and the tokens of two nodes that one
///   field or two fields of a node hold do not overlap. Each token from the first to
///   the last token of a node is held by a field of the node or of a node beneath it,
///   or is a skipped token.
/// - **Flags.** A node has the flag `ContainsError` when a node beneath it has that
///   flag, and when one of its tokens is a skipped token. A node with the flag
///   `IsMissing` has the flag `ContainsError`, no tokens, and only empty fields.
///
/// Returns `true` when the tree has every property. Otherwise the function appends a
/// description of the first property that it found broken to `outProblem`, and returns
/// `false`.
///
/// `tree.tokenList` and `tree.root` must not be null.
///
bool verifySyntaxTree(const SyntaxTree& tree, StringBuilder& outProblem);

} // namespace SlangRemastered
