// unit-test-lexeme-kinds.cpp

//
// This file tests the declarations of `slang-remastered-lexeme-kinds.h`: the test of
// whether a lexeme class holds a lexeme kind, and the classes and the descriptions that
// the build generates from the schema `lexeme-defs.lua`.
//

#include "slang-remastered/front-end/lexer/slang-remastered-lexeme-kinds.h"
#include "unit-test/slang-unit-test.h"

#include <string.h>

using SlangRemastered::getLexemeKindDescription;
using SlangRemastered::LexemeClass;
using SlangRemastered::LexemeKind;
namespace LexemeClasses = SlangRemastered::LexemeClasses;

// The test `lexemeClassHoldsTheKindsOfItsRange` checks `LexemeClass::contains` on classes
// that it builds itself, each of which holds one kind. Whichever of the two kinds the
// schema defines first, one of the two classes excludes a kind whose value is below the
// value of its first kind, and the other excludes a kind whose value is above the value
// of its last kind.
//
SLANG_UNIT_TEST(lexemeClassHoldsTheKindsOfItsRange, NoRenderApi)
{
    const LexemeClass lineBreakAlone{LexemeKind::LineBreak, 1};
    SLANG_CHECK(lineBreakAlone.contains(LexemeKind::LineBreak));
    SLANG_CHECK(!lineBreakAlone.contains(LexemeKind::HorizontalSpace));

    const LexemeClass horizontalSpaceAlone{LexemeKind::HorizontalSpace, 1};
    SLANG_CHECK(horizontalSpaceAlone.contains(LexemeKind::HorizontalSpace));
    SLANG_CHECK(!horizontalSpaceAlone.contains(LexemeKind::LineBreak));
}

// The test `generatedLexemeClassesHoldTheirKinds` checks that each class that the build
// generates holds the kinds that the schema defines inside the class, and no kind that
// the schema defines outside the class.
//
SLANG_UNIT_TEST(generatedLexemeClassesHoldTheirKinds, NoRenderApi)
{
    SLANG_CHECK(LexemeClasses::kWhitespace.contains(LexemeKind::HorizontalSpace));
    SLANG_CHECK(LexemeClasses::kWhitespace.contains(LexemeKind::LineBreak));
    SLANG_CHECK(!LexemeClasses::kWhitespace.contains(LexemeKind::LineComment));
    SLANG_CHECK(!LexemeClasses::kWhitespace.contains(LexemeKind::DocLineComment));

    SLANG_CHECK(LexemeClasses::kComment.contains(LexemeKind::LineComment));
    SLANG_CHECK(LexemeClasses::kComment.contains(LexemeKind::DocLineComment));
    SLANG_CHECK(!LexemeClasses::kComment.contains(LexemeKind::HorizontalSpace));
    SLANG_CHECK(!LexemeClasses::kComment.contains(LexemeKind::LineBreak));

    SLANG_CHECK(LexemeClasses::kTrivia.contains(LexemeKind::HorizontalSpace));
    SLANG_CHECK(LexemeClasses::kTrivia.contains(LexemeKind::LineBreak));
    SLANG_CHECK(LexemeClasses::kTrivia.contains(LexemeKind::LineComment));
    SLANG_CHECK(LexemeClasses::kTrivia.contains(LexemeKind::DocLineComment));
    SLANG_CHECK(!LexemeClasses::kTrivia.contains(LexemeKind::Identifier));
    SLANG_CHECK(!LexemeClasses::kTrivia.contains(LexemeKind::Underscore));

    SLANG_CHECK(LexemeClasses::kToken.contains(LexemeKind::Identifier));
    SLANG_CHECK(LexemeClasses::kToken.contains(LexemeKind::Underscore));
    SLANG_CHECK(!LexemeClasses::kToken.contains(LexemeKind::LineBreak));
    SLANG_CHECK(!LexemeClasses::kToken.contains(LexemeKind::DocLineComment));

    SLANG_CHECK(LexemeClasses::kPunctuation.contains(LexemeKind::Underscore));
    SLANG_CHECK(LexemeClasses::kPunctuation.contains(LexemeKind::Equals));
    SLANG_CHECK(LexemeClasses::kPunctuation.contains(LexemeKind::QuestionMark));
    SLANG_CHECK(!LexemeClasses::kPunctuation.contains(LexemeKind::Identifier));
    SLANG_CHECK(!LexemeClasses::kPunctuation.contains(LexemeKind::Plus));

    SLANG_CHECK(LexemeClasses::kOperator.contains(LexemeKind::Plus));
    SLANG_CHECK(LexemeClasses::kOperator.contains(LexemeKind::GreaterThanGreaterThanEquals));
    SLANG_CHECK(!LexemeClasses::kOperator.contains(LexemeKind::Equals));
    SLANG_CHECK(!LexemeClasses::kOperator.contains(LexemeKind::Underscore));
    SLANG_CHECK(LexemeClasses::kToken.contains(LexemeKind::GreaterThanGreaterThanEquals));

    SLANG_CHECK(LexemeClasses::kToken.contains(LexemeKind::Invalid));
    SLANG_CHECK(!LexemeClasses::kTrivia.contains(LexemeKind::Invalid));
    SLANG_CHECK(!LexemeClasses::kPunctuation.contains(LexemeKind::Invalid));
    SLANG_CHECK(!LexemeClasses::kOperator.contains(LexemeKind::Invalid));
}

// The test `lexemeKindsHaveTheirDescriptions` checks that the description of a kind is
// the description that the schema gives that kind, or the spelling that the schema
// gives it between single quotation marks, and that no kind has an empty description.
//
SLANG_UNIT_TEST(lexemeKindsHaveTheirDescriptions, NoRenderApi)
{
    SLANG_CHECK(
        strcmp(getLexemeKindDescription(LexemeKind::HorizontalSpace), "horizontal space") == 0);
    SLANG_CHECK(strcmp(getLexemeKindDescription(LexemeKind::LineBreak), "line break") == 0);
    SLANG_CHECK(strcmp(getLexemeKindDescription(LexemeKind::LineComment), "line comment") == 0);
    SLANG_CHECK(
        strcmp(
            getLexemeKindDescription(LexemeKind::DocLineComment),
            "documentation line comment") == 0);
    SLANG_CHECK(strcmp(getLexemeKindDescription(LexemeKind::Identifier), "identifier") == 0);
    SLANG_CHECK(strcmp(getLexemeKindDescription(LexemeKind::Underscore), "'_'") == 0);
    SLANG_CHECK(strcmp(getLexemeKindDescription(LexemeKind::OpenParenthesis), "'('") == 0);
    SLANG_CHECK(strcmp(getLexemeKindDescription(LexemeKind::LessThanLessThanEquals), "'<<='") == 0);
    SLANG_CHECK(strcmp(getLexemeKindDescription(LexemeKind::Invalid), "invalid character") == 0);

    for (int kindValue = 0; kindValue < int(LexemeKind::Count); ++kindValue)
    {
        const char* description = getLexemeKindDescription(LexemeKind(kindValue));
        SLANG_CHECK(description[0] != 0);
    }
}
