// slang-remastered-stage-attributes.cpp
#include "slang-remastered/front-end/checker/slang-remastered-stage-attributes.h"

#include "slang-remastered/front-end/checker/slang-remastered-checker-internal.h"
#include "slang-remastered/front-end/slang-remastered-diagnostics.h"

//
// # Reading the Stage Attributes of an Entry Point
//
// This file reads the attributes `[shader(...)]` and `[numthreads(...)]` of an entry
// point from the syntax tree of its declaration.
//
// An attribute is a name and a list of argument terms. We compare the name with the
// two names that we know, and we read each argument from its token: a string literal
// for the stage, and an integer literal for each number of threads. We do not check an
// argument as a term. The core module declares no attribute yet, so nothing states
// which arguments an attribute takes, and the checker gives a string literal no type
// yet.
//
// The work has three parts:
//
// - Finding the first attribute of each of the two names, and reporting each further one
// - Reading the arguments of each attribute that we found, in a function that reports
//   nothing
// - Reporting an attribute whose arguments that function could not read
//

namespace SlangRemastered
{

namespace
{

/// Report `attribute` as `construct`, which names the attribute as something that the
/// compiler does not support, and which completes the sentence "the compiler does not
/// support ... yet".
///
void reportUnsupportedAttribute(
    const SyntaxTree& tree,
    const CSTAttribute* attribute,
    const char* construct,
    DiagnosticSink* sink)
{
    sink->diagnose(Diagnostics::NotSupportedYet{
        .construct = construct,
        .location = getRangeOfNode(tree, attribute)});
}

/// Get the first attribute of `declaration` whose name is the single part `name`, or
/// null when the declaration has no such attribute.
///
/// Reports each further attribute of that name as `constructOfFurtherAttribute`, in
/// the way of `reportUnsupportedAttribute`.
///
const CSTAttribute* findFirstAttributeAndReportFurtherOnes(
    const SyntaxTree& tree,
    const CSTDeclaration* declaration,
    const char* name,
    const char* constructOfFurtherAttribute,
    DiagnosticSink* sink)
{
    const CSTAttribute* firstAttribute = nullptr;
    const CSTList<CSTModifier> modifiers = declaration->modifiers;
    for (Index i = 0; i < modifiers.getCount(); i++)
    {
        // The name of an attribute can have several parts, and we look for a name of
        // one part.
        //
        auto attribute = as<CSTAttribute>(modifiers[i]);
        if (!attribute || attribute->name.getCount() != 1)
            continue;
        if (getSpellingOrEmpty(tree, attribute->name.getItem(0)) != UnownedStringSlice(name))
            continue;

        if (!firstAttribute)
        {
            firstAttribute = attribute;
            continue;
        }
        reportUnsupportedAttribute(tree, attribute, constructOfFurtherAttribute, sink);
    }
    return firstAttribute;
}

/// Get the token of the literal that is the value of `argument`, or `kNoToken`.
///
/// The result is `kNoToken` unless `argument` is a positional argument whose value is a
/// literal term, and the lexer found nothing wrong with the literal.
///
TokenIndex getLiteralTokenOfArgument(const SyntaxTree& tree, const CSTArgument* argument)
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

/// Try to read the arguments of `attribute`, an attribute `[shader(...)]`, as the name
/// of a stage.
///
/// Returns true, and sets `outStageName` to the text of the literal, when the arguments
/// are one string literal that is not empty and that has no escape. Returns false, and
/// leaves `outStageName` as it is, in every other case.
///
bool tryReadStageName(
    const SyntaxTree& tree,
    const CSTAttribute* attribute,
    UnownedStringSlice& outStageName)
{
    if (!attribute->arguments || attribute->arguments->arguments.getCount() != 1)
        return false;
    const TokenIndex literal = getLiteralTokenOfArgument(tree, attribute->arguments->arguments[0]);
    if (literal == kNoToken)
        return false;
    const Token& token = tree.tokenList->tokens[literal];
    if (token.getKind() != LexemeKind::StringLiteral)
        return false;

    // The text of the literal is its spelling without the two quotation marks, which
    // every string literal that is not malformed has.
    //
    const UnownedStringSlice spelling = token.getSpelling();
    SLANG_ASSERT(spelling.getLength() >= 2);
    const UnownedStringSlice text = spelling.subString(1, spelling.getLength() - 2);

    // An escape in the spelling would stand for another character than it shows, and no
    // stage has a name that needs one, so we do not read a literal with an escape. No
    // stage has the empty name either, and `StageAttributes::stageName` is empty for an
    // entry point that states no stage.
    //
    if (text.getLength() == 0 || text.indexOf('\\') != -1)
        return false;
    outStageName = text;
    return true;
}

/// Try to read the arguments of `attribute`, an attribute `[numthreads(...)]`, as the
/// size of a thread group.
///
/// Returns true, and sets `outThreadGroupSize` to the values of the literals, when the
/// arguments are one integer literal without a suffix for each axis of a thread group,
/// each with a value from 1 to `INT32_MAX`. Returns false, and leaves
/// `outThreadGroupSize` as it is, in every other case.
///
bool tryReadThreadGroupSize(
    const SyntaxTree& tree,
    const CSTAttribute* attribute,
    int32_t outThreadGroupSize[kThreadGroupAxisCount])
{
    if (!attribute->arguments)
        return false;
    if (attribute->arguments->arguments.getCount() != kThreadGroupAxisCount)
        return false;

    int32_t threadGroupSize[kThreadGroupAxisCount];
    for (Index axis = 0; axis < kThreadGroupAxisCount; axis++)
    {
        const TokenIndex literal =
            getLiteralTokenOfArgument(tree, attribute->arguments->arguments[axis]);
        if (literal == kNoToken)
            return false;
        const Token& token = tree.tokenList->tokens[literal];
        if (token.getKind() != LexemeKind::IntegerLiteral)
            return false;
        uint64_t value = 0;
        if (!parseIntegerLiteral(token.getSpelling(), value))
            return false;

        // A thread group has at least one thread along each axis, and the number of
        // them has to fit the `int32_t` in which `StageAttributes` holds it.
        //
        if (value == 0 || value > uint64_t(INT32_MAX))
            return false;
        threadGroupSize[axis] = int32_t(value);
    }

    // We set the result only now that we have read every argument, so that a failure
    // at a later argument leaves the result as it was.
    //
    for (Index axis = 0; axis < kThreadGroupAxisCount; axis++)
        outThreadGroupSize[axis] = threadGroupSize[axis];
    return true;
}

} // namespace

StageAttributes readStageAttributes(const DeclBinding* bindingOfEntryPoint, DiagnosticSink* sink)
{
    SLANG_ASSERT(getLeafContent(bindingOfEntryPoint)->contentClass == DeclContentClass::EntryPoint);
    const SyntaxTree& tree = *bindingOfEntryPoint->tree;
    auto declaration = as<CSTDeclaration>(bindingOfEntryPoint->syntaxNode);
    SLANG_ASSERT(declaration);

    StageAttributes attributes;

    const CSTAttribute* shaderAttribute = findFirstAttributeAndReportFurtherOnes(
        tree,
        declaration,
        "shader",
        "a second 'shader' attribute on one entry point",
        sink);
    if (shaderAttribute)
    {
        attributes.hasShaderAttribute = true;
        attributes.rangeOfShaderAttribute = getRangeOfNode(tree, shaderAttribute);
        if (!tryReadStageName(tree, shaderAttribute, attributes.stageName))
        {
            reportUnsupportedAttribute(
                tree,
                shaderAttribute,
                "a 'shader' attribute whose arguments are not one string literal that is "
                "not empty and has no escape",
                sink);
        }
    }

    const CSTAttribute* numThreadsAttribute = findFirstAttributeAndReportFurtherOnes(
        tree,
        declaration,
        "numthreads",
        "a second 'numthreads' attribute on one entry point",
        sink);
    if (numThreadsAttribute)
    {
        attributes.hasThreadGroupSize =
            tryReadThreadGroupSize(tree, numThreadsAttribute, attributes.threadGroupSize);
        if (!attributes.hasThreadGroupSize)
        {
            reportUnsupportedAttribute(
                tree,
                numThreadsAttribute,
                "a 'numthreads' attribute whose arguments are not three integer literals "
                "without a suffix, each from 1 to 2147483647",
                sink);
        }
    }

    return attributes;
}

} // namespace SlangRemastered
