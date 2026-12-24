// slang-remastered-syntax-tree.h
#pragma once

///
/// This file declares the concrete syntax tree of one source unit: the struct
/// `SyntaxTree`, and the skipped ranges that a tree holds. `cst.md` describes the tree,
/// and defines the terms *skipped range* and *coverage*.
///

#include "slang-remastered/front-end/cst/slang-remastered-cst-nodes.h"

namespace SlangRemastered
{

/// A run of consecutive tokens that no field of a node holds, because the parser found
/// no place for them in the grammar.
///
struct SkippedTokenRange
{
    /// The index of the first token of the range.
    ///
    TokenIndex firstToken;

    /// The index of the last token of the range, which is at least `firstToken`.
    ///
    TokenIndex lastToken;
};

/// The concrete syntax tree of one source unit.
///
/// The tree covers the token list of its source unit: each token of the list is held by
/// exactly one field of one node of the tree, or lies in exactly one skipped range.
///
/// A tree does not own its nodes or its tokens. It is valid only while the memory arena
/// that holds its nodes and the token list that `tokenList` points to both exist.
///
struct SyntaxTree
{
    /// The token list of the source unit, which the token indices of the tree refer to.
    ///
    const TokenList* tokenList = nullptr;

    /// The node of the source unit, which every other node of the tree is beneath.
    ///
    const CSTSourceUnit* root = nullptr;

    /// The skipped ranges of the tree, in ascending order of their tokens. No two ranges
    /// overlap, and no range directly follows another.
    ///
    List<SkippedTokenRange> skippedRanges;
};

} // namespace SlangRemastered
