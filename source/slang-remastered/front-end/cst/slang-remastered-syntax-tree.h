// slang-remastered-syntax-tree.h
#pragma once

///
/// This file declares the concrete syntax tree of one source unit: the struct
/// `SyntaxTree`, the skipped ranges that a tree holds, the functions that read the
/// spelling of a token and the range of a token or of a node of a tree, the function
/// that finds the first token of a declaration after its modifiers, and the functions
/// that read an attribute by its name and by the literals of its arguments. `cst.md`
/// describes the tree, and defines the terms *skipped range* and *coverage*.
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

/// Get `modifier`, a modifier of a declaration of `tree`, as an attribute whose name is
/// the single part `name`, or null when the modifier is no such attribute.
///
/// The name of an attribute can have several parts, and an attribute with such a name
/// is no attribute with the name `name`.
///
inline const CSTAttribute* asAttributeWithName(
    const SyntaxTree& tree,
    const CSTModifier* modifier,
    const char* name)
{
    auto attribute = as<CSTAttribute>(modifier);
    if (!attribute || attribute->name.getCount() != 1)
        return nullptr;
    if (getSpellingOrEmpty(tree, attribute->name.getItem(0)) != UnownedStringSlice(name))
        return nullptr;
    return attribute;
}

/// Get the token of the literal that is the value of `argument`, or `kNoToken`.
///
/// The result is `kNoToken` unless `argument` is a positional argument whose value is a
/// literal term, and the lexer found nothing wrong with the literal.
///
inline TokenIndex getLiteralTokenOfArgument(const SyntaxTree& tree, const CSTArgument* argument)
{
    auto positionalArgument = as<CSTPositionalArgument>(argument);
    if (!positionalArgument)
        return kNoToken;
    auto literalTerm = as<CSTLiteralTerm>(positionalArgument->value);
    if (!literalTerm)
        return kNoToken;
    if (tree.tokenList->tokens[literalTerm->literal].isMalformed())
        return kNoToken;
    return literalTerm->literal;
}

/// Try to read `argument`, an argument of an attribute of `tree`, as a string literal.
///
/// Returns true, and sets `outSpelling` to the spelling of the literal between its two
/// quotation marks, when the argument is a string literal that the lexer found nothing
/// wrong with. Returns false, and leaves `outSpelling` as it is, in every other case.
///
/// `outSpelling` is a part of the source text, so an escape in it is not decoded.
///
inline bool tryGetSpellingInsideStringLiteralArgument(
    const SyntaxTree& tree,
    const CSTArgument* argument,
    UnownedStringSlice& outSpelling)
{
    const TokenIndex literal = getLiteralTokenOfArgument(tree, argument);
    if (literal == kNoToken)
        return false;
    const Token& token = tree.tokenList->tokens[literal];
    if (token.getKind() != LexemeKind::StringLiteral)
        return false;

    // Every string literal that is not malformed begins and ends with a quotation mark.
    //
    const UnownedStringSlice spelling = token.getSpelling();
    SLANG_ASSERT(spelling.getLength() >= 2);
    outSpelling = spelling.subString(1, spelling.getLength() - 2);
    return true;
}

/// Try to read the arguments of `attribute`, an attribute of `tree`, as one string
/// literal.
///
/// Returns true, and sets `outSpelling` as `tryGetSpellingInsideStringLiteralArgument`
/// does, when the attribute has exactly one argument and that function can read it.
/// Returns false, and leaves `outSpelling` as it is, in every other case.
///
inline bool tryGetSpellingInsideSoleStringLiteralArgument(
    const SyntaxTree& tree,
    const CSTAttribute* attribute,
    UnownedStringSlice& outSpelling)
{
    if (!attribute->arguments || attribute->arguments->arguments.getCount() != 1)
        return false;
    return tryGetSpellingInsideStringLiteralArgument(
        tree,
        attribute->arguments->arguments[0],
        outSpelling);
}

} // namespace SlangRemastered
