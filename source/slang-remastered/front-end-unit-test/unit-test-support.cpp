// unit-test-support.cpp
#include "slang-remastered/front-end-unit-test/unit-test-support.h"

#include "slang-remastered/front-end/cst/slang-remastered-cst-verifier.h"
#include "unit-test/slang-unit-test.h"

//
// This file implements the helpers of `unit-test-support.h`.
//
// `getDiagnosticIDs` reads the IDs from the text that a sink has written, because a
// sink keeps no list of the diagnostics that it has reported.
//
// `ParsedModule` runs the lexer and the parser as a compiler does: it lexes every
// source unit of a module first, and then parses the module as a whole, because the
// parser needs the token lists of all the source units of a module together.
//

using Slang::PathInfo;

namespace SlangRemasteredUnitTest
{

/// Is `byte` a decimal digit?
///
static bool isDigit(char byte)
{
    return byte >= '0' && byte <= '9';
}

String getDiagnosticIDs(const DiagnosticSink& sink)
{
    // A sink writes the ID of a diagnostic in one of two forms: as `[E10016]` for a
    // diagnostic with a diagnostic struct, whatever its severity, and as `error 10007:`
    // or `warning 10007:` for a diagnostic of a C++ catalog. We look for the text that
    // comes before the digits in each form.
    //
    static const char* const kTextsBeforeID[] = {"[E", "error ", "warning "};
    const UnownedStringSlice output = sink.outputBuffer.getUnownedSlice();
    StringBuilder builder;
    for (Index offset = 0; offset < output.getLength(); ++offset)
    {
        const UnownedStringSlice rest = output.tail(offset);
        for (const char* textBeforeID : kTextsBeforeID)
        {
            const UnownedStringSlice prefix(textBeforeID);
            if (!rest.startsWith(prefix))
                continue;

            Index digitCount = 0;
            const UnownedStringSlice afterPrefix = rest.tail(prefix.getLength());
            while (digitCount < afterPrefix.getLength() && isDigit(afterPrefix[digitCount]))
                ++digitCount;
            if (digitCount == 0)
                continue;

            if (builder.getLength() > 0)
                builder.appendChar(' ');
            builder.append(afterPrefix.head(digitCount));
        }
    }
    return builder.produceString();
}

void checkEqual(
    const String& actual,
    const char* expected,
    const char* what,
    const char* file,
    int line)
{
    if (actual == expected)
    {
        getTestReporter()->addResultWithLocation(true, what, file, line);
        return;
    }
    StringBuilder message;
    message << what << " is `" << actual << "`, and not `" << expected << "`";
    getTestReporter()->addResultWithLocation(false, message.getBuffer(), file, line);
}

/// The size, in bytes, of each block of the memory arena that holds the nodes of the
/// trees of a `ParsedModule`.
///
static const size_t kArenaBlockSize = 16 * 1024;

ParsedModule::ParsedModule(UnownedStringSlice text)
    : arena(kArenaBlockSize)
{
    const UnownedStringSlice texts[] = {text};
    parse(makeConstArrayView(texts));
}

ParsedModule::ParsedModule(ConstArrayView<UnownedStringSlice> texts)
    : arena(kArenaBlockSize)
{
    parse(texts);
}

String ParsedModule::findProblem() const
{
    for (const ParsedSourceUnit& sourceUnit : sourceUnits)
    {
        StringBuilder problem;
        if (!verifySyntaxTree(sourceUnit.tree, problem))
            return String("INVALID TREE: ") + problem.produceString();
    }
    return String();
}

void ParsedModule::parse(ConstArrayView<UnownedStringSlice> texts)
{
    sourceManager.initialize(nullptr, nullptr);
    sink.init(&sourceManager, nullptr);
    for (const UnownedStringSlice& text : texts)
    {
        SourceFile* sourceFile = sourceManager.createSourceFileWithString(
            PathInfo::makeFromString("test"),
            String(text));
        SourceView* sourceView = sourceManager.createSourceView(sourceFile, nullptr, SourceLoc());
        tokenLists.add(lexSourceUnit(makePlainSourceUnit(sourceView), pool, &sink));
    }

    // The trees refer to the token lists by their addresses, so we take the addresses
    // once the list of them has every token list.
    //
    List<const TokenList*> tokenListPointers;
    for (const TokenList& tokenList : tokenLists)
        tokenListPointers.add(&tokenList);
    sourceUnits = parseModule(
        makeConstArrayView(tokenListPointers.getBuffer(), tokenListPointers.getCount()),
        arena,
        &sink);
}

} // namespace SlangRemasteredUnitTest
