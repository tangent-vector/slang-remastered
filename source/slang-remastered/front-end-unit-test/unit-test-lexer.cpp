// unit-test-lexer.cpp

//
// This file tests the lexer of the remastered front end, through `lexSourceUnit`, which
// `slang-remastered-lexer.h` declares.
//
// Each check lexes a text and compares one aspect of the token list, or of the
// diagnostics, with a string that the check states. A function of the first part of
// this file renders one aspect as such a string, and the comment on the function gives
// its form. The tests of the second part are grouped by the phases of the lexer, and
// each group follows the rules of the chapter on lexical structure of the specification,
// `spec/specification/lexical.md`.
//

#include "slang-remastered/front-end/lexer/slang-remastered-lexer.h"
#include "unit-test/slang-unit-test.h"

using namespace SlangRemastered;
using Slang::PathInfo;

namespace
{

//
// # Rendering a Token List
//

/// A text that the lexer has lexed, with everything that owns a part of the result.
///
struct LexedText
{
    SourceManager sourceManager;
    DiagnosticSink sink;
    TokenPool pool;
    TokenList tokenList;
    SourceView* sourceView = nullptr;

    /// Lex `text` as a plain source file.
    ///
    explicit LexedText(UnownedStringSlice text)
    {
        createSourceView(text);
        tokenList = lexSourceUnit(makePlainSourceUnit(sourceView), pool, &sink);
    }

    /// Lex `text` as a document whose code blocks are `codeBlocks`.
    ///
    LexedText(UnownedStringSlice text, const List<CodeBlock>& codeBlocks)
    {
        createSourceView(text);
        SourceUnit sourceUnit;
        sourceUnit.view = sourceView;
        sourceUnit.codeBlocks = codeBlocks;
        tokenList = lexSourceUnit(sourceUnit, pool, &sink);
    }

    /// Get the tokens of the list, without the end-of-source-unit token.
    ///
    ConstArrayView<Token> getTokensBeforeEnd() const
    {
        return makeConstArrayView(tokenList.tokens.getBuffer(), tokenList.tokens.getCount() - 1);
    }

private:
    void createSourceView(UnownedStringSlice text)
    {
        sourceManager.initialize(nullptr, nullptr);
        sink.init(&sourceManager, nullptr);
        SourceFile* sourceFile = sourceManager.createSourceFileWithString(
            PathInfo::makeFromString("test"),
            String(text));
        sourceView = sourceManager.createSourceView(sourceFile, nullptr, SourceLoc());
    }
};

/// Append the kind and the spelling of a lexeme, as `Kind(spelling)`, or as
/// `Kind!(spelling)` for a malformed lexeme.
///
void appendLexeme(StringBuilder& builder, const LexemeRecord* record)
{
    builder.append(getLexemeKindName(record->getKind()));
    if (record->isMalformed())
        builder.appendChar('!');
    builder.appendChar('(');
    builder.append(record->getSpelling());
    builder.appendChar(')');
}

/// Get the tokens of `text`, each as `appendLexeme` writes its raw lexeme, with a space
/// between two tokens, and without the end-of-source-unit token.
///
String getTokens(UnownedStringSlice text)
{
    const LexedText lexed(text);
    StringBuilder builder;
    for (const Token& token : lexed.getTokensBeforeEnd())
    {
        if (builder.getLength() > 0)
            builder.appendChar(' ');
        appendLexeme(builder, token.record->getRawLexeme());
    }
    return builder.produceString();
}

/// Append the names of the kinds of the trivia lexemes `trivia`, with commas between
/// them, in square brackets. A malformed lexeme has a `!` after the name of its kind.
///
void appendTriviaKinds(StringBuilder& builder, ConstArrayView<const LexemeRecord*> trivia)
{
    builder.appendChar('[');
    for (Index index = 0; index < trivia.getCount(); ++index)
    {
        if (index > 0)
            builder.appendChar(',');
        builder.append(getLexemeKindName(trivia[index]->getKind()));
        if (trivia[index]->isMalformed())
            builder.appendChar('!');
    }
    builder.appendChar(']');
}

/// Get the tokens of `lexed` with their trivia: each token as the kinds of its leading
/// trivia, its raw lexeme, and the kinds of its trailing trivia, with a space between two
/// tokens. The end-of-source-unit token is included.
///
String getTokensWithTrivia(const LexedText& lexed)
{
    StringBuilder builder;
    for (const Token& token : lexed.tokenList.tokens)
    {
        if (builder.getLength() > 0)
            builder.appendChar(' ');
        appendTriviaKinds(builder, token.record->getLeadingTrivia());
        appendLexeme(builder, token.record->getRawLexeme());
        appendTriviaKinds(builder, token.record->getTrailingTrivia());
    }
    return builder.produceString();
}

String getTokensWithTrivia(UnownedStringSlice text)
{
    return getTokensWithTrivia(LexedText(text));
}

/// Get the flags of the tokens of `text`: each token as its spelling, a colon, and a
/// letter for each of its flags, in the order `A` for `AfterSpace`, `B` for
/// `BeforeSpace`, `F` for `FirstOnLine` and `L` for `LastOnLine`. The
/// end-of-source-unit token is left out.
///
String getFlags(UnownedStringSlice text)
{
    const LexedText lexed(text);
    StringBuilder builder;
    for (const Token& token : lexed.getTokensBeforeEnd())
    {
        if (builder.getLength() > 0)
            builder.appendChar(' ');
        builder.append(token.getSpelling());
        builder.appendChar(':');
        if (token.hasFlag(TokenFlag::AfterSpace))
            builder.appendChar('A');
        if (token.hasFlag(TokenFlag::BeforeSpace))
            builder.appendChar('B');
        if (token.hasFlag(TokenFlag::FirstOnLine))
            builder.appendChar('F');
        if (token.hasFlag(TokenFlag::LastOnLine))
            builder.appendChar('L');
    }
    return builder.produceString();
}

/// Get the fixities of the operator tokens of `text`: each operator token as its
/// spelling, a colon, and its fixity. Every other token is left out, and the function
/// returns `fixity on a token that is no operator` when such a token has a fixity.
///
String getFixities(UnownedStringSlice text)
{
    const LexedText lexed(text);
    StringBuilder builder;
    for (const Token& token : lexed.tokenList.tokens)
    {
        if (!LexemeClasses::kOperator.contains(token.getKind()))
        {
            if (token.fixity != OperatorFixity::None)
                return "fixity on a token that is no operator";
            continue;
        }

        if (builder.getLength() > 0)
            builder.appendChar(' ');
        builder.append(token.getSpelling());
        switch (token.fixity)
        {
        case OperatorFixity::None:
            builder.append(":none");
            break;
        case OperatorFixity::Prefix:
            builder.append(":prefix");
            break;
        case OperatorFixity::Infix:
            builder.append(":infix");
            break;
        case OperatorFixity::Postfix:
            builder.append(":postfix");
            break;
        }
    }
    return builder.produceString();
}

/// Get the bracket structure of `text`: each token as its spelling, an `@`, and its
/// depth, followed for a matched bracket by `=` and the index of its match. The
/// end-of-source-unit token is left out.
///
String getBrackets(UnownedStringSlice text)
{
    const LexedText lexed(text);
    StringBuilder builder;
    const TokenIndex tokenCount = lexed.tokenList.tokens.getCount() - 1;
    for (TokenIndex tokenIndex = 0; tokenIndex < tokenCount; ++tokenIndex)
    {
        if (builder.getLength() > 0)
            builder.appendChar(' ');
        builder.append(lexed.tokenList.tokens[tokenIndex].getSpelling());
        builder.appendChar('@');
        builder.append(lexed.tokenList.bracketDepths[tokenIndex]);
        const TokenIndex matchingBracketIndex = lexed.tokenList.matchingBrackets[tokenIndex];
        if (matchingBracketIndex != kNoToken)
        {
            builder.appendChar('=');
            builder.append(matchingBracketIndex);
        }
    }
    return builder.produceString();
}

/// Is `byte` a decimal digit?
///
bool isDigit(char byte)
{
    return byte >= '0' && byte <= '9';
}

/// Get the codes of the diagnostics that `sink` holds, in the order in which they were
/// reported, with a space between two codes.
///
String getDiagnosticCodes(const DiagnosticSink& sink)
{
    // A sink writes the code of a diagnostic in one of two forms: as `[E10016]` for a
    // diagnostic with a diagnostic struct, whatever its severity, and as `error 10007:`
    // or `warning 10007:` for a diagnostic of a C++ catalog. We look for the text that
    // comes before the digits in each form.
    //
    static const char* const kTextsBeforeCode[] = {"[E", "error ", "warning "};
    const UnownedStringSlice output = sink.outputBuffer.getUnownedSlice();
    StringBuilder builder;
    for (Index offset = 0; offset < output.getLength(); ++offset)
    {
        const UnownedStringSlice rest = output.tail(offset);
        for (const char* textBeforeCode : kTextsBeforeCode)
        {
            const UnownedStringSlice prefix(textBeforeCode);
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

String getDiagnosticCodes(UnownedStringSlice text)
{
    return getDiagnosticCodes(LexedText(text).sink);
}

/// Do the spellings of the lexemes of the token list of `text`, one after another, make
/// up `text`?
///
bool doesTokenListReproduce(UnownedStringSlice text)
{
    const LexedText lexed(text);
    StringBuilder builder;
    for (const Token& token : lexed.tokenList.tokens)
    {
        for (const Lexeme trivia : token.getLeadingTrivia())
            builder.append(trivia.getSpelling());
        builder.append(token.getSpelling());
        for (const Lexeme trivia : token.getTrailingTrivia())
            builder.append(trivia.getSpelling());
    }
    return builder.getUnownedSlice() == text;
}

/// Report whether `actual` is `expected`, as a result of the running test. `what` says
/// what was computed, for the message of a failure.
///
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

} // namespace

/// Check that `function`, applied to the string literal `text`, returns `expected`.
///
/// The text is the whole of the literal, so it can hold NUL bytes.
///
#define CHECK_LEXER(function, text, expected)            \
    checkEqual(                                          \
        function(UnownedStringSlice::fromLiteral(text)), \
        expected,                                        \
        #function "(" #text ")",                         \
        __FILE__,                                        \
        __LINE__)

//
// # Trivia and Tokens With Trivia
//

SLANG_UNIT_TEST(lexerAttachesTriviaToTokens, NoRenderApi)
{
    CHECK_LEXER(getTokensWithTrivia, "", "[]EndOfSourceUnit()[]");
    CHECK_LEXER(
        getTokensWithTrivia,
        "a b",
        "[]Identifier(a)[HorizontalSpace] []Identifier(b)[] []EndOfSourceUnit()[]");

    // The trailing trivia of a token end with the line break that ends its line, and the
    // trivia of the next line lead the next token.
    //
    CHECK_LEXER(
        getTokensWithTrivia,
        "a // c\n  b",
        "[]Identifier(a)[HorizontalSpace,LineComment,LineBreak] "
        "[HorizontalSpace]Identifier(b)[] []EndOfSourceUnit()[]");
    CHECK_LEXER(
        getTokensWithTrivia,
        "a\n\n// x\nb",
        "[]Identifier(a)[LineBreak] [LineBreak,LineComment,LineBreak]Identifier(b)[] "
        "[]EndOfSourceUnit()[]");

    // A block comment that holds a line break is one lexeme, and no line break lexeme, so
    // the trailing trivia go on after it.
    //
    CHECK_LEXER(
        getTokensWithTrivia,
        "a /* c\n */ b",
        "[]Identifier(a)[HorizontalSpace,BlockComment,HorizontalSpace] []Identifier(b)[] "
        "[]EndOfSourceUnit()[]");

    // The trivia after the last token's line lead the end-of-source-unit token.
    //
    CHECK_LEXER(
        getTokensWithTrivia,
        " // only\n",
        "[HorizontalSpace,LineComment,LineBreak]EndOfSourceUnit()[]");
    CHECK_LEXER(
        getTokensWithTrivia,
        "a // c",
        "[]Identifier(a)[HorizontalSpace,LineComment] []EndOfSourceUnit()[]");
}

SLANG_UNIT_TEST(lexerScansWhitespaceAndComments, NoRenderApi)
{
    // A line feed, a carriage return, and a carriage return with a line feed are one line
    // break each, and a line feed with a carriage return after it is two.
    //
    CHECK_LEXER(
        getTokensWithTrivia,
        "\n\r\r\n",
        "[LineBreak,LineBreak,LineBreak]EndOfSourceUnit()[]");
    CHECK_LEXER(getTokensWithTrivia, " \t ", "[HorizontalSpace]EndOfSourceUnit()[]");

    // Exactly three slashes begin a documentation line comment.
    //
    CHECK_LEXER(
        getTokensWithTrivia,
        "//a\n///b\n////c",
        "[LineComment,LineBreak,DocLineComment,LineBreak,LineComment]EndOfSourceUnit()[]");

    // `/**/` and a comment that begins with `/***` are ordinary block comments.
    //
    CHECK_LEXER(
        getTokensWithTrivia,
        "/**//** d *//*** e *//* f */",
        "[BlockComment,DocBlockComment,BlockComment,BlockComment]EndOfSourceUnit()[]");
    CHECK_LEXER(getDiagnosticCodes, "/**//** d *//*** e *//* f */", "");

    // A comment wins over the operators `/` and `/=`.
    //
    CHECK_LEXER(getTokens, "a//=b\nc/*=*/d", "Identifier(a) Identifier(c) Identifier(d)");

    // Block comments do not nest, and a block comment that is left open covers the rest
    // of the text.
    //
    CHECK_LEXER(getDiagnosticCodes, "/* /* */", "10015");
    CHECK_LEXER(getTokensWithTrivia, "/* a\nb", "[BlockComment!]EndOfSourceUnit()[]");
    CHECK_LEXER(getDiagnosticCodes, "/* a\nb", "10014");
    CHECK_LEXER(getDiagnosticCodes, "/*/", "10014");
}

//
// # Tokens
//

SLANG_UNIT_TEST(lexerScansIdentifiers, NoRenderApi)
{
    CHECK_LEXER(
        getTokens,
        "a a1 _a __ _1 Ab_9",
        "Identifier(a) Identifier(a1) Identifier(_a) Identifier(__) Identifier(_1) "
        "Identifier(Ab_9)");

    // A lone underscore is punctuation, and not an identifier.
    //
    CHECK_LEXER(getTokens, "_ _._", "Underscore(_) Underscore(_) Dot(.) Underscore(_)");
}

SLANG_UNIT_TEST(lexerScansPunctuationAndOperators, NoRenderApi)
{
    CHECK_LEXER(
        getTokens,
        "( ) [ ] { } ; : , . -> => @ = ? $ $$",
        "OpenParenthesis(() CloseParenthesis()) OpenSquareBracket([) CloseSquareBracket(]) "
        "OpenCurlyBrace({) CloseCurlyBrace(}) Semicolon(;) Colon(:) Comma(,) Dot(.) Arrow(->) "
        "DoubleArrow(=>) At(@) Equals(=) QuestionMark(?) Dollar($) DollarDollar($$)");
    CHECK_LEXER(
        getTokens,
        "+ - * / % ! ~ & | ^ < > <= >= == != && || << >> ++ --",
        "Plus(+) Minus(-) Asterisk(*) Slash(/) Percent(%) ExclamationMark(!) Tilde(~) "
        "Ampersand(&) Pipe(|) Caret(^) LessThan(<) GreaterThan(>) LessThanEquals(<=) "
        "GreaterThanEquals(>=) EqualsEquals(==) ExclamationMarkEquals(!=) "
        "AmpersandAmpersand(&&) PipePipe(||) LessThanLessThan(<<) GreaterThanGreaterThan(>>) "
        "PlusPlus(++) MinusMinus(--)");
    CHECK_LEXER(
        getTokens,
        "+= -= *= /= %= &= |= ^= <<= >>=",
        "PlusEquals(+=) MinusEquals(-=) AsteriskEquals(*=) SlashEquals(/=) PercentEquals(%=) "
        "AmpersandEquals(&=) PipeEquals(|=) CaretEquals(^=) LessThanLessThanEquals(<<=) "
        "GreaterThanGreaterThanEquals(>>=)");

    // The longest spelling wins, and a spelling that is not in the grammar is several
    // tokens.
    //
    CHECK_LEXER(getTokens, "::", "Colon(:) Colon(:)");
    CHECK_LEXER(getTokens, "...", "Dot(.) Dot(.) Dot(.)");
    CHECK_LEXER(getTokens, "$$$", "DollarDollar($$) Dollar($)");
    CHECK_LEXER(getTokens, "a --- b", "Identifier(a) MinusMinus(--) Minus(-) Identifier(b)");
    CHECK_LEXER(getTokens, "a === b", "Identifier(a) EqualsEquals(==) Equals(=) Identifier(b)");
}

SLANG_UNIT_TEST(lexerScansNumericLiterals, NoRenderApi)
{
    CHECK_LEXER(
        getTokens,
        "0 1_000 0u 1_u 0xFF 0Xff_u 0b101 0B1_0 12ull",
        "IntegerLiteral(0) IntegerLiteral(1_000) IntegerLiteral(0u) IntegerLiteral(1_u) "
        "IntegerLiteral(0xFF) IntegerLiteral(0Xff_u) IntegerLiteral(0b101) IntegerLiteral(0B1_0) "
        "IntegerLiteral(12ull)");
    CHECK_LEXER(
        getTokens,
        "1.5 1.5e3 1e4 1E+4 1e-4f 01.5 1.0f 1_0.0_1 0x1p3 0x1.8p-1 0X1P3f",
        "FloatingPointLiteral(1.5) FloatingPointLiteral(1.5e3) FloatingPointLiteral(1e4) "
        "FloatingPointLiteral(1E+4) FloatingPointLiteral(1e-4f) FloatingPointLiteral(01.5) "
        "FloatingPointLiteral(1.0f) FloatingPointLiteral(1_0.0_1) FloatingPointLiteral(0x1p3) "
        "FloatingPointLiteral(0x1.8p-1) FloatingPointLiteral(0X1P3f)");
    CHECK_LEXER(
        getDiagnosticCodes,
        "0 1_000 0u 1_u 0xFF 0Xff_u 0b101 12ull 1.5e3 1E+4 01.5 0x1.8p-1",
        "");

    // A point is part of a literal only when a digit follows it, and in a hexadecimal
    // literal only when a binary exponent follows the fraction.
    //
    CHECK_LEXER(getTokens, "1.f", "IntegerLiteral(1) Dot(.) Identifier(f)");
    CHECK_LEXER(getTokens, "1.e4", "IntegerLiteral(1) Dot(.) Identifier(e4)");
    CHECK_LEXER(getTokens, ".5", "Dot(.) IntegerLiteral(5)");
    CHECK_LEXER(getTokens, "1.2.3", "FloatingPointLiteral(1.2) Dot(.) IntegerLiteral(3)");
    CHECK_LEXER(getTokens, "1..2", "IntegerLiteral(1) Dot(.) Dot(.) IntegerLiteral(2)");
    CHECK_LEXER(getTokens, "0xFF.abs", "IntegerLiteral(0xFF) Dot(.) Identifier(abs)");

    // The language has no octal literals.
    //
    CHECK_LEXER(
        getTokens,
        "00 007 0_1",
        "IntegerLiteral!(00) IntegerLiteral!(007) IntegerLiteral!(0_1)");
    CHECK_LEXER(getDiagnosticCodes, "00 007 0_1", "10016 10016 10016");

    // An exponent without digits makes one malformed literal.
    //
    CHECK_LEXER(
        getTokens,
        "1e 1e+x 1ex 1e_1 0x1p 1.5e-",
        "FloatingPointLiteral!(1e) FloatingPointLiteral!(1e+x) FloatingPointLiteral!(1ex) "
        "FloatingPointLiteral!(1e_1) FloatingPointLiteral!(0x1p) FloatingPointLiteral!(1.5e-)");
    CHECK_LEXER(getDiagnosticCodes, "1e 1e+x 1ex 1e_1 0x1p", "39999 39999 39999 39999 39999");

    // A radix prefix commits the scanner to its radix.
    //
    CHECK_LEXER(
        getTokens,
        "0x 0xg 0b 0b2 0b12",
        "IntegerLiteral!(0x) IntegerLiteral!(0xg) IntegerLiteral!(0b) IntegerLiteral!(0b2) "
        "IntegerLiteral!(0b12)");
    CHECK_LEXER(getDiagnosticCodes, "0x 0xg 0b 0b2 0b12", "10003 10003 10003 10003 10003");
}

SLANG_UNIT_TEST(lexerScansTextLiterals, NoRenderApi)
{
    CHECK_LEXER(
        getTokens,
        R"("" "abc" "a\n\r\t\0\\\'\"\x41\u{1F600}" "it's")",
        R"(StringLiteral("") StringLiteral("abc") StringLiteral("a\n\r\t\0\\\'\"\x41\u{1F600}") )"
        R"(StringLiteral("it's"))");
    CHECK_LEXER(
        getTokens,
        R"('a' '\n' '\'' '"' '\u{41}')",
        R"(CharacterLiteral('a') CharacterLiteral('\n') CharacterLiteral('\'') )"
        R"(CharacterLiteral('"') CharacterLiteral('\u{41}'))");
    CHECK_LEXER(getDiagnosticCodes, R"("a\n\r\t\0\\\'\"\x41\u{1F600}" 'a' '\n' '\'' '\u{41}')", "");

    // A character outside ASCII is one item of a character literal.
    //
    CHECK_LEXER(getTokens, "'\xC3\xA9'", "CharacterLiteral('\xC3\xA9')");
    CHECK_LEXER(getDiagnosticCodes, "'\xC3\xA9' \"\xC3\xA9\"", "");

    // A text literal ends with its line.
    //
    CHECK_LEXER(getTokens, "\"abc", "StringLiteral!(\"abc)");
    CHECK_LEXER(getDiagnosticCodes, "\"abc", "10004");
    CHECK_LEXER(getTokens, "\"abc\nd", "StringLiteral!(\"abc) Identifier(d)");
    CHECK_LEXER(getDiagnosticCodes, "\"abc\nd", "10005");
    CHECK_LEXER(getTokens, "\"abc\\\nd", "StringLiteral!(\"abc\\) Identifier(d)");
    CHECK_LEXER(getDiagnosticCodes, "\"abc\\\nd", "10007 10005");

    // An escape sequence that is not well formed is part of its literal.
    //
    CHECK_LEXER(getTokens, R"("\q" x)", R"(StringLiteral!("\q") Identifier(x))");
    CHECK_LEXER(getDiagnosticCodes, R"("\q")", "10007");
    CHECK_LEXER(getDiagnosticCodes, R"("\x4")", "10008");
    CHECK_LEXER(getDiagnosticCodes, R"("\u{110000}" "\u{D800}")", "10013 10013");
    CHECK_LEXER(
        getDiagnosticCodes,
        R"("\u{}" "\u{12" "\u12" "\u{123456789}")",
        "10007 10007 10007 10007");
    CHECK_LEXER(getTokens, R"("\u{12" x)", R"(StringLiteral!("\u{12") Identifier(x))");

    // A character literal holds exactly one item.
    //
    CHECK_LEXER(getTokens, "'' 'ab'", "CharacterLiteral!('') CharacterLiteral!('ab')");
    CHECK_LEXER(getDiagnosticCodes, "'' 'ab'", "10001 10001");
}

SLANG_UNIT_TEST(lexerReportsCharactersThatBeginNoLexeme, NoRenderApi)
{
    CHECK_LEXER(getTokens, "a\\`b", "Identifier(a) Invalid!(\\) Invalid!(`) Identifier(b)");
    CHECK_LEXER(getDiagnosticCodes, "a\\`b", "10000 10000");

    // A character outside ASCII is one invalid lexeme, however many bytes it has.
    //
    CHECK_LEXER(getTokens, "\xC3\xA9", "Invalid!(\xC3\xA9)");
    CHECK_LEXER(getDiagnosticCodes, "\xC3\xA9", "10000");
    CHECK_LEXER(getDiagnosticCodes, "a\0b", "10000");

    // The language has no preprocessor, so a `#` is an error where it does not begin the
    // language directive.
    //
    CHECK_LEXER(getTokens, "# #include x", "Invalid!(#) Invalid!(#include) Identifier(x)");
    CHECK_LEXER(getDiagnosticCodes, "# #include x", "10000 15101");
}

SLANG_UNIT_TEST(lexerReportsIllFormedUTF8, NoRenderApi)
{
    // Bytes that encode no character are an error wherever they stand, and the lexer
    // reports each sequence of them once: between tokens, in a comment, and in a text
    // literal.
    //
    CHECK_LEXER(
        getTokens,
        "a\xFF"
        "b",
        "Identifier(a) Invalid!(\xFF) Identifier(b)");
    CHECK_LEXER(
        getDiagnosticCodes,
        "a\xFF"
        "b",
        "10006");
    CHECK_LEXER(getDiagnosticCodes, "// \xFF\n/* \xC3 */ \"\xE2\x82\"", "10006 10006 10006");
    CHECK_LEXER(getTokens, "\"\xE2\x82\"", "StringLiteral(\"\xE2\x82\")");

    // A surrogate and an encoding that is longer than it needs to be are not well formed.
    //
    CHECK_LEXER(getDiagnosticCodes, "// \xED\xA0\x80", "10006");
    CHECK_LEXER(getDiagnosticCodes, "// \xC0\x80", "10006");
}

SLANG_UNIT_TEST(lexerStopsReportingAfterManyErrors, NoRenderApi)
{
    // The lexer reports no further lexical diagnostic to a sink that holds more than 100
    // errors, so 200 illegal characters leave 101 errors.
    //
    StringBuilder text;
    for (int count = 0; count < 200; ++count)
        text.appendChar('`');
    LexedText lexed(text.getUnownedSlice());
    SLANG_CHECK(lexed.sink.getErrorCount() == 101);
    SLANG_CHECK(lexed.tokenList.tokens.getCount() == 201);
}

//
// # The Language Directive
//

SLANG_UNIT_TEST(lexerScansLanguageDirective, NoRenderApi)
{
    CHECK_LEXER(
        getTokens,
        "#language slang remastered\nx",
        "LanguageDirective(#language slang remastered) Identifier(x)");
    CHECK_LEXER(
        getTokensWithTrivia,
        "// c\n\n#language  slang\tremastered // ok\n",
        "[LineComment,LineBreak,LineBreak]LanguageDirective(#language  slang\tremastered)"
        "[HorizontalSpace,LineComment,LineBreak] []EndOfSourceUnit()[]");
    CHECK_LEXER(getDiagnosticCodes, "// c\n\n#language  slang\tremastered // ok\n", "");
    CHECK_LEXER(getDiagnosticCodes, "#language slang remastered", "");

    // A directive that names another language or version gets an error and a note.
    //
    CHECK_LEXER(getTokens, "#language slang 2026", "LanguageDirective!(#language slang 2026)");
    CHECK_LEXER(getDiagnosticCodes, "#language slang 2026", "15207 10017");
    CHECK_LEXER(getDiagnosticCodes, "#language hlsl", "15208 10017");

    // A directive needs both words, and nothing but a line comment after them.
    //
    CHECK_LEXER(getDiagnosticCodes, "#language", "15102");
    CHECK_LEXER(getDiagnosticCodes, "#language slang\n", "15102");
    CHECK_LEXER(getDiagnosticCodes, "#language slang remastered extra", "15103");
    CHECK_LEXER(getDiagnosticCodes, "#language slang remastered ;", "15103");
    CHECK_LEXER(
        getTokens,
        "#language slang remastered;",
        "LanguageDirective!(#language slang remastered) Semicolon(;)");

    // A `#language` that does not begin the language-directive line is misplaced.
    //
    CHECK_LEXER(
        getTokens,
        " #language slang remastered",
        "Invalid!(#language) Identifier(slang) Identifier(remastered)");
    CHECK_LEXER(getDiagnosticCodes, " #language slang remastered", "10018");
    CHECK_LEXER(getDiagnosticCodes, "x\n#language slang remastered", "10018");
    CHECK_LEXER(getDiagnosticCodes, "#languages", "15101");
}

//
// # Spacing
//

SLANG_UNIT_TEST(lexerRecordsSpaceAroundTokens, NoRenderApi)
{
    CHECK_LEXER(getFlags, "a + b", "a:ABF +:AB b:ABL");
    CHECK_LEXER(getFlags, "a+b", "a:AF +: b:BL");
    CHECK_LEXER(getFlags, "(a)", "(:AF a: ):BL");

    // A comment counts as space.
    //
    CHECK_LEXER(getFlags, "a/**/b", "a:ABF b:ABL");

    // The first and the last token of a line.
    //
    CHECK_LEXER(getFlags, "a\nb c\n\nd", "a:ABFL b:ABF c:ABL d:ABFL");
    CHECK_LEXER(getFlags, "a // c\nb", "a:ABFL b:ABFL");

    // A line break inside a block comment ends no line.
    //
    CHECK_LEXER(getFlags, "a /*\n*/ b", "a:ABF b:ABL");
}

SLANG_UNIT_TEST(lexerSetsLineStartsBySpecificationLineBreaks, NoRenderApi)
{
    // A line feed with a carriage return after it is two line breaks, so `b` is on the
    // third line, and a carriage return with a line feed after it is one, so `c` is on
    // the fourth.
    //
    LexedText lexed(UnownedStringSlice::fromLiteral("a\n\rb\r\nc"));
    const List<Token>& tokens = lexed.tokenList.tokens;
    SLANG_CHECK(lexed.sourceManager.getHumaneLoc(tokens[0].loc).line == 1);
    SLANG_CHECK(lexed.sourceManager.getHumaneLoc(tokens[1].loc).line == 3);
    SLANG_CHECK(lexed.sourceManager.getHumaneLoc(tokens[2].loc).line == 4);
    SLANG_CHECK(lexed.sourceManager.getHumaneLoc(tokens[2].loc).column == 1);
}

//
// # Brackets
//

SLANG_UNIT_TEST(lexerMatchesBrackets, NoRenderApi)
{
    CHECK_LEXER(getBrackets, "f(a[1]){}", "f@0 (@0=6 a@1 [@1=5 1@2 ]@1=3 )@0=1 {@0=8 }@0=7");
    CHECK_LEXER(getDiagnosticCodes, "f(a[1]){}", "");

    // A closing bracket that matches no open bracket, and an opening bracket that is never
    // closed, have no match and do not count toward the depth.
    //
    CHECK_LEXER(getBrackets, "(]a)", "(@0=3 ]@1 a@1 )@0=0");
    CHECK_LEXER(getDiagnosticCodes, "(]a)", "10020");
    CHECK_LEXER(getBrackets, "([a)", "(@0=3 [@1 a@1 )@0=0");
    CHECK_LEXER(getDiagnosticCodes, "([a)", "10021");
    CHECK_LEXER(getBrackets, "{ a", "{@0 a@0");
    CHECK_LEXER(getDiagnosticCodes, "{ a", "10021");
    CHECK_LEXER(getDiagnosticCodes, ")", "10020");
}

SLANG_UNIT_TEST(lexerClassifiesAngleBrackets, NoRenderApi)
{
    // A bracket hugs what it encloses, and a comparison operator has space on both sides.
    //
    CHECK_LEXER(
        getTokens,
        "vector<float, 3>",
        "Identifier(vector) OpenAngleBracket(<) Identifier(float) Comma(,) IntegerLiteral(3) "
        "CloseAngleBracket(>)");
    CHECK_LEXER(getBrackets, "vector<float, 3>", "vector@0 <@0=5 float@1 ,@1 3@1 >@0=1");
    CHECK_LEXER(
        getTokens,
        "a < b > c",
        "Identifier(a) LessThan(<) Identifier(b) GreaterThan(>) Identifier(c)");
    CHECK_LEXER(
        getTokens,
        "Foo<N > 1>",
        "Identifier(Foo) OpenAngleBracket(<) Identifier(N) GreaterThan(>) IntegerLiteral(1) "
        "CloseAngleBracket(>)");
    CHECK_LEXER(
        getTokens,
        "Foo< int >",
        "Identifier(Foo) LessThan(<) Identifier(int) GreaterThan(>)");
    CHECK_LEXER(getDiagnosticCodes, "vector<float, 3> a < b > c Foo<N > 1> Foo< int >", "");

    // An angle bracket without a match is an error, and an operator again.
    //
    CHECK_LEXER(getTokens, "a<b", "Identifier(a) LessThan(<) Identifier(b)");
    CHECK_LEXER(getDiagnosticCodes, "a<b", "10022");
    CHECK_LEXER(getTokens, "a> b", "Identifier(a) GreaterThan(>) Identifier(b)");
    CHECK_LEXER(getDiagnosticCodes, "a> b", "10022");
    CHECK_LEXER(getBrackets, "(a<b)", "(@0=4 a@1 <@1 b@1 )@0=0");
    CHECK_LEXER(getDiagnosticCodes, "(a<b)", "10022");
}

SLANG_UNIT_TEST(lexerSplitsClosingAngleBrackets, NoRenderApi)
{
    CHECK_LEXER(
        getTokens,
        "Foo<Bar<int>>",
        "Identifier(Foo) OpenAngleBracket(<) Identifier(Bar) OpenAngleBracket(<) Identifier(int) "
        "CloseAngleBracket(>) CloseAngleBracket(>)");
    CHECK_LEXER(
        getBrackets,
        "A<B<C<int>>>",
        "A@0 <@0=9 B@1 <@1=8 C@2 <@2=7 int@3 >@2=5 >@1=3 >@0=1");
    CHECK_LEXER(
        getTokens,
        "Foo<int>= x",
        "Identifier(Foo) OpenAngleBracket(<) Identifier(int) CloseAngleBracket(>) Equals(=) "
        "Identifier(x)");
    CHECK_LEXER(
        getTokens,
        "A<B<int>>= x",
        "Identifier(A) OpenAngleBracket(<) Identifier(B) OpenAngleBracket(<) Identifier(int) "
        "CloseAngleBracket(>) CloseAngleBracket(>) Equals(=) Identifier(x)");
    CHECK_LEXER(getDiagnosticCodes, "Foo<Bar<int>> A<B<C<int>>> Foo<int>= x A<B<int>>= x", "");

    // A token that begins with `>` is split only where an angle bracket is innermost and
    // no space precedes the token.
    //
    CHECK_LEXER(getTokens, "a>>b", "Identifier(a) GreaterThanGreaterThan(>>) Identifier(b)");
    CHECK_LEXER(getTokens, "a >= b", "Identifier(a) GreaterThanEquals(>=) Identifier(b)");
    CHECK_LEXER(
        getTokens,
        "A<N >> 1>",
        "Identifier(A) OpenAngleBracket(<) Identifier(N) GreaterThanGreaterThan(>>) "
        "IntegerLiteral(1) CloseAngleBracket(>)");
    CHECK_LEXER(
        getTokens,
        "A<(a>>b)>",
        "Identifier(A) OpenAngleBracket(<) OpenParenthesis(() Identifier(a) "
        "GreaterThanGreaterThan(>>) Identifier(b) CloseParenthesis()) CloseAngleBracket(>)");

    // The rest keeps the trailing trivia of the token, and the flags that describe what
    // is after the token.
    //
    CHECK_LEXER(
        getTokensWithTrivia,
        "A<B<int>> x",
        "[]Identifier(A)[] []OpenAngleBracket(<)[] []Identifier(B)[] []OpenAngleBracket(<)[] "
        "[]Identifier(int)[] []CloseAngleBracket(>)[] "
        "[]CloseAngleBracket(>)[HorizontalSpace] []Identifier(x)[] []EndOfSourceUnit()[]");
    CHECK_LEXER(getFlags, "A<B<int>> x", "A:AF <: B: <: int: >: >:B x:ABL");

    // The rest begins one byte after the first part.
    //
    const LexedText lexed(UnownedStringSlice::fromLiteral("A<B<int>>"));
    const List<Token>& tokens = lexed.tokenList.tokens;
    SLANG_CHECK(tokens[6].loc == tokens[5].loc + 1);
}

SLANG_UNIT_TEST(lexerClassifiesAngleBracketsAcrossLines, NoRenderApi)
{
    // A `<` that ends its line opens when no space precedes it, and a `>` that begins its
    // line closes when an angle bracket is innermost.
    //
    CHECK_LEXER(
        getTokens,
        "struct Cache<\n    Key,\n    Value\n> : ICache",
        "Identifier(struct) Identifier(Cache) OpenAngleBracket(<) Identifier(Key) Comma(,) "
        "Identifier(Value) CloseAngleBracket(>) Colon(:) Identifier(ICache)");
    CHECK_LEXER(getDiagnosticCodes, "struct Cache<\n    Key,\n    Value\n> : ICache", "");
    CHECK_LEXER(getTokens, "a <\nb", "Identifier(a) LessThan(<) Identifier(b)");
    CHECK_LEXER(getTokens, "a\n> b", "Identifier(a) GreaterThan(>) Identifier(b)");
    CHECK_LEXER(getDiagnosticCodes, "a <\nb\n> c", "");

    // A line break inside a block comment ends no line, so the `<` here does not end its
    // line, and is an operator.
    //
    CHECK_LEXER(
        getTokens,
        "Foo</*\n*/T >",
        "Identifier(Foo) LessThan(<) Identifier(T) GreaterThan(>)");
}

//
// # Operator Fixity
//

SLANG_UNIT_TEST(lexerAssignsOperatorFixity, NoRenderApi)
{
    // The four rows of the table of fixities.
    //
    CHECK_LEXER(getFixities, "a + b", "+:infix");
    CHECK_LEXER(getFixities, "a+b", "+:infix");
    CHECK_LEXER(getFixities, "(a) +b", "+:prefix");
    CHECK_LEXER(getFixities, "a+ b", "+:postfix");

    // An opening bracket, a `,`, a `;` and a `:` separate an operator on the left, and a
    // closing bracket and the same three separate it on the right.
    //
    CHECK_LEXER(
        getFixities,
        "f(-y) a[-1] {-x} g(a,-b) c ? a :-b",
        "-:prefix -:prefix -:prefix -:prefix -:prefix");
    CHECK_LEXER(
        getFixities,
        "i++; f(i++) a[i++] {i++} g(i++,b) c ? i++: b",
        "++:postfix ++:postfix ++:postfix ++:postfix ++:postfix ++:postfix");
    CHECK_LEXER(getFixities, "x = -y", "-:prefix");
    CHECK_LEXER(getFixities, "i++ + j", "++:postfix +:infix");

    // `=` and `?` are punctuation: they take no fixity, and they do not separate.
    //
    CHECK_LEXER(getFixities, "x=-1", "-:infix");
    CHECK_LEXER(getFixities, "c?-a:b", "-:infix");

    // The operators of a run take one fixity, and an infix run of several is an error.
    //
    CHECK_LEXER(getFixities, "!!x", "!:prefix !:prefix");
    CHECK_LEXER(getFixities, "-~x", "-:prefix ~:prefix");
    CHECK_LEXER(getFixities, "p : T**", "*:postfix *:postfix");
    CHECK_LEXER(getDiagnosticCodes, "!!x -~x p : T**", "");
    CHECK_LEXER(getFixities, "a*-b", "*:infix -:infix");
    CHECK_LEXER(getDiagnosticCodes, "a*-b", "10019");
    CHECK_LEXER(getDiagnosticCodes, "a&&!b", "10019");
    CHECK_LEXER(getFixities, "a * -b", "*:infix -:prefix");

    // A run that touches the operand before it and has a `.` after it is postfix.
    //
    CHECK_LEXER(getFixities, "a!.b", "!:postfix");
    CHECK_LEXER(getFixities, "a! .b", "!:postfix");
    CHECK_LEXER(getFixities, "a !.b", "!:prefix");

    // An angle bracket is not an operator, and it separates as any bracket does.
    //
    CHECK_LEXER(getFixities, "A<T*>(x)", "*:postfix");
    CHECK_LEXER(getFixities, "A<B<T*>>(x)", "*:postfix");
    CHECK_LEXER(getFixities, "A<-1>", "-:prefix");
    CHECK_LEXER(getFixities, "a < b", "<:infix");
    CHECK_LEXER(getFixities, "Foo< int >", "<:postfix >:infix");
}

//
// # Documents With Code Blocks
//

SLANG_UNIT_TEST(lexerMakesDocumentTextTrivia, NoRenderApi)
{
    // The text outside the code blocks leads the token that follows it, and the end of a
    // code block ends a line.
    //
    {
        List<CodeBlock> codeBlocks;
        codeBlocks.add(CodeBlock{6, 10});
        codeBlocks.add(CodeBlock{15, 16});
        LexedText lexed(UnownedStringSlice::fromLiteral("prose\nA B\nmore\nC\ntail"), codeBlocks);
        SLANG_CHECK(
            getTokensWithTrivia(lexed) ==
            "[DocumentText]Identifier(A)[HorizontalSpace] []Identifier(B)[LineBreak] "
            "[DocumentText]Identifier(C)[] [DocumentText]EndOfSourceUnit()[]");
        const List<Token>& tokens = lexed.tokenList.tokens;
        SLANG_CHECK(tokens[2].hasFlag(TokenFlag::LastOnLine));
        SLANG_CHECK(tokens[2].hasFlag(TokenFlag::BeforeSpace));
        SLANG_CHECK(tokens[2].hasFlag(TokenFlag::FirstOnLine));
        SLANG_CHECK(lexed.sourceManager.getHumaneLoc(tokens[2].loc).line == 4);
    }

    // No lexeme crosses the end of its code block.
    //
    {
        List<CodeBlock> codeBlocks;
        codeBlocks.add(CodeBlock{0, 4});
        const LexedText lexed(UnownedStringSlice::fromLiteral("/* x */"), codeBlocks);
        SLANG_CHECK(
            getTokensWithTrivia(lexed) == "[BlockComment!,DocumentText]EndOfSourceUnit()[]");
        SLANG_CHECK(getDiagnosticCodes(lexed.sink) == "10014");
    }
}

//
// # The Token List as a Whole
//

SLANG_UNIT_TEST(lexerReproducesItsText, NoRenderApi)
{
    // The lexer ends on any bytes, and the lexemes of the list make up the text.
    //
    SLANG_CHECK(doesTokenListReproduce(UnownedStringSlice::fromLiteral("")));
    SLANG_CHECK(doesTokenListReproduce(
        UnownedStringSlice::fromLiteral("func f<T>(a : A<B<T>>) { return a>>=1; }\n")));
    SLANG_CHECK(
        doesTokenListReproduce(UnownedStringSlice::fromLiteral("\" ' /* \\ ` # 1e 0x \r\r\n\n")));
    SLANG_CHECK(doesTokenListReproduce(UnownedStringSlice::fromLiteral("'\\")));
    SLANG_CHECK(doesTokenListReproduce(UnownedStringSlice::fromLiteral(" #language x\n#language")));

    // The source manager decodes a text of an even number of bytes as UTF-16 when the
    // text has a NUL byte in it, so the text with a NUL byte here has an odd number of
    // bytes, which makes the lexer receive the bytes as they are written.
    //
    SLANG_CHECK(doesTokenListReproduce(UnownedStringSlice::fromLiteral("a\0b\xFF\xC3 \xE2\x82.")));
}

SLANG_UNIT_TEST(lexerSharesRecordsOfEqualLexemes, NoRenderApi)
{
    // Two identifiers with one spelling have one record, which is how later phases
    // compare names. A `<` that is an operator and one that is a bracket do not.
    //
    const LexedText lexed(UnownedStringSlice::fromLiteral("a b a < A<b>"));
    const List<Token>& tokens = lexed.tokenList.tokens;
    SLANG_CHECK(tokens[0].record->getRawLexeme() == tokens[2].record->getRawLexeme());
    SLANG_CHECK(tokens[0].record->getRawLexeme() != tokens[1].record->getRawLexeme());
    SLANG_CHECK(tokens[1].record->getRawLexeme() == tokens[6].record->getRawLexeme());
    SLANG_CHECK(tokens[3].record->getRawLexeme() != tokens[5].record->getRawLexeme());
}
