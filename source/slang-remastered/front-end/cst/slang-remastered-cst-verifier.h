// slang-remastered-cst-verifier.h
#pragma once

///
/// This file declares the verifier of a concrete syntax tree, which checks the
/// properties that every tree has, whatever source text the parser made it from. A test
/// runs the verifier on the trees of many source files, so that a defect of the parser
/// that breaks one of the properties shows as a failure with a description.
///

#include "slang-remastered/front-end/cst/slang-remastered-syntax-tree.h"

namespace SlangRemastered
{

/// Check that `tree` has the properties that `cst.md` states for every tree.
///
/// The function checks the following:
///
/// - **Coverage.** A walk of the tree that visits the fields of each node in their order
///   meets the tokens of the token list in ascending order, and the tokens that it does
///   not meet are exactly the tokens of the skipped ranges.
/// - **Fields.** Each token is of a lexeme kind that its field accepts, and has a
///   spelling that its field accepts when the field holds a keyword. Each child is a
///   node of a concrete class that the class of its field contains. A field that
///   requires a token holds one unless its node has the flag `ContainsError`, and a
///   field that requires a child holds one unless its node has the flag `IsMissing`.
/// - **Ranges.** The tokens of a node, and of the nodes beneath it, lie between its
///   first and its last token.
/// - **Flags.** A node has the flag `ContainsError` when a node beneath it has that
///   flag. A node with the flag `IsMissing` has the flag `ContainsError`, no tokens, and
///   only empty fields.
///
/// Returns `true` when the tree has every property. Otherwise the function appends a
/// description of the first property that it found broken to `outProblem`, and returns
/// `false`.
///
/// `tree.tokenList` and `tree.root` must not be null.
///
bool verifySyntaxTree(const SyntaxTree& tree, StringBuilder& outProblem);

} // namespace SlangRemastered
