// unit-test-lexeme-kinds.cpp

//
// This file tests the declarations of `slang-remastered-lexeme-kinds.h`:
// `LexemeKindRange::contains`, the ranges and the descriptions that the build generates
// from the schema `../front-end/lexer/slang-remastered-lexeme-defs.lua`, and the
// assertions with which the declarations reject arguments outside their contracts. The
// tests name kinds and classes of the schema and repeat its descriptions, so a change
// that alters one of those in the schema alters this file as well.
//

#include "core/slang-exception.h"
#include "slang-remastered/front-end/lexer/slang-remastered-lexeme-kinds.h"
#include "unit-test/slang-unit-test.h"

#include <string.h>

using SlangRemastered::getLexemeKindDescription;
using SlangRemastered::LexemeKind;
using SlangRemastered::LexemeKindRange;
namespace LexemeClasses = SlangRemastered::LexemeClasses;

// The test `lexemeKindRangeContainsItsKindsAndNoOthers` checks `LexemeKindRange::contains`
// on ranges that it creates itself, so that its checks of the two ends of a range do not
// depend on the ranges that the build generates. Each of its two ranges contains one kind.
// Whichever of the two kinds has the lower value, one of the ranges excludes a kind whose
// value is below the value of its first kind, and the other excludes a kind whose value
// is above the value of its last kind. The checks of `LexemeKind::Count` test the promise
// of `contains` that no range contains that value, which is not a kind.
//
SLANG_UNIT_TEST(lexemeKindRangeContainsItsKindsAndNoOthers, NoRenderApi)
{
    const LexemeKindRange lineBreakAlone{LexemeKind::LineBreak, 1};
    SLANG_CHECK(lineBreakAlone.contains(LexemeKind::LineBreak));
    SLANG_CHECK(!lineBreakAlone.contains(LexemeKind::HorizontalSpace));
    SLANG_CHECK(!lineBreakAlone.contains(LexemeKind::Count));

    const LexemeKindRange horizontalSpaceAlone{LexemeKind::HorizontalSpace, 1};
    SLANG_CHECK(horizontalSpaceAlone.contains(LexemeKind::HorizontalSpace));
    SLANG_CHECK(!horizontalSpaceAlone.contains(LexemeKind::LineBreak));
    SLANG_CHECK(!horizontalSpaceAlone.contains(LexemeKind::Count));
}

// The test `generatedLexemeClassesContainTheirKinds` checks the ranges that the build
// generates for the classes `Whitespace`, `Comment` and `Trivia`. `Whitespace` contains
// the kinds `HorizontalSpace` and `LineBreak`, `Comment` contains the kinds `LineComment`
// and `DocLineComment`, and neither contains a kind of the other. `Trivia` contains all
// four kinds, which the schema defines inside it. `Punctuation` contains the kind
// `Underscore`, and `Token` contains that kind and the kind `Identifier`. `Trivia` and
// `Token` contain no kind of each other. No generated range contains `LexemeKind::Count`.
//
SLANG_UNIT_TEST(generatedLexemeClassesContainTheirKinds, NoRenderApi)
{
    SLANG_CHECK(LexemeClasses::kWhitespace.contains(LexemeKind::HorizontalSpace));
    SLANG_CHECK(LexemeClasses::kWhitespace.contains(LexemeKind::LineBreak));
    SLANG_CHECK(!LexemeClasses::kWhitespace.contains(LexemeKind::LineComment));
    SLANG_CHECK(!LexemeClasses::kWhitespace.contains(LexemeKind::DocLineComment));
    SLANG_CHECK(!LexemeClasses::kWhitespace.contains(LexemeKind::Count));

    SLANG_CHECK(LexemeClasses::kComment.contains(LexemeKind::LineComment));
    SLANG_CHECK(LexemeClasses::kComment.contains(LexemeKind::DocLineComment));
    SLANG_CHECK(!LexemeClasses::kComment.contains(LexemeKind::HorizontalSpace));
    SLANG_CHECK(!LexemeClasses::kComment.contains(LexemeKind::LineBreak));
    SLANG_CHECK(!LexemeClasses::kComment.contains(LexemeKind::Count));

    SLANG_CHECK(LexemeClasses::kTrivia.contains(LexemeKind::HorizontalSpace));
    SLANG_CHECK(LexemeClasses::kTrivia.contains(LexemeKind::LineBreak));
    SLANG_CHECK(LexemeClasses::kTrivia.contains(LexemeKind::LineComment));
    SLANG_CHECK(LexemeClasses::kTrivia.contains(LexemeKind::DocLineComment));
    SLANG_CHECK(!LexemeClasses::kTrivia.contains(LexemeKind::Identifier));
    SLANG_CHECK(!LexemeClasses::kTrivia.contains(LexemeKind::Underscore));
    SLANG_CHECK(!LexemeClasses::kTrivia.contains(LexemeKind::Count));

    SLANG_CHECK(LexemeClasses::kPunctuation.contains(LexemeKind::Underscore));
    SLANG_CHECK(!LexemeClasses::kPunctuation.contains(LexemeKind::Identifier));
    SLANG_CHECK(!LexemeClasses::kPunctuation.contains(LexemeKind::Count));

    SLANG_CHECK(LexemeClasses::kToken.contains(LexemeKind::Identifier));
    SLANG_CHECK(LexemeClasses::kToken.contains(LexemeKind::Underscore));
    SLANG_CHECK(!LexemeClasses::kToken.contains(LexemeKind::HorizontalSpace));
    SLANG_CHECK(!LexemeClasses::kToken.contains(LexemeKind::DocLineComment));
    SLANG_CHECK(!LexemeClasses::kToken.contains(LexemeKind::Count));
}

// The test `lexemeKindsHaveTheirDescriptions` checks that the descriptions of the kinds
// `HorizontalSpace`, `LineBreak`, `LineComment`, `DocLineComment`, `Identifier` and
// `Underscore` are the descriptions that the schema gives those kinds.
//
SLANG_UNIT_TEST(lexemeKindsHaveTheirDescriptions, NoRenderApi)
{
    SLANG_CHECK(
        strcmp(getLexemeKindDescription(LexemeKind::HorizontalSpace), "horizontal whitespace") ==
        0);
    SLANG_CHECK(strcmp(getLexemeKindDescription(LexemeKind::LineBreak), "line break") == 0);
    SLANG_CHECK(strcmp(getLexemeKindDescription(LexemeKind::LineComment), "line comment") == 0);
    SLANG_CHECK(
        strcmp(
            getLexemeKindDescription(LexemeKind::DocLineComment),
            "documentation line comment") == 0);
    SLANG_CHECK(strcmp(getLexemeKindDescription(LexemeKind::Identifier), "identifier") == 0);
    SLANG_CHECK(strcmp(getLexemeKindDescription(LexemeKind::Underscore), "'_'") == 0);
}

/// Report whether the given call fails a release assertion.
///
/// A release assertion that fails throws an exception whose type derives from
/// `Slang::Exception`, unless the environment variable `SLANG_ASSERT` selects another
/// behavior. The function takes every such exception for a failed assertion.
///
template<typename Call>
static bool doesCallFailReleaseAssertion(const Call& call)
{
    try
    {
        call();
    }
    catch (const Slang::Exception&)
    {
        return true;
    }
    return false;
}

// The test `lexemeKindDeclarationsRejectArgumentsOutsideTheirContracts` checks the
// assertions of the constructor of `LexemeKindRange` and of `getLexemeKindDescription`.
// One assertion alone rejects each of its three calls of the constructor, in the order of
// the assertions. The first call passes a value above `LexemeKind::Count`, and not
// `Count` itself, because the third assertion would reject `Count` as well. The third
// call asks for one kind more than there are from `LineBreak` on.
//
SLANG_UNIT_TEST(lexemeKindDeclarationsRejectArgumentsOutsideTheirContracts, NoRenderApi)
{
    const LexemeKind valueAboveCount = LexemeKind(uint32_t(LexemeKind::Count) + 1);
    const uint32_t kindCountFromLineBreak =
        uint32_t(LexemeKind::Count) - uint32_t(LexemeKind::LineBreak);
    SLANG_CHECK(doesCallFailReleaseAssertion([=] { LexemeKindRange(valueAboveCount, 1); }));
    SLANG_CHECK(doesCallFailReleaseAssertion([] { LexemeKindRange(LexemeKind::LineBreak, 0); }));
    SLANG_CHECK(doesCallFailReleaseAssertion(
        [=] { LexemeKindRange(LexemeKind::LineBreak, kindCountFromLineBreak + 1); }));

    SLANG_CHECK(doesCallFailReleaseAssertion([] { getLexemeKindDescription(LexemeKind::Count); }));
}
