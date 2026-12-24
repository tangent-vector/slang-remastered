// slang-remastered-parser.cpp
#include "slang-remastered/front-end/parser/slang-remastered-parser.h"

#include "slang-remastered/front-end/parser/slang-remastered-parser-internal.h"

//
// # The Parser
//
// This file and the four files beside it whose names begin with
// `slang-remastered-parser-` implement the parser of the remastered front end. The
// parser turns the token list of a source unit into a concrete syntax tree, by the
// grammar of the chapter on syntactic structure of the specification,
// `spec/specification/parsing.md`. `parser.md` describes the approach, and this comment
// describes how the implementation carries it out.
//
// The parser is a recursive-descent parser. The functions of the class `Parser` follow
// the nonterminals of the grammar: a function that parses a nonterminal takes the
// tokens of that nonterminal from the token list and returns a node. The functions are
// spread over the files by the part of the grammar that they parse:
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
//   two other kinds of token. The parser therefore knows where a bracketed construct
//   ends, and where a declaration ends, before it parses the construct. It makes the
//   tokens of the construct the *region* while it parses the construct, and a parsing
//   function takes no token from outside the region. A syntax error between two
//   brackets thus changes nothing in how the parser reads the tokens after the closing
//   bracket, and a syntax error inside a declaration does not change where the parser
//   takes the declaration to end.
// - **Errors.** The parser accepts every token list. Where the tokens do not fit the
//   grammar, it records the error, leaves a mark in the tree, and goes on.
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
// pass parses each declaration in full, with every name of the scope known. It needs
// those names because a name that the scope declares hides a keyword of the same
// spelling in the whole scope, and so also in a declaration that stands before the
// one that declares the name.
//
// The first pass creates no node and takes no token, so no token is parsed twice. It
// needs only the token list, so its functions are not members of `Parser`, and
// `parseModule` can run it over every source unit of a module before it parses any.
//
// The two passes have to divide a scope into the same declarations, and to find the
// same name in each. The second pass skips a rejected token wherever it meets one, so
// the first pass steps over the rejected tokens as well.
//

/// Assert that `tokenList` has the form that `lexSourceUnit` promises: it ends with the
/// end-of-source-unit token, and it has the bracket structure of every token.
///
static void assertTokenListIsComplete(const TokenList& tokenList)
{
    const List<Token>& tokens = tokenList.tokens;
    SLANG_RELEASE_ASSERT(tokens.getCount() > 0);
    SLANG_RELEASE_ASSERT(tokens.getLast().getKind() == LexemeKind::EndOfSourceUnit);
    SLANG_RELEASE_ASSERT(tokenList.matchingBrackets.getCount() == tokens.getCount());
}

bool isRejectedToken(const TokenList& tokenList, TokenIndex tokenIndex)
{
    const LexemeKind kind = tokenList.tokens[tokenIndex].getKind();
    if (kind == LexemeKind::Invalid || kind == LexemeKind::Dollar ||
        kind == LexemeKind::DollarDollar)
        return true;
    return LexemeClasses::kClosingBracket.contains(kind) &&
           tokenList.matchingBrackets[tokenIndex] == kNoToken;
}

TokenIndex findNextAcceptedToken(const TokenList& tokenList, TokenIndex begin, TokenIndex end)
{
    TokenIndex tokenIndex = begin;
    while (tokenIndex < end && isRejectedToken(tokenList, tokenIndex))
        ++tokenIndex;
    return tokenIndex < end ? tokenIndex : end;
}

TokenIndex getIndexAfterTokenOrBracketPair(const TokenList& tokenList, TokenIndex tokenIndex)
{
    // An opening bracket that the lexer found no match for opens no pair, and the
    // tokens after it are directly in the sequence that the bracket is in.
    //
    const LexemeKind kind = tokenList.tokens[tokenIndex].getKind();
    const TokenIndex matchingBracket = tokenList.matchingBrackets[tokenIndex];
    if (LexemeClasses::kOpeningBracket.contains(kind) && matchingBracket != kNoToken)
        return matchingBracket + 1;
    return tokenIndex + 1;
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
    // step.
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

        // A `{` that the lexer found no match for opens no body, and the declaration
        // runs on past it.
        //
        const TokenIndex indexAfterBracketPair =
            getIndexAfterTokenOrBracketPair(tokenList, tokenIndex);
        const bool opensBody = kind == LexemeKind::OpenCurlyBrace &&
                               tokenList.matchingBrackets[tokenIndex] != kNoToken;
        if (opensBody && !hasSeenEquals)
            return indexAfterBracketPair;
        tokenIndex = indexAfterBracketPair;
    }

    // The declaration has neither a `;` nor a body, so it runs to the end of the scope.
    // The second pass reports what the declaration lacks.
    //
    return scopeEnd;
}

/// Get the index of the first token of the declaration between `begin` and `end` that
/// is neither a rejected token nor part of a modifier. Returns `end` when the
/// declaration has no such token.
///
static TokenIndex findTokenAfterModifiers(
    const TokenList& tokenList,
    TokenIndex begin,
    TokenIndex end)
{
    // A modifier is an attribute, a rate modifier, or a keyword of the syntax class
    // `Modifier`. The start of a declaration is a syntax-only position, so the lookup
    // of the keyword needs no scope. We read each modifier as `Parser::parseModifiers`
    // does when its context is a declaration.
    //
    TokenIndex tokenIndex = findNextAcceptedToken(tokenList, begin, end);
    while (tokenIndex < end)
    {
        const Token& token = tokenList.tokens[tokenIndex];
        const LexemeKind kind = token.getKind();
        TokenIndex indexAfterModifier = tokenIndex + 1;
        if (kind == LexemeKind::OpenSquareBracket)
        {
            // An attribute is a bracket pair. A `[` that the lexer found no match for
            // holds every token that follows it in the declaration.
            //
            const TokenIndex matchingBracket = tokenList.matchingBrackets[tokenIndex];
            indexAfterModifier = matchingBracket != kNoToken ? matchingBracket + 1 : end;
        }
        else if (kind == LexemeKind::At)
        {
            // A rate modifier is an `@` and the identifier after it, when one follows.
            //
            const TokenIndex nameIndex = findNextAcceptedToken(tokenList, tokenIndex + 1, end);
            const bool hasName =
                nameIndex < end && tokenList.tokens[nameIndex].getKind() == LexemeKind::Identifier;
            if (hasName)
                indexAfterModifier = nameIndex + 1;
        }
        else
        {
            const bool isKeywordModifier =
                kind == LexemeKind::Identifier &&
                findSyntaxDeclaration(token.getSpelling(), SyntaxClass::Modifier) != nullptr;
            if (!isKeywordModifier)
                break;
        }
        tokenIndex = findNextAcceptedToken(tokenList, indexAfterModifier, end);
    }
    return tokenIndex;
}

/// Does a declaration whose keyword begins the production of the node class `nodeClass`
/// add the identifier after the keyword to its declaration scope?
///
/// `nodeClass` must be the node class of a syntax declaration of the syntax class
/// `DeclarationCore`.
///
static bool doesDeclarationAddNameAfterKeyword(CSTNodeClass nodeClass)
{
    switch (nodeClass)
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
    case CSTNodeClass::ConstructorDeclaration:
    case CSTNodeClass::SubscriptDeclaration:
    case CSTNodeClass::ExtensionDeclaration:
        return false;

    default:
        SLANG_RELEASE_ASSERT(!"a keyword that begins a declaration has an unknown node class");
        return false;
    }
}

/// Add to `scope` the name that the declaration between `begin` and `end` adds to its
/// declaration scope, when it adds one.
///
static void declareNameOfDeclaration(
    const TokenList& tokenList,
    TokenIndex begin,
    TokenIndex end,
    ParseScope& scope)
{
    // The head of a declaration is its modifiers and then its keyword, which is a
    // keyword of the syntax class `DeclarationCore`. A declaration that has no such
    // keyword is a syntax error, which the second pass reports, and adds no name. The
    // keywords of the head of a source unit are of another class, and add no name
    // either.
    //
    const TokenIndex keywordIndex = findTokenAfterModifiers(tokenList, begin, end);
    if (keywordIndex >= end)
        return;
    const Token& keywordToken = tokenList.tokens[keywordIndex];
    if (keywordToken.getKind() != LexemeKind::Identifier)
        return;
    const SyntaxDeclaration* syntaxDeclaration =
        findSyntaxDeclaration(keywordToken.getSpelling(), SyntaxClass::DeclarationCore);
    if (syntaxDeclaration == nullptr)
        return;
    if (!doesDeclarationAddNameAfterKeyword(syntaxDeclaration->nodeClass))
        return;

    // The name is the token after the keyword. `declareName` adds nothing for a token
    // that is no identifier, such as the operator that names a function.
    //
    const TokenIndex nameIndex = findNextAcceptedToken(tokenList, keywordIndex + 1, end);
    if (nameIndex >= end)
        return;
    declareName(tokenList, nameIndex, scope);
}

void declareNamesOfDeclarations(
    const TokenList& tokenList,
    TokenIndex begin,
    TokenIndex scopeEnd,
    ParseScope& scope)
{
    // A declaration begins at the first token after the declaration before it that is
    // not rejected, which is where the second pass begins it.
    //
    TokenIndex declarationBegin = findNextAcceptedToken(tokenList, begin, scopeEnd);
    while (declarationBegin < scopeEnd)
    {
        const TokenIndex declarationEnd = findDeclarationEnd(tokenList, declarationBegin, scopeEnd);
        declareNameOfDeclaration(tokenList, declarationBegin, declarationEnd, scope);
        declarationBegin = findNextAcceptedToken(tokenList, declarationEnd, scopeEnd);
    }
}

//
// # Tokens and Regions
//

Parser::Parser(
    const TokenList& tokenList,
    const ParseScope& moduleScope,
    MemoryArena& arena,
    DiagnosticSink* sink)
    : m_tokenList(tokenList)
    , m_tokens(tokenList.tokens)
    , m_arena(arena)
    , m_sink(sink)
    , m_endOfSourceUnit(tokenList.tokens.getCount() - 1)
    , m_scope(&m_sourceUnitScope)
{
    assertTokenListIsComplete(tokenList);
    SLANG_RELEASE_ASSERT(sink != nullptr);
    m_sourceUnitScope.outer = &moduleScope;
}

TokenIndex Parser::getIndexOfTokenAhead(Index offset) const
{
    SLANG_ASSERT(offset >= 0);
    if (isAtRegionEnd())
        return m_regionEnd;

    // The next token is not rejected, and each step goes on to the next token that is
    // not rejected, as the parser will when it takes the tokens between.
    //
    TokenIndex tokenIndex = m_cursor;
    for (Index step = 0; step < offset && tokenIndex < m_regionEnd; ++step)
        tokenIndex = findNextAcceptedToken(m_tokenList, tokenIndex + 1, m_regionEnd);
    return tokenIndex;
}

const Token& Parser::peekToken(Index offset) const
{
    const TokenIndex tokenIndex = getIndexOfTokenAhead(offset);
    if (tokenIndex >= m_regionEnd)
        return m_tokens[m_endOfSourceUnit];
    return m_tokens[tokenIndex];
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

TokenIndex Parser::takeToken(LexemeKind kind)
{
    SLANG_ASSERT(isNext(kind));
    SLANG_UNUSED(kind);
    return takeToken();
}

TokenIndex Parser::takeKeyword(SyntaxClass syntaxClass)
{
    SLANG_ASSERT(lookUpSyntax(syntaxClass) != nullptr);
    SLANG_UNUSED(syntaxClass);
    return takeToken();
}

TokenIndex Parser::takeTokenIf(LexemeKind kind)
{
    // Past the end of the region, `isNext` sees the end-of-source-unit token, so a
    // token of any other kind that it finds is a token of the region.
    //
    SLANG_ASSERT(kind != LexemeKind::EndOfSourceUnit);
    if (!isNext(kind))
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

void Parser::moveCursorOverSkippedTokens(TokenIndex end)
{
    SLANG_ASSERT(end > m_cursor && end <= m_regionEnd);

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

void Parser::skipRejectedTokens()
{
    // When the cursor has moved since this function last left it, the parser has taken
    // a token, or skipped tokens as part of a construct, and the cursor stands after
    // the last of those tokens. The rejected tokens that we skip from here on stand
    // after that token, and are no part of a node that ends with it. When the cursor
    // has not moved, as when a region has just been widened, the rejected tokens that
    // we skip add to the ones that this function skipped last.
    //
    if (m_cursor != m_cursorAfterRejectedTokens)
    {
        m_endOfParsedTokens = m_cursor;
        m_errorCountOfTrailingRejectedTokens = 0;
    }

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
        ++m_errorCountOfTrailingRejectedTokens;
        if (isDollarSign && !m_isRecovering)
        {
            m_sink->diagnose(Diagnostics::DollarSignNotAllowed{
                .token = String(token.getSpelling()),
                .location = token.getRange()});
        }
        moveCursorOverSkippedTokens(m_cursor + 1);
    }
    m_cursorAfterRejectedTokens = m_cursor;
}

void Parser::skipTokensUntil(TokenIndex end)
{
    SLANG_ASSERT(end <= m_regionEnd);
    if (end <= m_cursor)
        return;
    moveCursorOverSkippedTokens(end);
    skipRejectedTokens();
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
    // Narrowing the region uncovers no token, so the next token is still a token that
    // is not rejected, or the end of the region.
    //
    SLANG_ASSERT(regionEnd >= m_cursor && regionEnd <= m_regionEnd);
    const TokenIndex outerRegionEnd = m_regionEnd;
    m_regionEnd = regionEnd;
    return outerRegionEnd;
}

void Parser::endRegion(TokenIndex outerRegionEnd)
{
    // Widening the region uncovers the token after it, which can be a rejected token.
    //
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

TokenIndex Parser::findTokenAfterBracketPairAtCursor() const
{
    if (isAtRegionEnd())
        return kNoToken;
    const LexemeKind kind = m_tokens[m_cursor].getKind();
    const TokenIndex closeBracket = m_tokenList.matchingBrackets[m_cursor];
    if (!LexemeClasses::kOpeningBracket.contains(kind) || closeBracket == kNoToken)
        return kNoToken;

    // The parser skips the rejected tokens after the closing bracket when it takes the
    // bracket, so the token that it will find there is the first that is not rejected.
    //
    const TokenIndex tokenIndex = findNextAcceptedToken(m_tokenList, closeBracket + 1, m_regionEnd);
    return tokenIndex < m_regionEnd ? tokenIndex : kNoToken;
}

TokenIndex Parser::findNextCommaOrRegionEnd() const
{
    // A comma inside a bracket pair belongs to a list of that pair, so we pass over
    // each pair in one step.
    //
    TokenIndex tokenIndex = m_cursor;
    while (tokenIndex < m_regionEnd)
    {
        if (m_tokens[tokenIndex].getKind() == LexemeKind::Comma)
            return tokenIndex;
        tokenIndex = getIndexAfterTokenOrBracketPair(m_tokenList, tokenIndex);
    }
    return m_regionEnd;
}

//
// # Errors
//
// A syntax error leaves one or more marks in the tree, which `../cst/cst.md` lists,
// such as a field without its token, an error node, or a skipped range. Whatever the
// marks, the parser counts the error in `m_errorCount`, from which `finishNode` tells
// whether a node contains an error.
//
// One error of the source should get one diagnostic. After the parser has reported an
// error, the tokens that follow often fit no production, through no further fault of
// the source. The parser is therefore *recovering* from the time that `reportError`
// records an error, and it reports nothing while it is recovering. A recovery ends in
// one of two ways:
//
// - The parser takes a token, other than the closing bracket of a region. A token that
//   a production takes shows that the parser has found its place in the grammar again.
// - The parser begins the next declaration of a declaration scope, or the next accessor
//   of an accessor body. The extent of such a construct does not depend on what came
//   before it, so the parser reads it as it would without the earlier error.
//
// An error of which the parser knows what the tokens after it are starts no recovery:
// `reportErrorWithoutRecovery` records it.
//

String Parser::describeToken(TokenIndex tokenIndex) const
{
    // A description that begins with an apostrophe is the fixed spelling of the kind
    // between apostrophes, which names the token fully. To any other description we
    // add the spelling of the token, except for the end of a source unit, whose
    // spelling is empty.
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

    // An `=` directly after a term that is not a type is an attempt to assign where
    // only an expression can stand, which has a diagnostic of its own.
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

void Parser::reportNestingTooDeep()
{
    // The parser cannot go on with the construct, and it cannot tell where the
    // construct ends, so it gives up the rest of the region. The functions that called
    // down to this place find the region at its end, and each returns what it has.
    //
    reportError(Diagnostics::NestingTooDeep{.location = m_tokens[m_cursor].getRange()});
    skipTokensUntil(m_regionEnd);
}

//
// # Nodes
//
// The header defines the functions that create and finish a node, which are templates.
// This section holds how the parser works out the height of each node that it finishes,
// which the limit `kMaxHeightOfOperand` needs.
//

void Parser::recordHeightOfFinishedNode(const CSTNode* node)
{
    // The height of a node is one more than the greatest height of its children. The
    // parser finishes the children of a node before the node, and after the place
    // where the node begins, so no child begins before the first token of the node. A
    // finished node that is no child of the node is a node that ended before the node
    // began. Such a node begins before the first token of the node, unless it is empty
    // and stands just there. We count such an empty node as a child, which can only
    // make the height that we work out greater than the height of the node.
    //
    // `m_heightsOfParentlessNodes` therefore holds the children of the node at its
    // end: they are the entries that begin at or after the first token of the node. We
    // replace them by one entry for the node.
    //
    Index height = 1;
    while (m_heightsOfParentlessNodes.getCount() > 0)
    {
        const FinishedNodeHeight& last = m_heightsOfParentlessNodes.getLast();
        if (last.firstToken < node->firstToken)
            break;
        if (last.height >= height)
            height = last.height + 1;
        m_heightsOfParentlessNodes.removeLast();
    }
    m_heightsOfParentlessNodes.add(FinishedNodeHeight{node->firstToken, height});
    m_lastFinishedNode = node;
}

bool Parser::isTooHighForFurtherOperator(const CSTNode* operand) const
{
    SLANG_ASSERT(operand == m_lastFinishedNode);
    SLANG_UNUSED(operand);
    return m_heightsOfParentlessNodes.getLast().height >= kMaxHeightOfOperand;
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
// A parsing function that parses a construct with a scope has a `LocalScope` as a
// local variable. A function that parses something that binds a name adds the name to
// the innermost scope at the point from which the name is visible.
//

const SyntaxDeclaration* Parser::lookUpSyntax(SyntaxClass syntaxClass, Index offset) const
{
    const Token& token = peekToken(offset);
    if (token.getKind() != LexemeKind::Identifier)
        return nullptr;
    return findSyntaxDeclaration(token.getSpelling(), syntaxClass);
}

const SyntaxDeclaration* Parser::lookUpSyntaxAtMixedPosition(SyntaxClass syntaxClass)
{
    const SyntaxDeclaration* syntaxDeclaration = lookUpSyntax(syntaxClass);
    if (syntaxDeclaration == nullptr)
        return nullptr;

    // A declaration of the name in a scope of the source text around this position is
    // nearer than the syntax declaration, which stands outside every module, so the
    // identifier is then an ordinary name.
    //
    const bool isKeyword = !isNameDeclaredInSourceText(peekToken().getSpelling());

    // Two parsing functions can look the same token up for the same class, as the
    // function for a `switch` body and the function for a statement do, and the
    // decision needs one record. The cursor never moves backward, so the records of
    // the token at the cursor are the last records, and we look for one of this class
    // among them.
    //
    bool isRecorded = false;
    for (Index index = m_mixedPositionUses.getCount() - 1; index >= 0; --index)
    {
        const MixedPositionUse& use = m_mixedPositionUses[index];
        if (use.token != m_cursor)
            break;
        if (use.syntaxClass == syntaxClass)
        {
            isRecorded = true;
            break;
        }
    }
    if (!isRecorded)
        m_mixedPositionUses.add(MixedPositionUse{m_cursor, syntaxClass, isKeyword});

    return isKeyword ? syntaxDeclaration : nullptr;
}

bool Parser::isNameDeclaredInSourceText(UnownedStringSlice name) const
{
    SLANG_ASSERT(hasSyntaxDeclarationWithName(name));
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

void Parser::declareNameInScope(TokenIndex nameToken)
{
    SLANG_ASSERT(m_scope != &m_sourceUnitScope);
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
    node->endOfSourceUnit = takeToken(LexemeKind::EndOfSourceUnit);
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
        assertTokenListIsComplete(*tokenList);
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
