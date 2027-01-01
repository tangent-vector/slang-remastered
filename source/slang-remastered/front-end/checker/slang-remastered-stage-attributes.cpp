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
// two names that we know, and we read each argument as a literal token: a string
// literal for the stage, and an integer literal for each number of threads. We do not
// check an argument as a term, because the checker could give the term a type only if
// the attribute had a declaration that states the types of its parameters, and the
// core module declares no attribute yet.
//

namespace SlangRemastered
{

namespace
{

/// Get the literal token of `argument` when the argument is a literal term and the
/// lexer found nothing wrong with the literal, and `kNoToken` otherwise.
///
TokenIndex getLiteralTokenOfArgument(const SyntaxTree& tree, const CSTArgument* argument)
{
    auto positionalArgument = as<CSTPositionalArgument>(argument);
    if (!positionalArgument)
        return kNoToken;
    auto literalTerm = as<CSTLiteralTerm>(positionalArgument->value);
    if (!literalTerm || literalTerm->literal == kNoToken)
        return kNoToken;
    if (tree.tokenList->tokens[literalTerm->literal].isMalformed())
        return kNoToken;
    return literalTerm->literal;
}

/// Report that the front end cannot read the attribute `attribute`, because of
/// `problem`, which completes the sentence "the compiler does not support ... yet".
///
void reportUnreadableAttribute(
    const SyntaxTree& tree,
    const CSTAttribute* attribute,
    const char* problem,
    DiagnosticSink* sink)
{
    sink->diagnose(Diagnostics::NotSupportedYet{
        .construct = problem,
        .location = getRangeOfNode(tree, attribute)});
}

/// Read the attribute `[shader(...)]` of an entry point into `attributes`.
///
void readShaderAttribute(
    const SyntaxTree& tree,
    const CSTAttribute* attribute,
    StageAttributes& attributes,
    DiagnosticSink* sink)
{
    if (attributes.stageName.getLength() != 0)
    {
        reportUnreadableAttribute(tree, attribute, "a second 'shader' attribute", sink);
        return;
    }

    // The attribute takes one argument, the name of the stage as a string literal.
    //
    const char* problem =
        "a 'shader' attribute whose arguments are not one string literal without an escape";
    if (!attribute->arguments || attribute->arguments->arguments.getCount() != 1)
    {
        reportUnreadableAttribute(tree, attribute, problem, sink);
        return;
    }
    const TokenIndex literal = getLiteralTokenOfArgument(tree, attribute->arguments->arguments[0]);
    if (literal == kNoToken)
    {
        reportUnreadableAttribute(tree, attribute, problem, sink);
        return;
    }
    const Token& token = tree.tokenList->tokens[literal];
    const UnownedStringSlice spelling = token.getSpelling();
    if (token.getKind() != LexemeKind::StringLiteral || spelling.getLength() < 2)
    {
        reportUnreadableAttribute(tree, attribute, problem, sink);
        return;
    }

    // The text of the literal is its spelling without the two quotation marks. An
    // escape in the spelling would stand for another character than it shows, and no
    // stage has a name that needs one, so we report a literal with an escape.
    //
    const UnownedStringSlice text = spelling.subString(1, spelling.getLength() - 2);
    if (text.getLength() == 0 || text.indexOf('\\') != -1)
    {
        reportUnreadableAttribute(tree, attribute, problem, sink);
        return;
    }
    attributes.stageName = text;
    attributes.rangeOfStageAttribute = getRangeOfNode(tree, attribute);
}

/// Read the attribute `[numthreads(...)]` of an entry point into `attributes`.
///
void readNumThreadsAttribute(
    const SyntaxTree& tree,
    const CSTAttribute* attribute,
    StageAttributes& attributes,
    DiagnosticSink* sink)
{
    if (attributes.hasThreadGroupSize)
    {
        reportUnreadableAttribute(tree, attribute, "a second 'numthreads' attribute", sink);
        return;
    }

    // The attribute takes three arguments, one for each axis of a thread group, and
    // each is an integer literal of at least 1.
    //
    const char* problem =
        "a 'numthreads' attribute whose arguments are not three positive integer literals";
    const Index axisCount = SLANG_COUNT_OF(attributes.threadGroupSize);
    if (!attribute->arguments || attribute->arguments->arguments.getCount() != axisCount)
    {
        reportUnreadableAttribute(tree, attribute, problem, sink);
        return;
    }
    int32_t threadGroupSize[SLANG_COUNT_OF(attributes.threadGroupSize)];
    for (Index axis = 0; axis < axisCount; axis++)
    {
        const TokenIndex literal =
            getLiteralTokenOfArgument(tree, attribute->arguments->arguments[axis]);
        if (literal == kNoToken)
        {
            reportUnreadableAttribute(tree, attribute, problem, sink);
            return;
        }
        const Token& token = tree.tokenList->tokens[literal];
        uint64_t value = 0;
        if (token.getKind() != LexemeKind::IntegerLiteral ||
            !parseIntegerLiteral(token.getSpelling(), value))
        {
            reportUnreadableAttribute(tree, attribute, problem, sink);
            return;
        }
        // A number of threads must fit the type `Int` of the IR decoration that holds it.
        //
        if (value == 0 || value > uint64_t(INT32_MAX))
        {
            reportUnreadableAttribute(tree, attribute, problem, sink);
            return;
        }
        threadGroupSize[axis] = int32_t(value);
    }
    for (Index axis = 0; axis < axisCount; axis++)
        attributes.threadGroupSize[axis] = threadGroupSize[axis];
    attributes.hasThreadGroupSize = true;
}

} // namespace

StageAttributes readStageAttributes(const DeclBinding* entryPoint, DiagnosticSink* sink)
{
    SLANG_ASSERT(getLeafContent(entryPoint)->contentClass == DeclContentClass::EntryPoint);
    const SyntaxTree& tree = *entryPoint->tree;
    auto declaration = as<CSTDeclaration>(entryPoint->syntaxNode);
    SLANG_ASSERT(declaration);

    StageAttributes attributes;
    const CSTList<CSTModifier> modifiers = declaration->modifiers;
    for (Index i = 0; i < modifiers.getCount(); i++)
    {
        // The name of an attribute can have several parts, and each of the two
        // attributes that we read has a name of one part.
        //
        auto attribute = as<CSTAttribute>(modifiers[i]);
        if (!attribute || attribute->name.getCount() != 1)
            continue;
        const UnownedStringSlice name = getSpellingOrEmpty(tree, attribute->name.getItem(0));
        if (name == "shader")
            readShaderAttribute(tree, attribute, attributes, sink);
        else if (name == "numthreads")
            readNumThreadsAttribute(tree, attribute, attributes, sink);
    }
    return attributes;
}

} // namespace SlangRemastered
