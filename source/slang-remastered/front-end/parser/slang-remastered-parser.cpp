// slang-remastered-parser.cpp
#include "slang-remastered/front-end/parser/slang-remastered-parser.h"

#include "slang-remastered/front-end/parser/slang-remastered-parser-internal.h"

//
// # The Parser
//
// This file and the three files beside it whose names begin with
// `slang-remastered-parser-` implement the parser of the remastered front end. The
// parser turns the token list of a source unit into a concrete syntax tree, by the
// grammar of the chapter on syntactic structure of the specification,
// `spec/specification/parsing.md`. `parser.md` describes the approach, and this comment
// describes how the implementation carries it out.
//
// The parser is a recursive-descent parser: the class `Parser` has a function for each
// nonterminal of the grammar that has a structure of its own, which takes the tokens of
// that nonterminal from the token list and returns a node. The functions are spread
// over the files by the part of the grammar that they parse:
//
// - This file holds what every such function uses, and the function for a source unit.
// - `slang-remastered-parser-declarations.cpp` holds the functions for declarations and
//   for the clauses of declarations.
// - `slang-remastered-parser-terms.cpp` holds the functions for terms.
// - `slang-remastered-parser-statements.cpp` holds the functions for statements and for
//   patterns.
//
// What every parsing function uses comes to four things, each of which has a section of
// this file:
//
// - **Regions.** The lexer has matched the brackets of the source unit before the
//   parser runs, and the rule for where a declaration ends reads only the brackets and
//   two other kinds of token. The parser therefore knows the extent of a bracketed
//   construct, and of a declaration, before it parses the construct. It makes that
//   extent the *region* while it parses the construct, and a parsing function takes no
//   token from outside the region. A syntax error inside a construct thus costs at most
//   that construct.
// - **Errors.** The parser accepts every token list. Where the tokens do not fit the
//   grammar, it reports the error, leaves a mark in the tree, and goes on.
// - **Nodes.** A parsing function creates its node, fills in the fields in the order of
//   the tokens, and finishes the node, which sets the tokens and the flags of the node.
// - **Keywords and scopes.** The language reserves no word. The parser decides whether
//   an identifier is a keyword by a lookup of a syntax declaration, and where the
//   grammar allows an ordinary name as well, by the scopes of the source text around
//   the identifier.
//

namespace SlangRemastered
{

//
// # Reading the Heads of Declarations
//
// A declaration scope is parsed in two passes. The first pass, which the functions of
// this section carry out, divides the tokens of the scope into declarations, and reads
// from the head of each the name that the declaration adds to the scope. The second
// pass parses each declaration in full, with every name of the scope known, which is
// what lets a declaration refer to one that stands after it.
//
// The first pass creates no node and takes no token, so no token is parsed twice. It
// needs only the token list, so its functions are not members of `Parser`, and
// `parseModule` can run it over every source unit of a module before it parses any.
//

bool isRejectedToken(const TokenList& tokenList, TokenIndex tokenIndex)
{
    const LexemeKind kind = tokenList.tokens[tokenIndex].getKind();
    if (kind == LexemeKind::Invalid || kind == LexemeKind::Dollar ||
        kind == LexemeKind::DollarDollar)
        return true;
    return LexemeClasses::kClosingBracket.contains(kind) &&
           tokenList.matchingBrackets[tokenIndex] == kNoToken;
}

void declareName(const TokenList& tokenList, TokenIndex nameToken, ParseScope& scope)
{
    if (nameToken == kNoToken)
        return;
    const Token& token = tokenList.tokens[nameToken];
    if (token.getKind() != LexemeKind::Identifier)
        return;

    // The parser asks a scope only whether a name hides a syntax declaration, so a name
    // that no syntax declaration has need not be recorded.
    //
    if (!hasSyntaxDeclarationWithName(token.getSpelling()))
        return;
    scope.names.add(token.getSpelling());
}

TokenIndex findDeclarationEnd(const TokenList& tokenList, TokenIndex begin, TokenIndex scopeEnd)
{
    SLANG_ASSERT(begin < scopeEnd);

    // A declaration ends with the first `;` that is directly in it, or with the `}`
    // that matches the first `{` that is directly in it, when no `=` that is directly
    // in it comes before that `{`. After an `=`, a brace belongs to the initial value,
    // and the declaration runs on to its `;`. A token is directly in the declaration
    // when it is inside no bracket pair of it, so we pass over each bracket pair in one
    // step, from the opening bracket to the token after its match.
    //
    bool hasSeenEquals = false;
    TokenIndex tokenIndex = begin;
    while (tokenIndex < scopeEnd)
    {
        const LexemeKind kind = tokenList.tokens[tokenIndex].getKind();
        if (kind == LexemeKind::Semicolon)
            return tokenIndex + 1;
        if (kind == LexemeKind::Equals)
            hasSeenEquals = true;

        // An opening bracket that the lexer found no match for opens no pair, and the
        // tokens after it are directly in the declaration.
        //
        const TokenIndex matchingBracket = tokenList.matchingBrackets[tokenIndex];
        const bool opensBracketPair =
            LexemeClasses::kOpeningBracket.contains(kind) && matchingBracket != kNoToken;
        if (!opensBracketPair)
        {
            ++tokenIndex;
            continue;
        }
        if (kind == LexemeKind::OpenCurlyBrace && !hasSeenEquals)
            return matchingBracket + 1;
        tokenIndex = matchingBracket + 1;
    }

    // The declaration has neither a `;` nor a body, so it runs to the end of the scope.
    // The second pass reports what the declaration lacks.
    //
    return scopeEnd;
}

/// Get the index of the first token of the declaration between `begin` and `end` that
/// is not part of a modifier.
///
static TokenIndex findTokenAfterModifiers(
    const TokenList& tokenList,
    TokenIndex begin,
    TokenIndex end)
{
    // A modifier is an attribute, which is a bracket pair, a rate modifier, which is an
    // `@` and a name, or a keyword of the syntax class `Modifier`. The start of a
    // declaration is a syntax-only position, so the lookup of the keyword needs no
    // scope.
    //
    TokenIndex tokenIndex = begin;
    while (tokenIndex < end)
    {
        const Token& token = tokenList.tokens[tokenIndex];
        const LexemeKind kind = token.getKind();
        const TokenIndex matchingBracket = tokenList.matchingBrackets[tokenIndex];
        if (kind == LexemeKind::OpenSquareBracket && matchingBracket != kNoToken)
        {
            tokenIndex = matchingBracket + 1;
            continue;
        }
        if (kind == LexemeKind::At)
        {
            tokenIndex += 2;
            continue;
        }
        const bool isKeywordModifier =
            kind == LexemeKind::Identifier &&
            findSyntaxDeclaration(token.getSpelling(), SyntaxClass::Modifier) != nullptr;
        if (!isKeywordModifier)
            break;
        ++tokenIndex;
    }
    return tokenIndex;
}

/// Does a declaration whose keyword begins the production `production` add the
/// identifier after the keyword to its declaration scope?
///
static bool doesDeclarationAddNameAfterKeyword(CSTNodeClass production)
{
    switch (production)
    {
    case CSTNodeClass::FunctionDeclaration:
    case CSTNodeClass::EntryPointDeclaration:
    case CSTNodeClass::PropertyDeclaration:
    case CSTNodeClass::VariableDeclaration:
    case CSTNodeClass::ProgramParameterDeclaration:
    case CSTNodeClass::StructDeclaration:
    case CSTNodeClass::InterfaceDeclaration:
    case CSTNodeClass::EnumDeclaration:
    case CSTNodeClass::EnumCaseDeclaration:
    case CSTNodeClass::TypeAliasDeclaration:
    case CSTNodeClass::AssociatedTypeDeclaration:
        return true;

    // A constructor and a subscript add a name that the source does not write, and an
    // extension adds none.
    //
    default:
        return false;
    }
}

void declareNamesOfDeclarations(
    const TokenList& tokenList,
    TokenIndex begin,
    TokenIndex scopeEnd,
    ParseScope& scope)
{
    TokenIndex declarationBegin = begin;
    while (declarationBegin < scopeEnd)
    {
        // The second pass skips a rejected token wherever it meets one, so a declaration
        // begins at the first token after the declaration before it that is not
        // rejected. We begin each declaration at the same token, so that both passes
        // divide the scope into the same declarations.
        //
        if (isRejectedToken(tokenList, declarationBegin))
        {
            ++declarationBegin;
            continue;
        }
        const TokenIndex declarationEnd = findDeclarationEnd(tokenList, declarationBegin, scopeEnd);

        // The head of a declaration is its modifiers and then its keyword, which is a
        // keyword of the syntax class `DeclarationCore`. A declaration that has no such
        // keyword is a syntax error, which the second pass reports, and adds no name.
        // The keywords of the head of a source unit add no name either.
        //
        const TokenIndex keywordIndex =
            findTokenAfterModifiers(tokenList, declarationBegin, declarationEnd);
        const TokenIndex nameIndex = keywordIndex + 1;
        if (nameIndex < declarationEnd)
        {
            const Token& keywordToken = tokenList.tokens[keywordIndex];
            const SyntaxDeclaration* syntaxDeclaration = nullptr;
            if (keywordToken.getKind() == LexemeKind::Identifier)
            {
                syntaxDeclaration =
                    findSyntaxDeclaration(keywordToken.getSpelling(), SyntaxClass::DeclarationCore);
            }
            if (syntaxDeclaration != nullptr &&
                doesDeclarationAddNameAfterKeyword(syntaxDeclaration->production))
            {
                declareName(tokenList, nameIndex, scope);
            }
        }
        declarationBegin = declarationEnd;
    }
}

//
// # Tokens and Regions
//

Parser::Parser(
    const TokenList& tokenList,
    ParseScope& moduleScope,
    MemoryArena& arena,
    DiagnosticSink* sink)
    : m_tokenList(tokenList)
    , m_tokens(tokenList.tokens)
    , m_arena(arena)
    , m_sink(sink)
    , m_endOfSourceUnit(tokenList.tokens.getCount() - 1)
    , m_scope(&moduleScope)
{
    // `lexSourceUnit` promises a list that ends with the end-of-source-unit token, and
    // that has the bracket structure of every token.
    //
    SLANG_RELEASE_ASSERT(m_tokens.getCount() > 0);
    SLANG_RELEASE_ASSERT(m_tokens.getLast().getKind() == LexemeKind::EndOfSourceUnit);
    SLANG_RELEASE_ASSERT(tokenList.matchingBrackets.getCount() == m_tokens.getCount());
    SLANG_RELEASE_ASSERT(sink != nullptr);
}

const Token& Parser::peekToken(Index offset) const
{
    SLANG_ASSERT(offset >= 0);
    if (isRegionEndAt(offset))
        return m_tokens[m_endOfSourceUnit];
    return m_tokens[m_cursor + offset];
}

TokenIndex Parser::takeToken()
{
    SLANG_ASSERT(!isAtRegionEnd());
    const TokenIndex tokenIndex = m_cursor;
    ++m_cursor;

    // A token that fits the grammar ends the recovery from an earlier error.
    //
    m_isRecovering = false;
    skipRejectedTokens();
    return tokenIndex;
}

TokenIndex Parser::takeTokenIf(LexemeKind kind)
{
    if (!isNext(kind) || isAtRegionEnd())
        return kNoToken;
    return takeToken();
}

TokenIndex Parser::expectToken(LexemeKind kind)
{
    const TokenIndex tokenIndex = takeTokenIf(kind);
    if (tokenIndex == kNoToken)
        reportUnexpectedToken(getLexemeKindDescription(kind));
    return tokenIndex;
}

void Parser::skipRejectedTokens()
{
    // The lexer has reported an invalid token, and a closing bracket that matches no
    // opening bracket, so we skip both without another diagnostic. No production takes
    // a `$` or a `$$`, which we report here, so that a parsing function never meets
    // one.
    //
    while (!isAtRegionEnd() && isRejectedToken(m_tokenList, m_cursor))
    {
        const Token& token = m_tokens[m_cursor];
        const LexemeKind kind = token.getKind();
        const bool isDollarSign = kind == LexemeKind::Dollar || kind == LexemeKind::DollarDollar;
        ++m_errorCount;
        if (isDollarSign && !m_isRecovering)
        {
            m_sink->diagnose(Diagnostics::DollarSignNotAllowed{
                .token = String(token.getSpelling()),
                .location = token.getRange()});
        }
        skipTokensUntil(m_cursor + 1);
    }
}

void Parser::skipTokensUntil(TokenIndex end)
{
    SLANG_ASSERT(end <= m_regionEnd);
    if (end <= m_cursor)
        return;

    // A skipped range that directly follows the last one extends it, so that the list
    // holds no two ranges that touch.
    //
    const TokenIndex firstToken = m_cursor;
    const TokenIndex lastToken = end - 1;
    const bool extendsLastRange =
        m_skippedRanges.getCount() > 0 && m_skippedRanges.getLast().lastToken + 1 == firstToken;
    if (extendsLastRange)
        m_skippedRanges.getLast().lastToken = lastToken;
    else
        m_skippedRanges.add(SkippedTokenRange{firstToken, lastToken});
    m_cursor = end;
}

void Parser::skipRestOfRegion()
{
    if (isAtRegionEnd())
        return;
    reportUnexpectedToken(nullptr);
    skipTokensUntil(m_regionEnd);
}

TokenIndex Parser::beginRegion(TokenIndex regionEnd)
{
    SLANG_ASSERT(regionEnd >= m_cursor && regionEnd <= m_regionEnd);
    const TokenIndex outerRegionEnd = m_regionEnd;
    m_regionEnd = regionEnd;

    // The cursor can stand at the end of the outer region's last skipped tokens, so the
    // token at the cursor has not been looked at as a token of this region.
    //
    skipRejectedTokens();
    return outerRegionEnd;
}

void Parser::endRegion(TokenIndex outerRegionEnd)
{
    skipRestOfRegion();
    m_regionEnd = outerRegionEnd;
    skipRejectedTokens();
}

TokenIndex Parser::beginBracketRegion(TokenIndex openBracket)
{
    // The tokens inside the pair run up to the closing bracket. An opening bracket that
    // the lexer found no match for has reached the end of the region around it, so
    // what follows it there is all that can be inside it.
    //
    const TokenIndex closeBracket = m_tokenList.matchingBrackets[openBracket];
    return beginRegion(closeBracket != kNoToken ? closeBracket : m_regionEnd);
}

TokenIndex Parser::endBracketRegion(TokenIndex openBracket, TokenIndex outerRegionEnd)
{
    skipRestOfRegion();
    m_regionEnd = outerRegionEnd;

    // The lexer has reported an opening bracket without a match, so the bracket that
    // the node lacks is an error that needs no second diagnostic.
    //
    const TokenIndex closeBracket = m_tokenList.matchingBrackets[openBracket];
    if (closeBracket == kNoToken)
    {
        ++m_errorCount;
        skipRejectedTokens();
        return kNoToken;
    }

    // The closing bracket is the next token, because the region ended before it. Taking
    // it does not end a recovery: the parser took it by its match, and not because the
    // tokens before it fit the grammar.
    //
    SLANG_ASSERT(m_cursor == closeBracket);
    const bool wasRecovering = m_isRecovering;
    takeToken();
    m_isRecovering = wasRecovering;
    return closeBracket;
}

TokenIndex Parser::getIndexAfterBracketPair(TokenIndex openBracket) const
{
    const LexemeKind kind = m_tokens[openBracket].getKind();
    const TokenIndex closeBracket = m_tokenList.matchingBrackets[openBracket];
    if (!LexemeClasses::kOpeningBracket.contains(kind) || closeBracket == kNoToken)
        return kNoToken;
    return closeBracket + 1;
}

TokenIndex Parser::findNextCommaOrRegionEnd() const
{
    TokenIndex tokenIndex = m_cursor;
    while (tokenIndex < m_regionEnd)
    {
        if (m_tokens[tokenIndex].getKind() == LexemeKind::Comma)
            return tokenIndex;

        // A comma inside a bracket pair belongs to a list of that pair, so we pass over
        // the pair in one step.
        //
        const TokenIndex indexAfterBracketPair = getIndexAfterBracketPair(tokenIndex);
        tokenIndex = indexAfterBracketPair != kNoToken ? indexAfterBracketPair : tokenIndex + 1;
    }
    return m_regionEnd;
}

//
// # Errors
//
// A syntax error leaves one of three marks in the tree, which `../cst/cst.md`
// describes: a field without its token, an error node or a missing node, or a skipped
// range. Whatever the mark, the parser counts the error in `m_errorCount`, from which
// `finishNode` tells whether a node contains an error.
//
// One error of the source should get one diagnostic. After the parser has reported an
// error, the tokens that follow often fit no production, through no further fault of
// the source. The parser is therefore *recovering* from the time it reports an error
// until it takes a token, and it reports nothing while it is recovering.
//

String Parser::describeToken(TokenIndex tokenIndex) const
{
    // The description of a kind with a fixed spelling is that spelling between
    // apostrophes, which names the token fully. For any other kind we add the spelling
    // of the token, except for the end of a source unit, whose spelling is empty.
    //
    const Token& token = m_tokens[tokenIndex];
    const char* kindDescription = getLexemeKindDescription(token.getKind());
    if (kindDescription[0] == '\'' || token.getKind() == LexemeKind::EndOfSourceUnit)
        return kindDescription;

    StringBuilder description;
    description << kindDescription << " '" << token.getSpelling() << "'";
    return description.produceString();
}

void Parser::reportUnexpectedToken(const char* expected)
{
    // The token that we report is the token at the cursor, whether or not it is in the
    // region: at the end of a region it is the closing bracket, or the first token of
    // what follows, and it is what stands where the grammar requires something else.
    //
    const Token& actualToken = m_tokens[m_cursor];

    // An `=` directly after a term is an attempt to assign where only an expression can
    // stand, which has a diagnostic of its own.
    //
    if (actualToken.getKind() == LexemeKind::Equals && m_cursor == m_endOfLastTerm)
    {
        reportError(Diagnostics::AssignmentNotAllowed{.location = actualToken.getRange()});
        return;
    }

    if (expected == nullptr)
    {
        reportError(Diagnostics::UnexpectedToken{
            .tokenType = describeToken(m_cursor),
            .location = actualToken.getRange()});
        return;
    }
    reportError(Diagnostics::UnexpectedTokenExpectedTokenType{
        .actualToken = describeToken(m_cursor),
        .expectedToken = expected,
        .location = actualToken.getRange()});
}

//
// # Keywords and Scopes
//
// `parser.md` describes how the parser decides whether an identifier is a keyword. The
// decision is a lookup of a syntax declaration by the name of the identifier and by the
// syntax class that the parser is looking for. At a mixed position, a declaration of
// the same name in the source text hides the syntax declaration, and the parser finds
// such a declaration in the chain of `ParseScope` objects that begins at `m_scope`.
//
// A parsing function that parses a construct with a scope creates a `ParseScope` as a
// local variable, enters it, and leaves it when the scope ends. A function that parses
// something that binds a name adds the name to the innermost scope at the point from
// which the name is visible.
//

const SyntaxDeclaration* Parser::lookUpSyntaxAtSyntaxOnlyPosition(
    SyntaxClass syntaxClass,
    Index offset) const
{
    const Token& token = peekToken(offset);
    if (token.getKind() != LexemeKind::Identifier)
        return nullptr;
    return findSyntaxDeclaration(token.getSpelling(), syntaxClass);
}

const SyntaxDeclaration* Parser::lookUpSyntaxAtMixedPosition(SyntaxClass syntaxClass)
{
    const SyntaxDeclaration* syntaxDeclaration = lookUpSyntaxAtSyntaxOnlyPosition(syntaxClass);
    if (syntaxDeclaration == nullptr)
        return nullptr;

    // A declaration of the name in a scope of the source text around this position is
    // nearer than the syntax declaration, which stands outside every module, so the
    // identifier is then an ordinary name.
    //
    const bool isKeyword = !isNameDeclaredInSourceText(peekToken().getSpelling());

    // Two parsing functions can look the same token up for the same class, as the
    // function for a `switch` body and the function for a statement do, and the
    // decision needs one record.
    //
    const bool isRecorded = m_mixedPositionUses.getCount() > 0 &&
                            m_mixedPositionUses.getLast().token == m_cursor &&
                            m_mixedPositionUses.getLast().syntaxClass == syntaxClass;
    if (!isRecorded)
        m_mixedPositionUses.add(MixedPositionUse{m_cursor, syntaxClass, isKeyword});

    return isKeyword ? syntaxDeclaration : nullptr;
}

bool Parser::isNameDeclaredInSourceText(UnownedStringSlice name) const
{
    for (const ParseScope* scope = m_scope; scope != nullptr; scope = scope->outer)
    {
        for (const UnownedStringSlice& declaredName : scope->names)
        {
            if (declaredName == name)
                return true;
        }
    }
    return false;
}

void Parser::enterScope(ParseScope& scope)
{
    scope.outer = m_scope;
    m_scope = &scope;
}

void Parser::leaveScope(ParseScope& scope)
{
    SLANG_ASSERT(m_scope == &scope);
    m_scope = scope.outer;
}

void Parser::declareNameInScope(TokenIndex nameToken)
{
    declareName(m_tokenList, nameToken, *m_scope);
}

//
// # Source Units
//

ParsedSourceUnit Parser::parseSourceUnit()
{
    // The declarations of the source unit are the tokens before the end-of-source-unit
    // token, so those tokens are the first region.
    //
    const NodeStart start = beginNode();
    CSTSourceUnit* node = createNode<CSTSourceUnit>();
    m_regionEnd = m_endOfSourceUnit;
    skipRejectedTokens();

    // The lexer makes a language directive only of the first line of a source unit, so
    // a token of that kind can only be the first.
    //
    node->languageDirective = takeTokenIf(LexemeKind::LanguageDirective);
    node->declarations = parseDeclarationsToRegionEnd(DeclarationScopeKind::Module);

    // The end-of-source-unit token is outside every region, so we widen the region by
    // that one token to take it.
    //
    m_regionEnd = m_endOfSourceUnit + 1;
    node->endOfSourceUnit = takeToken();
    finishNode(node, start);

    ParsedSourceUnit parsedSourceUnit;
    parsedSourceUnit.tree.tokenList = &m_tokenList;
    parsedSourceUnit.tree.root = node;
    parsedSourceUnit.tree.skippedRanges = _Move(m_skippedRanges);
    parsedSourceUnit.mixedPositionUses = _Move(m_mixedPositionUses);
    return parsedSourceUnit;
}

List<ParsedSourceUnit> parseModule(
    ConstArrayView<const TokenList*> tokenLists,
    MemoryArena& arena,
    DiagnosticSink* sink)
{
    // A name that one source unit declares at module scope is visible in every source
    // unit of the module. We therefore read the heads of the module-scope declarations
    // of every source unit, into one scope, before we parse any source unit.
    //
    ParseScope moduleScope;
    for (const TokenList* tokenList : tokenLists)
    {
        // The declarations of a source unit stand after its language directive, when it
        // has one, and before its end-of-source-unit token.
        //
        const List<Token>& tokens = tokenList->tokens;
        const bool hasLanguageDirective = tokens[0].getKind() == LexemeKind::LanguageDirective;
        const TokenIndex firstDeclarationToken = hasLanguageDirective ? 1 : 0;
        const TokenIndex endOfSourceUnit = tokens.getCount() - 1;
        declareNamesOfDeclarations(*tokenList, firstDeclarationToken, endOfSourceUnit, moduleScope);
    }

    List<ParsedSourceUnit> parsedSourceUnits;
    for (const TokenList* tokenList : tokenLists)
    {
        Parser parser(*tokenList, moduleScope, arena, sink);
        parsedSourceUnits.add(parser.parseSourceUnit());
    }
    return parsedSourceUnits;
}

ParsedSourceUnit parseSourceUnit(
    const TokenList& tokenList,
    MemoryArena& arena,
    DiagnosticSink* sink)
{
    const TokenList* const tokenLists[] = {&tokenList};
    List<ParsedSourceUnit> parsedSourceUnits =
        parseModule(makeConstArrayView(tokenLists, 1), arena, sink);
    return _Move(parsedSourceUnits[0]);
}

} // namespace SlangRemastered
