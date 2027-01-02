// slang-remastered-stage-attributes.cpp
#include "slang-remastered/front-end/checker/slang-remastered-stage-attributes.h"

#include "slang-remastered/front-end/checker/slang-remastered-checker-internal.h"
#include "slang-remastered/front-end/slang-remastered-diagnostics.h"

//
// # Reading the Attributes and the Rate of an Entry Point and of Its Parameters
//
// This file reads the attributes `[shader(...)]` and `[numthreads(...)]` of an entry
// point, and the attribute `[SystemValue(...)]` and the rate modifier `@Uniform` of a
// parameter of an entry point, from the syntax tree of the declaration.
//
// An attribute is a name and a list of argument terms. We compare the name with the
// three names that we know, and we read each argument from its token:
//
// - A string literal for the stage
// - An integer literal for each number of threads
// - A string literal for the name of a system value, and an integer literal for its
//   index
//
// We do not check an argument as a term. The core module declares no attribute yet, so
// nothing states which arguments an attribute takes, and the checker gives a string
// literal no type yet.
//
// The rate modifier `@Uniform` is a modifier of a declaration and no attribute, and
// `hasUniformRate` looks for it among the modifiers of a parameter.
//
// The reading of an attribute has three parts:
//
// - Finding the first attribute of each of the names, and reporting each further one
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
        const CSTAttribute* attribute = asAttributeWithName(tree, modifiers[i], name);
        if (!attribute)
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

/// Is `text`, the spelling inside a string literal, a name that we can read: is it not
/// empty, and does it have no escape?
///
/// An escape in the spelling would stand for another character than it shows, and
/// neither a stage nor a system value has a name that needs one, so we do not read a
/// literal with an escape. No stage and no system value has the empty name, and
/// `StageAttributes` and `SystemValueAttribute` hold the empty name to say that no name
/// was read, so we do not read the empty name either.
///
bool isReadableName(UnownedStringSlice text)
{
    if (text.getLength() == 0)
        return false;
    return text.indexOf('\\') == -1;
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
    UnownedStringSlice text;
    if (!tryGetSpellingInsideSoleStringLiteralArgument(tree, attribute, text))
        return false;
    if (!isReadableName(text))
        return false;
    outStageName = text;
    return true;
}

/// Try to read the integer literal that is the argument `argument`, as a number from
/// `minValue` to `INT32_MAX`.
///
/// Returns true, and sets `outValue`, when the argument is an integer literal without a
/// suffix whose value lies in that range. Returns false, and leaves `outValue` as it
/// is, in every other case.
///
bool tryReadInt32LiteralArgument(
    const SyntaxTree& tree,
    const CSTArgument* argument,
    uint64_t minValue,
    int32_t& outValue)
{
    const TokenIndex literal = getLiteralTokenOfArgument(tree, argument);
    if (literal == kNoToken)
        return false;
    const Token& token = tree.tokenList->tokens[literal];
    if (token.getKind() != LexemeKind::IntegerLiteral)
        return false;
    uint64_t value = 0;
    if (!parseIntegerLiteral(token.getSpelling(), value))
        return false;

    // The value has to lie in the range that the caller reads: it is no less than
    // `minValue`, and it fits the `int32_t` of the result.
    //
    if (value < minValue)
        return false;
    if (value > uint64_t(INT32_MAX))
        return false;
    outValue = int32_t(value);
    return true;
}

/// Try to read the arguments of `attribute`, an attribute `[numthreads(...)]`, as the
/// size of a thread group.
///
/// Returns true, and sets `outThreadGroupSize`, when the arguments are one to three
/// integer literals without a suffix, each with a value from 1 to `INT32_MAX`. The
/// literals state the number of threads along the axes of a thread group, in the order
/// of the axes, and a thread group has one thread along an axis that has no literal.
/// Returns false, and leaves `outThreadGroupSize` as it is, in every other case.
///
bool tryReadThreadGroupSize(
    const SyntaxTree& tree,
    const CSTAttribute* attribute,
    int32_t outThreadGroupSize[kThreadGroupAxisCount])
{
    if (!attribute->arguments)
        return false;

    // The attribute states a number of threads for the first axis at least, and for no
    // more axes than a thread group has.
    //
    const Index argumentCount = attribute->arguments->arguments.getCount();
    if (argumentCount < 1)
        return false;
    if (argumentCount > kThreadGroupAxisCount)
        return false;

    // A thread group has one thread along an axis for which the attribute states no
    // number.
    //
    int32_t threadGroupSize[kThreadGroupAxisCount] = {1, 1, 1};
    for (Index axis = 0; axis < argumentCount; axis++)
    {
        // A thread group has at least one thread along each axis, and the number of
        // them has to fit the `int32_t` in which `StageAttributes` holds it.
        //
        const CSTArgument* argument = attribute->arguments->arguments[axis];
        if (!tryReadInt32LiteralArgument(tree, argument, 1, threadGroupSize[axis]))
            return false;
    }

    // We set the result only now that we have read every argument, so that a failure
    // at a later argument leaves the result as it was.
    //
    for (Index axis = 0; axis < kThreadGroupAxisCount; axis++)
        outThreadGroupSize[axis] = threadGroupSize[axis];
    return true;
}

/// Try to read the arguments of `attribute`, an attribute `[SystemValue(...)]`, into
/// `outAttribute`.
///
/// Returns true, and sets the name and the index of `outAttribute`, when the arguments
/// are a string literal that is not empty and that has no escape, and after it at most
/// one integer literal without a suffix, with a value from 0 to `INT32_MAX`. Returns
/// false, and leaves `outAttribute` as it is, in every other case.
///
bool tryReadSystemValue(
    const SyntaxTree& tree,
    const CSTAttribute* attribute,
    SystemValueAttribute& outAttribute)
{
    if (!attribute->arguments)
        return false;

    // The attribute states the name of a system value, and after it at most the index
    // of that value.
    //
    const Index argumentCount = attribute->arguments->arguments.getCount();
    if (argumentCount < 1)
        return false;
    if (argumentCount > 2)
        return false;

    const CSTArgument* nameArgument = attribute->arguments->arguments[0];
    UnownedStringSlice name;
    if (!tryGetSpellingInsideStringLiteralArgument(tree, nameArgument, name))
        return false;
    if (!isReadableName(name))
        return false;

    int32_t index = 0;
    if (argumentCount == 2)
    {
        const CSTArgument* indexArgument = attribute->arguments->arguments[1];
        if (!tryReadInt32LiteralArgument(tree, indexArgument, 0, index))
            return false;
    }

    outAttribute.name = name;
    outAttribute.hasIndex = argumentCount == 2;
    outAttribute.index = index;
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
                "a 'numthreads' attribute whose arguments are not one to three integer "
                "literals without a suffix, each from 1 to 2147483647",
                sink);
        }
    }

    return attributes;
}

SystemValueAttribute readSystemValueAttribute(
    const DeclBinding* bindingOfParameter,
    DiagnosticSink* sink)
{
    SLANG_ASSERT(bindingOfParameter->content->contentClass == DeclContentClass::Param);
    const SyntaxTree& tree = *bindingOfParameter->tree;
    auto declaration = as<CSTDeclaration>(bindingOfParameter->syntaxNode);
    SLANG_ASSERT(declaration);

    SystemValueAttribute result;
    const CSTAttribute* attribute = findFirstAttributeAndReportFurtherOnes(
        tree,
        declaration,
        "SystemValue",
        "a second 'SystemValue' attribute on one parameter",
        sink);
    if (!attribute)
        return result;

    result.hasAttribute = true;
    result.rangeOfAttribute = getRangeOfNode(tree, attribute);
    if (!tryReadSystemValue(tree, attribute, result))
    {
        reportUnsupportedAttribute(
            tree,
            attribute,
            "a 'SystemValue' attribute whose arguments are not a string literal that is "
            "not empty and has no escape, and after it at most one integer literal "
            "without a suffix, from 0 to 2147483647",
            sink);
    }
    return result;
}

bool hasUniformRate(const DeclBinding* bindingOfParameter)
{
    SLANG_ASSERT(bindingOfParameter->content->contentClass == DeclContentClass::Param);
    const SyntaxTree& tree = *bindingOfParameter->tree;
    auto declaration = as<CSTDeclaration>(bindingOfParameter->syntaxNode);
    SLANG_ASSERT(declaration);

    const CSTList<CSTModifier> modifiers = declaration->modifiers;
    for (Index i = 0; i < modifiers.getCount(); i++)
    {
        // Only a rate modifier states a rate.
        //
        const CSTRateModifier* rateModifier = as<CSTRateModifier>(modifiers[i]);
        if (!rateModifier)
            continue;

        // The parser has reported a rate modifier that lacks its name, and such a
        // modifier states no rate.
        //
        if (rateModifier->name == kNoToken)
            continue;
        if (getSpellingOrEmpty(tree, rateModifier->name) == UnownedStringSlice("Uniform"))
            return true;
    }
    return false;
}

} // namespace SlangRemastered
