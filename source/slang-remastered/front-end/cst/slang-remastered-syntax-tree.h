// slang-remastered-syntax-tree.h
#pragma once

///
/// This file declares the concrete syntax tree of one source unit: the struct
/// `SyntaxTree`, the skipped ranges that a tree holds, the functions that read the
/// spelling of a token and the range of a token or of a node of a tree, and the function that
/// finds the first token of a declaration after its modifiers. `cst.md` describes the
/// tree, and defines the terms *skipped range* and *coverage*.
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

/// Get the spelling of the token with the index `tokenIndex` in the token list of
/// `tree`.
///
/// Returns an empty spelling when `tokenIndex` is `kNoToken`.
///
inline UnownedStringSlice getSpellingOrEmpty(const SyntaxTree& tree, TokenIndex tokenIndex)
{
    if (tokenIndex == kNoToken)
        return UnownedStringSlice();
    return tree.tokenList->tokens[tokenIndex].getSpelling();
}

/// Get the range of the source text that the token with the index `tokenIndex` in the
/// token list of `tree` takes up.
///
/// `tokenIndex` must not be `kNoToken`.
///
inline SourceRange getRangeOfToken(const SyntaxTree& tree, TokenIndex tokenIndex)
{
    SLANG_ASSERT(tokenIndex != kNoToken);
    return tree.tokenList->tokens[tokenIndex].getRange();
}

/// Get the range of the source text from the first token of `node`, a node of `tree`,
/// through its last token.
///
/// `node` must not be empty.
///
inline SourceRange getRangeOfNode(const SyntaxTree& tree, const CSTNode* node)
{
    SLANG_ASSERT(!node->isEmpty());
    return SourceRange(
        getRangeOfToken(tree, node->firstToken).begin,
        getRangeOfToken(tree, node->lastToken).end);
}

/// Get the index of the first token of `declaration` that is not a token of one of its
/// modifiers, which is the keyword of the declaration when the declaration has one.
///
inline TokenIndex getFirstTokenAfterModifiers(const CSTDeclaration* declaration)
{
    // The modifiers of a declaration are its first tokens, and each modifier has at
    // least one token.
    //
    const Index modifierCount = declaration->modifiers.getCount();
    if (modifierCount == 0)
        return declaration->firstToken;
    return declaration->modifiers[modifierCount - 1]->lastToken + 1;
}

} // namespace SlangRemastered
