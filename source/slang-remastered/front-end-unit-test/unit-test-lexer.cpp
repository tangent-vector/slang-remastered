// unit-test-lexer.cpp

//
// This file tests the lexer of the remastered front end, through `lexSourceUnit`, which
// `slang-remastered-lexer.h` declares.
//
// Most checks lex a text and compare one aspect of the token list, or of the
// diagnostics, with a string that the check states. A function of the first part of
// this file renders one aspect as such a string, and the comment on the function gives
// its form. The tests of the second part are grouped under headings that follow the
// sections of the chapter on lexical structure of the specification,
// `spec/specification/lexical.md`, whose rules they check.
//
// A check names a diagnostic by its diagnostic ID. The tests use the following IDs:
//
// | ID    | Diagnostic                                        |
// |-------|---------------------------------------------------|
// | 10000 | Illegal character                                 |
// | 10001 | Illegal character literal                         |
// | 10003 | Invalid digit for the radix of a literal          |
// | 10004 | End of file in a literal                          |
// | 10005 | Line break in a literal                           |
// | 10006 | Invalid UTF-8 byte sequence                       |
// | 10007 | Invalid escape sequence                           |
// | 10008 | `\x` without two hexadecimal digits               |
// | 10014 | Unterminated block comment                        |
// | 10015 | `/*` inside a block comment (a warning)           |
// | 10016 | Leading zero in an integer literal                |
// | 10017 | The language that this front end implements (a note) |
// | 10018 | Misplaced `#language` directive                   |
// | 10019 | Infix operator run                                |
// | 10020 | Unmatched closing bracket                         |
// | 10021 | Unclosed bracket                                  |
// | 10022 | Unmatched angle bracket                           |
// | 10023 | Missing digits in an integer literal              |
// | 10024 | Unknown directive                                 |
// | 15102 | Expected a word in a directive                    |
// | 15103 | Unexpected tokens after a directive               |
// | 15207 | Unknown language version                          |
// | 15208 | Unknown language                                  |
// | 39999 | Invalid floating-point literal                    |
//

#include "slang-remastered/front-end-unit-test/unit-test-support.h"
#include "slang-remastered/front-end/lexer/slang-remastered-lexer.h"
#include "unit-test/slang-unit-test.h"

using namespace SlangRemastered;
using namespace SlangRemasteredUnitTest;
using Slang::PathInfo;

namespace
{

//
// # Rendering a Token List
//

/// A text that the lexer has lexed, with everything that owns a part of the result.
///
/// The source manager decodes a text as UTF-16 when the text has an even number of bytes
/// and holds a NUL byte, so the lexer receives a text with a NUL byte as it is written
/// only when the text has an odd number of bytes.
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

/// Render the tokens of `text`, each as `appendLexeme` writes its raw lexeme, with a
/// space between two tokens, and without the end-of-source-unit token.
///
String renderTokens(UnownedStringSlice text)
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

/// Render the tokens of `lexed` with their trivia: each token as the kinds of its leading
/// trivia, its raw lexeme, and the kinds of its trailing trivia, with a space between two
/// tokens. The end-of-source-unit token is included.
///
String renderTokensWithTrivia(const LexedText& lexed)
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

/// Render the tokens of `text` with their trivia, lexed as a plain source file.
///
String renderTokensWithTrivia(UnownedStringSlice text)
{
    return renderTokensWithTrivia(LexedText(text));
}

/// Render the flags of the tokens of `text`: each token as its spelling, a colon, and a
/// letter for each of its flags, in the order `p` for `PrecededBySpace`, `f` for
/// `FollowedBySpace`, `F` for `FirstOnLine` and `L` for `LastOnLine`. The
/// end-of-source-unit token is left out.
///
String renderFlags(UnownedStringSlice text)
{
    const LexedText lexed(text);
    StringBuilder builder;
    for (const Token& token : lexed.getTokensBeforeEnd())
    {
        if (builder.getLength() > 0)
            builder.appendChar(' ');
        builder.append(token.getSpelling());
        builder.appendChar(':');
        if (token.hasFlag(TokenFlag::PrecededBySpace))
            builder.appendChar('p');
        if (token.hasFlag(TokenFlag::FollowedBySpace))
            builder.appendChar('f');
        if (token.hasFlag(TokenFlag::FirstOnLine))
            builder.appendChar('F');
        if (token.hasFlag(TokenFlag::LastOnLine))
            builder.appendChar('L');
    }
    return builder.produceString();
}

/// Render the fixities of the operator tokens of `text`: each operator token as its
/// spelling, a colon, and its fixity. Every other token is left out, and the function
/// returns `fixity on a token that is no operator` when such a token has a fixity.
///
String renderFixities(UnownedStringSlice text)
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

/// Render the bracket structure of `text`: each token as its spelling, an `@`, and its
/// depth, followed for a matched bracket by `=` and the index of its match. The
/// end-of-source-unit token is left out.
///
String renderBrackets(UnownedStringSlice text)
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

/// Get the diagnostic IDs of the diagnostics that the lexer reports for `text`, lexed
/// as a plain source file.
///
String getDiagnosticIDsOfText(UnownedStringSlice text)
{
    return getDiagnosticIDs(LexedText(text).sink);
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

} // namespace

//
// # Trivia and Tokens With Trivia
//

// The test `lexerAttachesTriviaToTokens` checks that each trivia lexeme is leading or
// trailing trivia of the token that the section "Associating Trivia With Tokens" gives
// it to.
//
SLANG_UNIT_TEST(lexerAttachesTriviaToTokens, NoRenderApi)
{
    // Trivia on the line of a token, after the token, trail it.
    //
    SLANG_CHECK_RENDERING(renderTokensWithTrivia, "", "[]EndOfSourceUnit()[]");
    SLANG_CHECK_RENDERING(
        renderTokensWithTrivia,
        "a b",
        "[]Identifier(a)[HorizontalSpace] []Identifier(b)[] []EndOfSourceUnit()[]");

    // The trailing trivia of a token end with the line break that ends its line, and the
    // trivia of the next line lead the next token.
    //
    SLANG_CHECK_RENDERING(
        renderTokensWithTrivia,
        "a // c\n  b",
        "[]Identifier(a)[HorizontalSpace,LineComment,LineBreak] "
        "[HorizontalSpace]Identifier(b)[] []EndOfSourceUnit()[]");
    SLANG_CHECK_RENDERING(
        renderTokensWithTrivia,
        "a\n\n// x\nb",
        "[]Identifier(a)[LineBreak] [LineBreak,LineComment,LineBreak]Identifier(b)[] "
        "[]EndOfSourceUnit()[]");

    // A block comment that holds a line break is one lexeme, and no line break lexeme, so
    // the trailing trivia go on after it.
    //
    SLANG_CHECK_RENDERING(
        renderTokensWithTrivia,
        "a /* c\n */ b",
        "[]Identifier(a)[HorizontalSpace,BlockComment,HorizontalSpace] []Identifier(b)[] "
        "[]EndOfSourceUnit()[]");

    // The trivia after the last token's line lead the end-of-source-unit token.
    //
    SLANG_CHECK_RENDERING(
        renderTokensWithTrivia,
        " // only\n",
        "[HorizontalSpace,LineComment,LineBreak]EndOfSourceUnit()[]");
    SLANG_CHECK_RENDERING(
        renderTokensWithTrivia,
        "a // c",
        "[]Identifier(a)[HorizontalSpace,LineComment] []EndOfSourceUnit()[]");
}

// The test `lexerScansWhitespaceAndComments` checks the kind and the extent of each
// whitespace and comment lexeme, and the diagnostics about block comments.
//
SLANG_UNIT_TEST(lexerScansWhitespaceAndComments, NoRenderApi)
{
    // A line feed, a carriage return, and a carriage return with a line feed are one line
    // break each, and a line feed with a carriage return after it is two.
    //
    SLANG_CHECK_RENDERING(
        renderTokensWithTrivia,
        "\n\r\r\n",
        "[LineBreak,LineBreak,LineBreak]EndOfSourceUnit()[]");

    // A run of spaces and horizontal tabs is one lexeme.
    //
    SLANG_CHECK_RENDERING(renderTokensWithTrivia, " \t ", "[HorizontalSpace]EndOfSourceUnit()[]");

    // Exactly three slashes begin a documentation line comment.
    //
    SLANG_CHECK_RENDERING(
        renderTokensWithTrivia,
        "//a\n///b\n////c",
        "[LineComment,LineBreak,DocLineComment,LineBreak,LineComment]EndOfSourceUnit()[]");

    // `/**/` and a comment that begins with `/***` are ordinary block comments.
    //
    SLANG_CHECK_RENDERING(
        renderTokensWithTrivia,
        "/**//** d *//*** e *//* f */",
        "[BlockComment,DocBlockComment,BlockComment,BlockComment]EndOfSourceUnit()[]");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, "/**//** d *//*** e *//* f */", "");

    // A comment wins over the operators `/` and `/=`.
    //
    SLANG_CHECK_RENDERING(
        renderTokens,
        "a//=b\nc/*=*/d",
        "Identifier(a) Identifier(c) Identifier(d)");

    // Block comments do not nest, so the lexer warns about a `/*` inside one, unless its
    // asterisk begins the `*/` that ends the comment. A block comment that is left open
    // covers the rest of the text.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, "/* /* */", "10015");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, "/* a /*/", "");
    SLANG_CHECK_RENDERING(
        renderTokensWithTrivia,
        "/*/*/a",
        "[BlockComment]Identifier(a)[] []EndOfSourceUnit()[]");
    SLANG_CHECK_RENDERING(renderTokensWithTrivia, "/* a\nb", "[BlockComment!]EndOfSourceUnit()[]");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, "/* a\nb", "10014");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, "/*/", "10014");
}

//
// # Tokens
//

// The test `lexerScansIdentifiers` checks that the lexer tells an identifier from the
// punctuation `_`.
//
SLANG_UNIT_TEST(lexerScansIdentifiers, NoRenderApi)
{
    // An identifier is a letter or an underscore, and then letters, digits, and
    // underscores.
    //
    SLANG_CHECK_RENDERING(
        renderTokens,
        "a a1 _a __ _1 Ab_9",
        "Identifier(a) Identifier(a1) Identifier(_a) Identifier(__) Identifier(_1) "
        "Identifier(Ab_9)");

    // A lone underscore is punctuation, and not an identifier.
    //
    SLANG_CHECK_RENDERING(
        renderTokens,
        "_ _._",
        "Underscore(_) Underscore(_) Dot(.) Underscore(_)");
}

// The test `lexerScansPunctuationAndOperators` checks that each spelling of the
// productions `Punctuation` and `Operator` makes a token of its kind, and that the
// longest spelling wins.
//
SLANG_UNIT_TEST(lexerScansPunctuationAndOperators, NoRenderApi)
{
    // The three checks hold every spelling of the two productions but the angle brackets
    // and the underscore, which other tests cover.
    //
    SLANG_CHECK_RENDERING(
        renderTokens,
        "( ) [ ] { } ; : , . -> => @ = ? $ $$",
        "OpenParenthesis(() CloseParenthesis()) OpenSquareBracket([) CloseSquareBracket(]) "
        "OpenCurlyBrace({) CloseCurlyBrace(}) Semicolon(;) Colon(:) Comma(,) Dot(.) Arrow(->) "
        "DoubleArrow(=>) At(@) Equals(=) QuestionMark(?) Dollar($) DollarDollar($$)");
    SLANG_CHECK_RENDERING(
        renderTokens,
        "+ - * / % ! ~ & | ^ < > <= >= == != && || << >> ++ --",
        "Plus(+) Minus(-) Asterisk(*) Slash(/) Percent(%) ExclamationMark(!) Tilde(~) "
        "Ampersand(&) Pipe(|) Caret(^) LessThan(<) GreaterThan(>) LessThanEquals(<=) "
        "GreaterThanEquals(>=) EqualsEquals(==) ExclamationMarkEquals(!=) "
        "AmpersandAmpersand(&&) PipePipe(||) LessThanLessThan(<<) GreaterThanGreaterThan(>>) "
        "PlusPlus(++) MinusMinus(--)");
    SLANG_CHECK_RENDERING(
        renderTokens,
        "+= -= *= /= %= &= |= ^= <<= >>=",
        "PlusEquals(+=) MinusEquals(-=) AsteriskEquals(*=) SlashEquals(/=) PercentEquals(%=) "
        "AmpersandEquals(&=) PipeEquals(|=) CaretEquals(^=) LessThanLessThanEquals(<<=) "
        "GreaterThanGreaterThanEquals(>>=)");

    // The longest spelling wins, and a spelling that is not in the grammar is several
    // tokens.
    //
    SLANG_CHECK_RENDERING(renderTokens, "::", "Colon(:) Colon(:)");
    SLANG_CHECK_RENDERING(renderTokens, "...", "Dot(.) Dot(.) Dot(.)");
    SLANG_CHECK_RENDERING(renderTokens, "$$$", "DollarDollar($$) Dollar($)");
    SLANG_CHECK_RENDERING(
        renderTokens,
        "a --- b",
        "Identifier(a) MinusMinus(--) Minus(-) Identifier(b)");
    SLANG_CHECK_RENDERING(
        renderTokens,
        "a === b",
        "Identifier(a) EqualsEquals(==) Equals(=) Identifier(b)");
}

// The test `lexerScansNumericLiterals` checks the kind and the extent of numeric
// literals of each radix, and that each error in the form of a numeric literal makes
// one malformed literal with one diagnostic.
//
SLANG_UNIT_TEST(lexerScansNumericLiterals, NoRenderApi)
{
    // The well-formed integer and floating-point literals of each radix, with digit
    // separators and with suffixes.
    //
    SLANG_CHECK_RENDERING(
        renderTokens,
        "0 1_000 0u 1_u 0xFF 0Xff_u 0b101 0B1_0 12ull",
        "IntegerLiteral(0) IntegerLiteral(1_000) IntegerLiteral(0u) IntegerLiteral(1_u) "
        "IntegerLiteral(0xFF) IntegerLiteral(0Xff_u) IntegerLiteral(0b101) IntegerLiteral(0B1_0) "
        "IntegerLiteral(12ull)");
    SLANG_CHECK_RENDERING(
        renderTokens,
        "1.5 1.5e3 1e4 1E+4 1e-4f 01.5 1.0f 1_0.0_1 0x1p3 0x1.8p-1 0X1P3f",
        "FloatingPointLiteral(1.5) FloatingPointLiteral(1.5e3) FloatingPointLiteral(1e4) "
        "FloatingPointLiteral(1E+4) FloatingPointLiteral(1e-4f) FloatingPointLiteral(01.5) "
        "FloatingPointLiteral(1.0f) FloatingPointLiteral(1_0.0_1) FloatingPointLiteral(0x1p3) "
        "FloatingPointLiteral(0x1.8p-1) FloatingPointLiteral(0X1P3f)");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfText,
        "0 1_000 0u 1_u 0xFF 0Xff_u 0b101 12ull 1.5e3 1E+4 01.5 0x1.8p-1",
        "");

    // A point is part of a literal only when a digit follows it, and in a hexadecimal
    // literal only when a binary exponent follows the fraction.
    //
    SLANG_CHECK_RENDERING(renderTokens, "1.f", "IntegerLiteral(1) Dot(.) Identifier(f)");
    SLANG_CHECK_RENDERING(renderTokens, "1.e4", "IntegerLiteral(1) Dot(.) Identifier(e4)");
    SLANG_CHECK_RENDERING(renderTokens, ".5", "Dot(.) IntegerLiteral(5)");
    SLANG_CHECK_RENDERING(
        renderTokens,
        "1.2.3",
        "FloatingPointLiteral(1.2) Dot(.) IntegerLiteral(3)");
    SLANG_CHECK_RENDERING(
        renderTokens,
        "1..2",
        "IntegerLiteral(1) Dot(.) Dot(.) IntegerLiteral(2)");
    SLANG_CHECK_RENDERING(renderTokens, "0xFF.abs", "IntegerLiteral(0xFF) Dot(.) Identifier(abs)");

    // The language has no octal literals.
    //
    SLANG_CHECK_RENDERING(
        renderTokens,
        "00 007 0_1",
        "IntegerLiteral!(00) IntegerLiteral!(007) IntegerLiteral!(0_1)");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, "00 007 0_1", "10016 10016 10016");

    // An exponent without digits makes one malformed literal.
    //
    SLANG_CHECK_RENDERING(
        renderTokens,
        "1e 1e+x 1ex 1e_1 0x1p 1.5e-",
        "FloatingPointLiteral!(1e) FloatingPointLiteral!(1e+x) FloatingPointLiteral!(1ex) "
        "FloatingPointLiteral!(1e_1) FloatingPointLiteral!(0x1p) FloatingPointLiteral!(1.5e-)");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfText,
        "1e 1e+x 1ex 1e_1 0x1p",
        "39999 39999 39999 39999 39999");

    // A radix specifier commits the scanner to its radix: a radix specifier without a
    // digit of its radix after it, and a binary literal with another decimal digit, are
    // one malformed literal each.
    //
    SLANG_CHECK_RENDERING(
        renderTokens,
        "0x 0xg 0x_1 0b 0b_ 0b2 0b12",
        "IntegerLiteral!(0x) IntegerLiteral!(0xg) IntegerLiteral!(0x_1) IntegerLiteral!(0b) "
        "IntegerLiteral!(0b_) IntegerLiteral!(0b2) IntegerLiteral!(0b12)");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfText,
        "0x 0xg 0x_1 0b 0b_ 0b2 0b12",
        "10023 10023 10023 10023 10023 10003 10003");
}

// The test `lexerScansTextLiterals` checks the extent of string and character literals,
// and that each error in the form of a text literal makes the literal malformed and is
// reported.
//
SLANG_UNIT_TEST(lexerScansTextLiterals, NoRenderApi)
{
    // The well-formed literals, with an escape sequence of each form.
    //
    SLANG_CHECK_RENDERING(
        renderTokens,
        R"("" "abc" "a\n\r\t\0\\\'\"\x41\u{1F600}" "it's")",
        R"(StringLiteral("") StringLiteral("abc") StringLiteral("a\n\r\t\0\\\'\"\x41\u{1F600}") )"
        R"(StringLiteral("it's"))");
    SLANG_CHECK_RENDERING(
        renderTokens,
        R"('a' '\n' '\'' '"' '\u{41}')",
        R"(CharacterLiteral('a') CharacterLiteral('\n') CharacterLiteral('\'') )"
        R"(CharacterLiteral('"') CharacterLiteral('\u{41}'))");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfText,
        R"("a\n\r\t\0\\\'\"\x41\u{1F600}" 'a' '\n' '\'' '\u{41}')",
        "");

    // A character outside ASCII is one item of a character literal.
    //
    SLANG_CHECK_RENDERING(renderTokens, "'\xC3\xA9'", "CharacterLiteral('\xC3\xA9')");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, "'\xC3\xA9' \"\xC3\xA9\"", "");

    // A text literal ends with its line.
    //
    SLANG_CHECK_RENDERING(renderTokens, "\"abc", "StringLiteral!(\"abc)");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, "\"abc", "10004");
    SLANG_CHECK_RENDERING(renderTokens, "\"abc\nd", "StringLiteral!(\"abc) Identifier(d)");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, "\"abc\nd", "10005");
    SLANG_CHECK_RENDERING(renderTokens, "\"abc\\\nd", "StringLiteral!(\"abc\\) Identifier(d)");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, "\"abc\\\nd", "10007 10005");

    // An escape sequence that is not well formed is part of its literal.
    //
    SLANG_CHECK_RENDERING(renderTokens, R"("\q" x)", R"(StringLiteral!("\q") Identifier(x))");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, R"("\q")", "10007");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, R"("\x4")", "10008");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfText,
        R"("\u{}" "\u{12" "\u12" "\u{110000}" "\u{D800}" "\u{123456789}")",
        "10007 10007 10007 10007 10007 10007");
    SLANG_CHECK_RENDERING(renderTokens, R"("\u{12" x)", R"(StringLiteral!("\u{12") Identifier(x))");

    // The digits of a `\u` escape sequence may begin with any number of zeros.
    //
    SLANG_CHECK_RENDERING(renderTokens, R"("\u{000000041}")", R"(StringLiteral("\u{000000041}"))");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, R"("\u{000000041}")", "");

    // A `\x` escape sequence that the end of the text cuts short is malformed, and the
    // literal ends with the text.
    //
    SLANG_CHECK_RENDERING(renderTokens, "\"\\x", "StringLiteral!(\"\\x)");
    SLANG_CHECK_RENDERING(renderTokens, "\"\\x4", "StringLiteral!(\"\\x4)");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, "\"\\x", "10008 10004");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, "\"\\x4", "10008 10004");

    // A character literal holds exactly one item.
    //
    SLANG_CHECK_RENDERING(renderTokens, "'' 'ab'", "CharacterLiteral!('') CharacterLiteral!('ab')");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, "'' 'ab'", "10001 10001");
}

// The test `lexerReportsCharactersThatBeginNoLexeme` checks the extent of an invalid
// token, and that the lexer reports it.
//
SLANG_UNIT_TEST(lexerReportsCharactersThatBeginNoLexeme, NoRenderApi)
{
    // Each character that begins no lexeme is an invalid token of its own.
    //
    SLANG_CHECK_RENDERING(
        renderTokens,
        "a\\`b",
        "Identifier(a) Invalid!(\\) Invalid!(`) Identifier(b)");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, "a\\`b", "10000 10000");

    // A character outside ASCII is one invalid token, however many bytes it has.
    //
    SLANG_CHECK_RENDERING(renderTokens, "\xC3\xA9", "Invalid!(\xC3\xA9)");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, "\xC3\xA9", "10000");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, "a\0b", "10000");

    // The language has no preprocessor, so a `#` is an error where it does not begin the
    // language directive. The invalid token of a `#` extends over an identifier that
    // follows it directly, and over nothing else.
    //
    SLANG_CHECK_RENDERING(
        renderTokens,
        "# #include x",
        "Invalid!(#) Invalid!(#include) Identifier(x)");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, "# #include x", "10000 10024");
    SLANG_CHECK_RENDERING(renderTokens, "#1 #_a", "Invalid!(#) IntegerLiteral(1) Invalid!(#_a)");
}

// The test `lexerReportsIllFormedUTF8` checks that the lexer reports each sequence of
// bytes that is not well-formed UTF-8 once, wherever it stands, and that a lexeme that
// holds such bytes is malformed.
//
SLANG_UNIT_TEST(lexerReportsIllFormedUTF8, NoRenderApi)
{
    // Bytes that encode no character are an error wherever they stand, and the lexer
    // reports each sequence of them once: between tokens, in a comment, and in a text
    // literal.
    //
    SLANG_CHECK_RENDERING(
        renderTokens,
        "a\xFF"
        "b",
        "Identifier(a) Invalid!(\xFF) Identifier(b)");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfText,
        "a\xFF"
        "b",
        "10006");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfText,
        "// \xFF\n/* \xC3 */ \"\xE2\x82\"",
        "10006 10006 10006");

    // A lexeme that holds such bytes is malformed, whatever its kind.
    //
    SLANG_CHECK_RENDERING(renderTokens, "\"\xE2\x82\"", "StringLiteral!(\"\xE2\x82\")");
    SLANG_CHECK_RENDERING(
        renderTokensWithTrivia,
        "// \xFF\na",
        "[LineComment!,LineBreak]Identifier(a)[] []EndOfSourceUnit()[]");

    // A surrogate is not well formed. Its three bytes are one sequence.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, "// \xED\xA0\x80", "10006");

    // An encoding that is longer than it needs to be is not well formed. The byte 0xC0
    // begins no encoding, so it is a sequence of its own, as is the continuation byte
    // after it.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, "// \xC0\x80", "10006 10006");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, "// \xE0\x80\x80", "10006");
}

// The test `lexerStopsReportingAfterManyErrors` checks that every phase of the lexer
// stops reporting to a sink that holds more than 100 errors, and still returns the
// whole token list.
//
SLANG_UNIT_TEST(lexerStopsReportingAfterManyErrors, NoRenderApi)
{
    // The lexer reports no further lexical diagnostic to a sink that holds more than 100
    // errors, so 200 errors of one kind leave 101 errors in the sink. Each of the three
    // texts has its errors in another phase: scanning, bracket matching, and the
    // assignment of operator fixity.
    //
    static const char* const kTextsWithOneError[] = {"`", ")", "a*-b "};
    for (const char* textWithOneError : kTextsWithOneError)
    {
        StringBuilder text;
        for (int count = 0; count < 200; ++count)
            text.append(textWithOneError);
        LexedText lexed(text.getUnownedSlice());
        SLANG_CHECK(lexed.sink.getErrorCount() == 101);
        SLANG_CHECK(doesTokenListReproduce(text.getUnownedSlice()));
    }
}

//
// # The Language Directive
//

// The test `lexerScansLanguageDirective` checks where a `#language` is the language
// directive, the extent of the directive, and the diagnostics about its words and about
// the rest of its line.
//
SLANG_UNIT_TEST(lexerScansLanguageDirective, NoRenderApi)
{
    // A well-formed directive is one token, which extends to the end of its second word.
    // Blank lines and line comments may precede it, and a comment may follow it.
    //
    SLANG_CHECK_RENDERING(
        renderTokens,
        "#language slang remastered\nx",
        "LanguageDirective(#language slang remastered) Identifier(x)");
    SLANG_CHECK_RENDERING(
        renderTokensWithTrivia,
        "// c\n\n#language  slang\tremastered // ok\n",
        "[LineComment,LineBreak,LineBreak]LanguageDirective(#language  slang\tremastered)"
        "[HorizontalSpace,LineComment,LineBreak] []EndOfSourceUnit()[]");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfText,
        "// c\n\n#language  slang\tremastered // ok\n",
        "");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, "#language slang remastered", "");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, "#language slang remastered /// doc", "");

    // A directive that names another language or version gets an error and a note.
    //
    SLANG_CHECK_RENDERING(
        renderTokens,
        "#language slang 2026",
        "LanguageDirective!(#language slang 2026)");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, "#language slang 2026", "15207 10017");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, "#language hlsl", "15208 10017");

    // A directive needs both words, and nothing but a line comment after them.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, "#language", "15102");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, "#language slang\n", "15102");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, "#language slang remastered extra", "15103");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, "#language slang remastered ;", "15103");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, "#language hlsl 2026 extra", "15208 10017 15103");
    SLANG_CHECK_RENDERING(
        renderTokens,
        "#language slang remastered;",
        "LanguageDirective!(#language slang remastered) Semicolon(;)");

    // A `#language` that does not begin the language-directive line is misplaced.
    //
    SLANG_CHECK_RENDERING(
        renderTokens,
        " #language slang remastered",
        "Invalid!(#language) Identifier(slang) Identifier(remastered)");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, " #language slang remastered", "10018");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, "x\n#language slang remastered", "10018");

    // The source manager removes the byte-order mark of a file, so a second one is a
    // character of the source unit. It is an invalid token, and the `#language` after it
    // does not begin the language-directive line.
    //
    SLANG_CHECK_RENDERING(
        renderTokens,
        "\xEF\xBB\xBF\xEF\xBB\xBF#language slang remastered",
        "Invalid!(\xEF\xBB\xBF) Invalid!(#language) Identifier(slang) Identifier(remastered)");

    // A longer word that begins with `language` is not the name of the directive.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, "#languages", "10024");
}

//
// # Spacing
//

// The test `lexerRecordsSpaceAroundTokens` checks the four flags of a token against the
// definitions of the section "Spacing".
//
SLANG_UNIT_TEST(lexerRecordsSpaceAroundTokens, NoRenderApi)
{
    // A token is preceded or followed by space when trivia stand there, and the first
    // and the last token of a code block count as preceded and as followed by space.
    //
    SLANG_CHECK_RENDERING(renderFlags, "a + b", "a:pfF +:pf b:pfL");
    SLANG_CHECK_RENDERING(renderFlags, "a+b", "a:pF +: b:fL");
    SLANG_CHECK_RENDERING(renderFlags, "(a)", "(:pF a: ):fL");

    // A comment counts as space.
    //
    SLANG_CHECK_RENDERING(renderFlags, "a/**/b", "a:pfF b:pfL");

    // The first and the last token of a line.
    //
    SLANG_CHECK_RENDERING(renderFlags, "a\nb c\n\nd", "a:pfFL b:pfF c:pfL d:pfFL");
    SLANG_CHECK_RENDERING(renderFlags, "a // c\nb", "a:pfFL b:pfFL");

    // A line break inside a block comment ends no line.
    //
    SLANG_CHECK_RENDERING(renderFlags, "a /*\n*/ b", "a:pfF b:pfL");

    // The end of a code block ends a line, so the last token of a source file is the
    // last token on its line, and the end-of-source-unit token is on a line of its own,
    // whether or not the file ends with a line break.
    //
    const TokenFlags allFlags = TokenFlag::PrecededBySpace | TokenFlag::FollowedBySpace |
                                TokenFlag::FirstOnLine | TokenFlag::LastOnLine;
    {
        const LexedText lexed(UnownedStringSlice::fromLiteral("a"));
        SLANG_CHECK(lexed.tokenList.tokens[0].hasFlag(TokenFlag::LastOnLine));
        SLANG_CHECK(lexed.tokenList.tokens[1].flags == allFlags);
    }
    {
        const LexedText lexed(UnownedStringSlice::fromLiteral("a\n"));
        SLANG_CHECK(lexed.tokenList.tokens[0].hasFlag(TokenFlag::LastOnLine));
        SLANG_CHECK(lexed.tokenList.tokens[1].flags == allFlags);
    }
}

// The test `lexerSetsLineStartsBySpecificationLineBreaks` checks that the source manager
// reports the line of a token by the line breaks that the specification defines.
//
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

// The test `lexerMatchesBrackets` checks the match and the depth of each token, for
// brackets that are paired and for brackets without a match.
//
SLANG_UNIT_TEST(lexerMatchesBrackets, NoRenderApi)
{
    // Each bracket of a pair gives the index of the other, and a token inside a pair is
    // one deeper than the brackets of the pair.
    //
    SLANG_CHECK_RENDERING(
        renderBrackets,
        "f(a[1]){}",
        "f@0 (@0=6 a@1 [@1=5 1@2 ]@1=3 )@0=1 {@0=8 }@0=7");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, "f(a[1]){}", "");

    // A closing bracket that matches no open bracket, and an opening bracket that is never
    // closed, have no match and do not count toward the depth.
    //
    SLANG_CHECK_RENDERING(renderBrackets, "(]a)", "(@0=3 ]@1 a@1 )@0=0");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, "(]a)", "10020");
    SLANG_CHECK_RENDERING(renderBrackets, "([a)", "(@0=3 [@1 a@1 )@0=0");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, "([a)", "10021");
    SLANG_CHECK_RENDERING(renderBrackets, "{ a", "{@0 a@0");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, "{ a", "10021");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, ")", "10020");
}

// The test `lexerClassifiesAngleBrackets` checks which `<` and `>` on one line are angle
// brackets, and that an angle bracket without a match is reported and is an operator
// again.
//
SLANG_UNIT_TEST(lexerClassifiesAngleBrackets, NoRenderApi)
{
    // An angle bracket touches what it encloses, and a `<` or a `>` with space on both
    // sides is a comparison operator.
    //
    SLANG_CHECK_RENDERING(
        renderTokens,
        "vector<float, 3>",
        "Identifier(vector) OpenAngleBracket(<) Identifier(float) Comma(,) IntegerLiteral(3) "
        "CloseAngleBracket(>)");
    SLANG_CHECK_RENDERING(
        renderBrackets,
        "vector<float, 3>",
        "vector@0 <@0=5 float@1 ,@1 3@1 >@0=1");
    SLANG_CHECK_RENDERING(
        renderTokens,
        "a < b > c",
        "Identifier(a) LessThan(<) Identifier(b) GreaterThan(>) Identifier(c)");
    SLANG_CHECK_RENDERING(
        renderTokens,
        "Foo<N > 1>",
        "Identifier(Foo) OpenAngleBracket(<) Identifier(N) GreaterThan(>) IntegerLiteral(1) "
        "CloseAngleBracket(>)");
    SLANG_CHECK_RENDERING(
        renderTokens,
        "Foo< int >",
        "Identifier(Foo) LessThan(<) Identifier(int) GreaterThan(>)");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfText,
        "vector<float, 3> a < b > c Foo<N > 1> Foo< int >",
        "");

    // An angle bracket without a match is an error, and an operator again.
    //
    SLANG_CHECK_RENDERING(renderTokens, "a<b", "Identifier(a) LessThan(<) Identifier(b)");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, "a<b", "10022");
    SLANG_CHECK_RENDERING(renderTokens, "a> b", "Identifier(a) GreaterThan(>) Identifier(b)");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, "a> b", "10022");
    SLANG_CHECK_RENDERING(renderBrackets, "(a<b)", "(@0=4 a@1 <@1 b@1 )@0=0");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, "(a<b)", "10022");
}

// The test `lexerSplitsClosingAngleBrackets` checks where the lexer splits a closing
// angle bracket off a token that begins with `>`, and what each part of the token keeps
// of its trivia, its flags and its source location.
//
SLANG_UNIT_TEST(lexerSplitsClosingAngleBrackets, NoRenderApi)
{
    // Where an angle bracket is innermost, each `>` that a token begins with closes one.
    //
    SLANG_CHECK_RENDERING(
        renderTokens,
        "Foo<Bar<int>>",
        "Identifier(Foo) OpenAngleBracket(<) Identifier(Bar) OpenAngleBracket(<) Identifier(int) "
        "CloseAngleBracket(>) CloseAngleBracket(>)");
    SLANG_CHECK_RENDERING(
        renderBrackets,
        "A<B<C<int>>>",
        "A@0 <@0=9 B@1 <@1=8 C@2 <@2=7 int@3 >@2=5 >@1=3 >@0=1");
    SLANG_CHECK_RENDERING(
        renderTokens,
        "Foo<int>= x",
        "Identifier(Foo) OpenAngleBracket(<) Identifier(int) CloseAngleBracket(>) Equals(=) "
        "Identifier(x)");
    SLANG_CHECK_RENDERING(
        renderTokens,
        "A<B<int>>= x",
        "Identifier(A) OpenAngleBracket(<) Identifier(B) OpenAngleBracket(<) Identifier(int) "
        "CloseAngleBracket(>) CloseAngleBracket(>) Equals(=) Identifier(x)");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfText,
        "Foo<Bar<int>> A<B<C<int>>> Foo<int>= x A<B<int>>= x",
        "");

    // A token that begins with `>` is split only where an angle bracket is innermost and
    // no space precedes the token.
    //
    SLANG_CHECK_RENDERING(
        renderTokens,
        "a>>b",
        "Identifier(a) GreaterThanGreaterThan(>>) Identifier(b)");
    SLANG_CHECK_RENDERING(
        renderTokens,
        "a >= b",
        "Identifier(a) GreaterThanEquals(>=) Identifier(b)");
    SLANG_CHECK_RENDERING(
        renderTokens,
        "A<N >> 1>",
        "Identifier(A) OpenAngleBracket(<) Identifier(N) GreaterThanGreaterThan(>>) "
        "IntegerLiteral(1) CloseAngleBracket(>)");
    SLANG_CHECK_RENDERING(
        renderTokens,
        "A<(a>>b)>",
        "Identifier(A) OpenAngleBracket(<) OpenParenthesis(() Identifier(a) "
        "GreaterThanGreaterThan(>>) Identifier(b) CloseParenthesis()) CloseAngleBracket(>)");

    // The characters after a closing angle bracket that the lexer split off are lexed
    // again. The `=` that is left of a `>=` therefore joins an `=` after it, and the `>`
    // that is left of a `>>` joins a `>` or an `=` after it where no angle bracket is
    // innermost any more.
    //
    SLANG_CHECK_RENDERING(
        renderTokens,
        "A<B>==c",
        "Identifier(A) OpenAngleBracket(<) Identifier(B) CloseAngleBracket(>) EqualsEquals(==) "
        "Identifier(c)");
    SLANG_CHECK_RENDERING(
        renderTokens,
        "A<B<C>>==d",
        "Identifier(A) OpenAngleBracket(<) Identifier(B) OpenAngleBracket(<) Identifier(C) "
        "CloseAngleBracket(>) CloseAngleBracket(>) EqualsEquals(==) Identifier(d)");
    SLANG_CHECK_RENDERING(
        renderTokens,
        "A<B>>=c",
        "Identifier(A) OpenAngleBracket(<) Identifier(B) CloseAngleBracket(>) "
        "GreaterThanEquals(>=) Identifier(c)");
    SLANG_CHECK_RENDERING(
        renderTokens,
        "A<B>>>c",
        "Identifier(A) OpenAngleBracket(<) Identifier(B) CloseAngleBracket(>) "
        "GreaterThanGreaterThan(>>) Identifier(c)");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, "A<B>==c A<B<C>>==d A<B>>=c A<B>>>c", "");

    // The token after the closing angle bracket has the trivia that follow it, and the
    // flags that describe what is after it.
    //
    SLANG_CHECK_RENDERING(
        renderTokensWithTrivia,
        "A<B<int>> x",
        "[]Identifier(A)[] []OpenAngleBracket(<)[] []Identifier(B)[] []OpenAngleBracket(<)[] "
        "[]Identifier(int)[] []CloseAngleBracket(>)[] "
        "[]CloseAngleBracket(>)[HorizontalSpace] []Identifier(x)[] []EndOfSourceUnit()[]");
    SLANG_CHECK_RENDERING(renderFlags, "A<B<int>> x", "A:pF <: B: <: int: >: >:f x:pfL");

    // The closing angle bracket keeps the leading trivia of the token, and the flags
    // that describe what is before the token. A token that is the first on its line is
    // split although space precedes it.
    //
    SLANG_CHECK_RENDERING(
        renderTokensWithTrivia,
        "A<B<int\n  >> x",
        "[]Identifier(A)[] []OpenAngleBracket(<)[] []Identifier(B)[] []OpenAngleBracket(<)[] "
        "[]Identifier(int)[LineBreak] [HorizontalSpace]CloseAngleBracket(>)[] "
        "[]CloseAngleBracket(>)[HorizontalSpace] []Identifier(x)[] []EndOfSourceUnit()[]");
    SLANG_CHECK_RENDERING(renderFlags, "A<B<int\n  >> x", "A:pF <: B: <: int:fL >:pF >:f x:pfL");
    SLANG_CHECK_RENDERING(
        renderTokens,
        "A<B\n>= c",
        "Identifier(A) OpenAngleBracket(<) Identifier(B) CloseAngleBracket(>) Equals(=) "
        "Identifier(c)");

    // The rest begins one byte after the closing angle bracket.
    //
    const LexedText lexed(UnownedStringSlice::fromLiteral("A<B<int>>"));
    const List<Token>& tokens = lexed.tokenList.tokens;
    SLANG_CHECK(tokens[6].loc == tokens[5].loc + 1);
}

// The test `lexerClassifiesAngleBracketsAcrossLines` checks the rules for a `<` that
// ends its line and for a `>` that begins its line.
//
SLANG_UNIT_TEST(lexerClassifiesAngleBracketsAcrossLines, NoRenderApi)
{
    // A `<` that ends its line opens when no space precedes it, and a `>` that begins its
    // line closes when an angle bracket is innermost.
    //
    SLANG_CHECK_RENDERING(
        renderTokens,
        "struct Cache<\n    Key,\n    Value\n> : ICache",
        "Identifier(struct) Identifier(Cache) OpenAngleBracket(<) Identifier(Key) Comma(,) "
        "Identifier(Value) CloseAngleBracket(>) Colon(:) Identifier(ICache)");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfText,
        "struct Cache<\n    Key,\n    Value\n> : ICache",
        "");
    SLANG_CHECK_RENDERING(renderTokens, "a <\nb", "Identifier(a) LessThan(<) Identifier(b)");
    SLANG_CHECK_RENDERING(renderTokens, "a\n> b", "Identifier(a) GreaterThan(>) Identifier(b)");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, "a <\nb\n> c", "");

    // A line break inside a block comment ends no line, so the `<` here does not end its
    // line, and is an operator.
    //
    SLANG_CHECK_RENDERING(
        renderTokens,
        "Foo</*\n*/T >",
        "Identifier(Foo) LessThan(<) Identifier(T) GreaterThan(>)");
}

//
// # Operator Fixity
//

// The test `lexerAssignsOperatorFixity` checks the fixity of operator tokens against the
// rules of the section "Operator Fixity", and that an infix run of several operators is
// reported.
//
SLANG_UNIT_TEST(lexerAssignsOperatorFixity, NoRenderApi)
{
    // A run that is separated on both sides or on neither is infix, one that is
    // separated only on the left is prefix, and one that is separated only on the right
    // is postfix.
    //
    SLANG_CHECK_RENDERING(renderFixities, "a + b", "+:infix");
    SLANG_CHECK_RENDERING(renderFixities, "a+b", "+:infix");
    SLANG_CHECK_RENDERING(renderFixities, "(a) +b", "+:prefix");
    SLANG_CHECK_RENDERING(renderFixities, "a+ b", "+:postfix");

    // An opening bracket, a `,`, a `;` and a `:` separate an operator on the left, and a
    // closing bracket and the same three separate it on the right.
    //
    SLANG_CHECK_RENDERING(
        renderFixities,
        "f(-y) a[-1] {-x} g(a,-b) c ? a :-b",
        "-:prefix -:prefix -:prefix -:prefix -:prefix");
    SLANG_CHECK_RENDERING(
        renderFixities,
        "i++; f(i++) a[i++] {i++} g(i++,b) c ? i++: b",
        "++:postfix ++:postfix ++:postfix ++:postfix ++:postfix ++:postfix");
    SLANG_CHECK_RENDERING(renderFixities, "x = -y", "-:prefix");
    SLANG_CHECK_RENDERING(renderFixities, "i++ + j", "++:postfix +:infix");

    // `=` and `?` are punctuation: they take no fixity, and they do not separate.
    //
    SLANG_CHECK_RENDERING(renderFixities, "x=-1", "-:infix");
    SLANG_CHECK_RENDERING(renderFixities, "c?-a:b", "-:infix");

    // The operators of a run take one fixity, and an infix run of several is an error.
    //
    SLANG_CHECK_RENDERING(renderFixities, "!!x", "!:prefix !:prefix");
    SLANG_CHECK_RENDERING(renderFixities, "-~x", "-:prefix ~:prefix");
    SLANG_CHECK_RENDERING(renderFixities, "p : T**", "*:postfix *:postfix");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, "!!x -~x p : T**", "");
    SLANG_CHECK_RENDERING(renderFixities, "a*-b", "*:infix -:infix");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, "a*-b", "10019");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfText, "a&&!b", "10019");
    SLANG_CHECK_RENDERING(renderFixities, "a * -b", "*:infix -:prefix");

    // A run that touches the operand before it and has a `.` after it is postfix.
    //
    SLANG_CHECK_RENDERING(renderFixities, "a!.b", "!:postfix");
    SLANG_CHECK_RENDERING(renderFixities, "a! .b", "!:postfix");
    SLANG_CHECK_RENDERING(renderFixities, "a !.b", "!:prefix");

    // An angle bracket is not an operator, and it separates as any bracket does.
    //
    SLANG_CHECK_RENDERING(renderFixities, "A<T*>(x)", "*:postfix");
    SLANG_CHECK_RENDERING(renderFixities, "A<B<T*>>(x)", "*:postfix");
    SLANG_CHECK_RENDERING(renderFixities, "A<-1>", "-:prefix");
    SLANG_CHECK_RENDERING(renderFixities, "a < b", "<:infix");
    SLANG_CHECK_RENDERING(renderFixities, "Foo< int >", "<:postfix >:infix");
}

//
// # Documents With Code Blocks
//

// The test `lexerMakesDocumentTextTrivia` checks how the lexer treats a document with
// document text: which token gets the document text, that a code block ends a line and
// every lexeme, and that the two ends of a code block count as space.
//
SLANG_UNIT_TEST(lexerMakesDocumentTextTrivia, NoRenderApi)
{
    // The text outside the code blocks leads the token that follows it, and the end of a
    // code block ends a line. The two code blocks of the document are `A B` with its line
    // break, and `C` without the line break after it.
    //
    {
        List<CodeBlock> codeBlocks;
        codeBlocks.add(CodeBlock{6, 10});
        codeBlocks.add(CodeBlock{15, 16});
        LexedText lexed(UnownedStringSlice::fromLiteral("prose\nA B\nmore\nC\ntail"), codeBlocks);
        SLANG_CHECK(
            renderTokensWithTrivia(lexed) ==
            "[DocumentText]Identifier(A)[HorizontalSpace] []Identifier(B)[LineBreak] "
            "[DocumentText]Identifier(C)[] [DocumentText]EndOfSourceUnit()[]");

        // `C` is the only token of its code block, so it is the first and the last token
        // on its line, and it counts as followed by space although no trivia of its code
        // block follow it.
        //
        const Token& tokenC = lexed.tokenList.tokens[2];
        SLANG_CHECK(tokenC.hasFlag(TokenFlag::LastOnLine));
        SLANG_CHECK(tokenC.hasFlag(TokenFlag::FollowedBySpace));
        SLANG_CHECK(tokenC.hasFlag(TokenFlag::FirstOnLine));
        SLANG_CHECK(lexed.sourceManager.getHumaneLoc(tokenC.loc).line == 4);
    }

    // Two code blocks with no document text between them are still two code blocks: the
    // `+` that ends the first is followed by space, and the `b` that begins the second is
    // preceded by space and is the first token on its line.
    //
    {
        List<CodeBlock> codeBlocks;
        codeBlocks.add(CodeBlock{0, 2});
        codeBlocks.add(CodeBlock{2, 3});
        const LexedText lexed(UnownedStringSlice::fromLiteral("a+b"), codeBlocks);
        const List<Token>& tokens = lexed.tokenList.tokens;
        SLANG_CHECK(tokens[1].hasFlag(TokenFlag::FollowedBySpace));
        SLANG_CHECK(tokens[1].fixity == OperatorFixity::Postfix);
        SLANG_CHECK(tokens[2].hasFlag(TokenFlag::PrecededBySpace));
        SLANG_CHECK(tokens[2].hasFlag(TokenFlag::FirstOnLine));
    }

    // No lexeme crosses the end of its code block.
    //
    {
        List<CodeBlock> codeBlocks;
        codeBlocks.add(CodeBlock{0, 4});
        const LexedText lexed(UnownedStringSlice::fromLiteral("/* x */"), codeBlocks);
        SLANG_CHECK(
            renderTokensWithTrivia(lexed) == "[BlockComment!,DocumentText]EndOfSourceUnit()[]");
        SLANG_CHECK(getDiagnosticIDs(lexed.sink) == "10014");
    }

    // An escape sequence at the end of a code block does not take the digits that follow
    // it in the document text.
    //
    {
        List<CodeBlock> codeBlocks;
        codeBlocks.add(CodeBlock{0, 3});
        const LexedText lexed(UnownedStringSlice::fromLiteral("\"\\x41\""), codeBlocks);
        SLANG_CHECK(
            renderTokensWithTrivia(lexed) ==
            "[]StringLiteral!(\"\\x)[] [DocumentText]EndOfSourceUnit()[]");
    }
}

// The test `lexerProducesEveryLexemeKind` checks that the lexer produces a lexeme of
// each kind of the schema, so that a kind that nothing produces does not go unnoticed.
//
SLANG_UNIT_TEST(lexerProducesEveryLexemeKind, NoRenderApi)
{
    // The document has document text before its one code block, which holds a lexeme of
    // every other kind.
    //
    const UnownedStringSlice text =
        UnownedStringSlice::fromLiteral("prose\n"
                                        "#language slang remastered\n"
                                        "// c\n/// d\n/* c */ /** d */\t\n"
                                        "a 1 1.5 \"s\" 'c' _ ` A<B>\n"
                                        "( ) [ ] { } ; : , . -> => @ = ? $ $$\n"
                                        "+ - * / % ! ~ & | ^ < > <= >= == != && || << >> ++ --\n"
                                        "+= -= *= /= %= &= |= ^= <<= >>=\n");
    List<CodeBlock> codeBlocks;
    codeBlocks.add(CodeBlock{6, uint32_t(text.getLength())});
    const LexedText lexed(text, codeBlocks);

    bool wasKindProduced[Index(LexemeKind::Count)] = {};
    for (const Token& token : lexed.tokenList.tokens)
    {
        for (const Lexeme trivia : token.getLeadingTrivia())
            wasKindProduced[Index(trivia.getKind())] = true;
        wasKindProduced[Index(token.getKind())] = true;
        for (const Lexeme trivia : token.getTrailingTrivia())
            wasKindProduced[Index(trivia.getKind())] = true;
    }
    for (Index kindIndex = 0; kindIndex < Index(LexemeKind::Count); ++kindIndex)
    {
        StringBuilder what;
        what << "the lexer produces a lexeme of the kind "
             << getLexemeKindName(LexemeKind(kindIndex));
        getTestReporter()->addResultWithLocation(
            wasKindProduced[kindIndex],
            what.getBuffer(),
            __FILE__,
            __LINE__);
    }
}

//
// # The Token List as a Whole
//

// The test `lexerReproducesItsText` checks that the lexer finishes on a text with every
// kind of error, and that the spellings of the lexemes of the list make up that text.
//
SLANG_UNIT_TEST(lexerReproducesItsText, NoRenderApi)
{
    // The texts hold errors of each phase: literals and comments that are left open,
    // invalid tokens, misplaced directives, and brackets without a match.
    //
    SLANG_CHECK(doesTokenListReproduce(UnownedStringSlice::fromLiteral("")));
    SLANG_CHECK(doesTokenListReproduce(
        UnownedStringSlice::fromLiteral("func f<T>(a : A<B<T>>) { return a>>=1; }\n")));
    SLANG_CHECK(
        doesTokenListReproduce(UnownedStringSlice::fromLiteral("\" ' /* \\ ` # 1e 0x \r\r\n\n")));
    SLANG_CHECK(doesTokenListReproduce(UnownedStringSlice::fromLiteral("'\\")));
    SLANG_CHECK(doesTokenListReproduce(UnownedStringSlice::fromLiteral(" #language x\n#language")));

    // The text with a NUL byte and with bytes that are not well-formed UTF-8 has an odd
    // number of bytes, as `LexedText` requires of a text with a NUL byte.
    //
    SLANG_CHECK(doesTokenListReproduce(UnownedStringSlice::fromLiteral("a\0b\xFF\xC3 \xE2\x82.")));
}

// The test `lexerSharesRecordsOfEqualLexemes` checks that two lexemes have one lexeme
// record exactly when they agree in kind and spelling.
//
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
