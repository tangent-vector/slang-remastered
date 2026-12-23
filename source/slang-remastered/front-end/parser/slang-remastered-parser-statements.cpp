// slang-remastered-parser-statements.cpp
#include "slang-remastered/front-end/parser/slang-remastered-parser-internal.h"

//
// # Parsing Statements
//
// This file implements the functions of `Parser` that parse statements, and the
// patterns, conditions and clauses that only statements hold. The comment at the head
// of `slang-remastered-parser.cpp` describes the parser as a whole.
//
// `parseStatement` decides the form of a statement from its first tokens, and calls the
// function that parses that form. Each of those functions follows a production of the
// grammar, field by field.
//
// A statement scope differs from a declaration scope in that its statements are parsed
// in order, in one pass: a name that a statement binds is visible from the end of that
// statement, so the parser adds the name to the innermost `ParseScope` when the
// statement ends. Each block has a scope, and so has each statement that is the body of
// another statement, so that a name that the body binds does not outlive the body.
//

namespace SlangRemastered
{

//
// # The Start of a Statement
//

const CSTStatement* Parser::parseStatement()
{
    StatementStart start;
    start.nodeStart = beginNode();
    start.modifiers = parseModifiers(ModifierContext::Statement);

    if (isNext(LexemeKind::OpenCurlyBrace))
        return parseBlockStatement(start);

    // A `;` where a statement begins ends no statement. We skip it, and an error
    // statement stands where it stood, so that a statement that requires a body has
    // one.
    //
    if (isNext(LexemeKind::Semicolon))
    {
        reportErrorAndGoOn(Diagnostics::EmptyStatement{.location = peekToken().getRange()});
        skipTokensUntil(m_cursor + 1);
        skipRejectedTokens();
        return createErrorStatement(start);
    }

    // We look for the keyword of a statement before we look for a label, so `default:`
    // is a label of a `switch`, and not a statement with the label `default`. This is
    // the one place where a name to be bound does not come first.
    //
    if (const SyntaxDeclaration* syntaxDeclaration =
            lookUpSyntaxAtMixedPosition(SyntaxClass::StatementCore))
        return parseStatementOfSyntax(syntaxDeclaration, start);

    if (isNext(LexemeKind::Identifier) && peekKind(1) == LexemeKind::Colon)
        return parseLabeledStatement(start);

    if (isDeclarationKeywordInStatementScope())
        return parseDeclarationInStatementScope(start);

    // Any other statement begins with a term. When the next token can begin none, the
    // statement is missing, as after the `)` of `if (c) }`, and an error statement
    // that takes no token stands for it.
    //
    if (!canBeginTerm(peekKind()))
    {
        reportUnexpectedToken("a statement");
        return createErrorStatement(start);
    }
    return parseTermStatement(start);
}

const CSTStatement* Parser::createErrorStatement(const StatementStart& start)
{
    // The node holds the modifiers that the parser has taken. The caller has reported
    // the error, and has skipped the tokens that the statement would have held.
    //
    CSTErrorStatement* node = createNode<CSTErrorStatement>();
    node->flags |= CSTNodeFlag::ContainsError;
    return finishStatement(node, start);
}

const CSTStatement* Parser::parseStatementOfList()
{
    // A statement can take no token, when the next token begins no statement. A loop
    // that parses statements up to the end of a region would then never end, so we
    // skip the token that the statement could not take. The parser has reported it.
    //
    SLANG_ASSERT(!isAtRegionEnd());
    const TokenIndex statementBegin = m_cursor;
    const CSTStatement* statement = parseStatement();
    if (m_cursor == statementBegin)
    {
        skipTokensUntil(m_cursor + 1);
        skipRejectedTokens();
    }
    return statement;
}

const CSTStatement* Parser::parseSubStatement()
{
    // The statement is the body of another statement. It has a scope of its own, so
    // that the name of `if (c) let x = 1;` is not visible after the `if` statement.
    //
    ParseScope bodyScope;
    enterScope(bodyScope);
    const CSTStatement* statement = parseStatement();
    leaveScope(bodyScope);
    return statement;
}

const CSTStatement* Parser::parseStatementOfSyntax(
    const SyntaxDeclaration* syntaxDeclaration,
    const StatementStart& start)
{
    switch (syntaxDeclaration->production)
    {
    case CSTNodeClass::BindingStatement:
        return parseBindingStatement(start);
    case CSTNodeClass::IfStatement:
        return parseIfStatement(start);
    case CSTNodeClass::SwitchStatement:
        return parseSwitchStatement(start);
    case CSTNodeClass::ForStatement:
        return parseForStatement(start);
    case CSTNodeClass::WhileStatement:
        return parseWhileStatement(start);
    case CSTNodeClass::DoStatement:
        return parseDoStatement(start);
    case CSTNodeClass::ReturnStatement:
        return parseReturnStatement(start);
    case CSTNodeClass::BreakStatement:
        return parseBreakStatement(start);
    case CSTNodeClass::ContinueStatement:
        return parseContinueStatement(start);
    case CSTNodeClass::DiscardStatement:
        return parseDiscardStatement(start);
    case CSTNodeClass::DeferStatement:
        return parseDeferStatement(start);

    // The function that parses the body of a `switch` takes the labels that stand
    // directly in that body, so a label that reaches this function stands elsewhere.
    //
    case CSTNodeClass::CaseLabel:
    case CSTNodeClass::DefaultLabel:
        return parseSwitchLabelStatement(syntaxDeclaration, start);

    // The schema of the syntax declarations gives the class no other production.
    //
    default:
        SLANG_RELEASE_ASSERT(!"a syntax declaration of a statement has no parsing function");
        return createErrorStatement(start);
    }
}

TokenIndex Parser::expectSemicolonOfStatement()
{
    if (isNext(LexemeKind::Semicolon))
        return takeToken();
    reportUnexpectedToken("';'");

    // The statement lacks its `;`. What follows is either the next statement, when the
    // `;` alone is missing, or tokens that fit nowhere. The source text most often has
    // one statement to a line, so we take a token that is the first on its line to
    // begin the next statement, and skip the tokens before it. A `;` before such a
    // token ends this statement after all.
    //
    TokenIndex tokenIndex = m_cursor;
    while (tokenIndex < m_regionEnd)
    {
        const Token& token = m_tokens[tokenIndex];
        if (token.getKind() == LexemeKind::Semicolon || token.hasFlag(TokenFlag::FirstOnLine))
            break;

        // The tokens inside a bracket pair are part of what the pair is part of,
        // whatever lines they stand on, so we pass over the pair in one step.
        //
        const TokenIndex indexAfterBracketPair = getIndexAfterBracketPair(tokenIndex);
        tokenIndex = indexAfterBracketPair != kNoToken ? indexAfterBracketPair : tokenIndex + 1;
    }

    // A bracket pair whose closing bracket is the last token of the region ends at the
    // end of the region.
    //
    skipTokensUntil(tokenIndex < m_regionEnd ? tokenIndex : m_regionEnd);
    skipRejectedTokens();
    return takeTokenIf(LexemeKind::Semicolon);
}

//
// # Blocks
//

const CSTBlockStatement* Parser::parseBlockStatement()
{
    StatementStart start;
    start.nodeStart = beginNode();
    return parseBlockStatement(start);
}

const CSTBlockStatement* Parser::parseBlockStatement(const StatementStart& start)
{
    // Each caller has seen the `{`.
    //
    SLANG_ASSERT(isNext(LexemeKind::OpenCurlyBrace));
    CSTBlockStatement* node = createNode<CSTBlockStatement>();
    node->openBrace = takeToken();
    const TokenIndex outerRegionEnd = beginBracketRegion(node->openBrace);

    ParseScope blockScope;
    enterScope(blockScope);
    NodeListBuilder<CSTStatement> statements;
    while (!isAtRegionEnd())
        statements.add(parseStatementOfList());
    node->statements = finishList(statements);
    leaveScope(blockScope);

    node->closeBrace = endBracketRegion(node->openBrace, outerRegionEnd);
    return finishStatement(node, start);
}

//
// # Bindings and Patterns
//

const CSTStatement* Parser::parseBindingStatement(const StatementStart& start)
{
    CSTBindingStatement* node = createNode<CSTBindingStatement>();
    const CSTBinding* binding = parseBinding();
    node->binding = binding;
    node->semicolon = expectSemicolonOfStatement();

    // The names are visible from the end of the statement, and not in the initial
    // value.
    //
    declareNamesOfBindingPattern(binding->pattern);
    return finishStatement(node, start);
}

const CSTBinding* Parser::parseBinding()
{
    // The caller has seen the keyword `let` or `var`.
    //
    const NodeStart start = beginNode();
    CSTBinding* node = createNode<CSTBinding>();
    node->variableKeyword = takeToken();
    node->pattern = parseBindingPattern();
    node->initialValue = parseOptionalInitialValueClause();
    return finishNode(node, start);
}

const CSTBindingPattern* Parser::parseBindingPattern()
{
    const NodeStart start = beginNode();

    // A name that the pattern binds is an identifier, which we take as it is, whatever
    // it spells, or a `_`, which binds nothing.
    //
    if (isNext(LexemeKind::Identifier) || isNext(LexemeKind::Underscore))
    {
        CSTNameBindingPattern* node = createNode<CSTNameBindingPattern>();
        node->name = takeToken();
        node->typeAscription = parseOptionalTypeAscriptionClause();
        return finishNode(node, start);
    }
    if (!isNext(LexemeKind::OpenParenthesis))
    {
        reportUnexpectedToken("a binding pattern");
        return createErrorNode<CSTErrorBindingPattern>(start);
    }

    // A tuple pattern has two or more elements: a tuple has no form with one element,
    // and a pattern in parentheses is no pattern.
    //
    CSTTupleBindingPattern* node = createNode<CSTTupleBindingPattern>();
    node->openParenthesis = takeToken();
    const TokenIndex outerRegionEnd = beginBracketRegion(node->openParenthesis);
    node->elements = parseSeparatedListToRegionEnd<CSTBindingPattern>(
        [this]() { return parseBindingPattern(); });
    if (node->elements.getCount() == 0)
    {
        reportUnexpectedToken("a binding pattern");
    }
    else if (node->elements.getCount() == 1)
    {
        reportErrorAndGoOn(
            Diagnostics::OneElementTuple{.location = m_tokens[node->openParenthesis].getRange()});
    }
    node->closeParenthesis = endBracketRegion(node->openParenthesis, outerRegionEnd);
    return finishNode(node, start);
}

void Parser::declareNamesOfBindingPattern(const CSTBindingPattern* pattern)
{
    if (const CSTNameBindingPattern* namePattern = as<CSTNameBindingPattern>(pattern))
    {
        declareNameInScope(namePattern->name);
        return;
    }
    const CSTTupleBindingPattern* tuplePattern = as<CSTTupleBindingPattern>(pattern);

    // An erroneous pattern binds no name.
    //
    if (tuplePattern == nullptr)
        return;
    for (Index index = 0; index < tuplePattern->elements.getCount(); ++index)
        declareNamesOfBindingPattern(tuplePattern->elements[index]);
}

const CSTMatchingPattern* Parser::parseMatchingPattern()
{
    // A `_` directly before the `:` of the label is the wildcard. Any other pattern is
    // a term, and semantic checking decides which terms a `case` takes.
    //
    const NodeStart start = beginNode();
    if (isNext(LexemeKind::Underscore) && peekKind(1) == LexemeKind::Colon)
    {
        CSTWildcardMatchingPattern* node = createNode<CSTWildcardMatchingPattern>();
        node->underscore = takeToken();
        return finishNode(node, start);
    }
    CSTExpressionMatchingPattern* node = createNode<CSTExpressionMatchingPattern>();
    node->expression = parseTerm();
    return finishNode(node, start);
}

//
// # Conditional Statements
//

const CSTStatement* Parser::parseIfStatement(const StatementStart& start)
{
    CSTIfStatement* node = createNode<CSTIfStatement>();
    node->ifKeyword = takeToken();

    // A name that the condition binds is visible in the body, and not in the `else`
    // clause.
    //
    ParseScope conditionScope;
    enterScope(conditionScope);
    const CSTConditionClause* condition = parseConditionClause();
    declareNamesOfCondition(condition);
    node->condition = condition;
    node->body = parseSubStatement();
    leaveScope(conditionScope);

    node->elseClause = parseOptionalElseClause();
    return finishStatement(node, start);
}

const CSTConditionClause* Parser::parseConditionClause()
{
    // A condition without its `(`, as in `if c { }`, is still the condition, so we
    // parse what follows as one, and the clause lacks its parentheses.
    //
    const NodeStart start = beginNode();
    CSTConditionClause* node = createNode<CSTConditionClause>();
    node->openParenthesis = expectToken(LexemeKind::OpenParenthesis);
    TokenIndex outerRegionEnd = m_regionEnd;
    if (node->openParenthesis != kNoToken)
        outerRegionEnd = beginBracketRegion(node->openParenthesis);

    // A condition that begins with `let` or `var` binds the value of an optional.
    //
    const NodeStart conditionStart = beginNode();
    if (lookUpSyntaxAtMixedPosition(SyntaxClass::Condition) != nullptr)
    {
        CSTOptionalBindingCondition* condition = createNode<CSTOptionalBindingCondition>();
        condition->binding = parseBinding();
        node->condition = finishNode(condition, conditionStart);
    }
    else
    {
        CSTExpressionCondition* condition = createNode<CSTExpressionCondition>();
        condition->expression = parseTerm();
        node->condition = finishNode(condition, conditionStart);
    }
    if (node->openParenthesis != kNoToken)
        node->closeParenthesis = endBracketRegion(node->openParenthesis, outerRegionEnd);
    return finishNode(node, start);
}

void Parser::declareNamesOfCondition(const CSTConditionClause* conditionClause)
{
    const CSTOptionalBindingCondition* bindingCondition =
        as<CSTOptionalBindingCondition>(conditionClause->condition);
    if (bindingCondition == nullptr)
        return;
    declareNamesOfBindingPattern(bindingCondition->binding->pattern);
}

const CSTElseClause* Parser::parseOptionalElseClause()
{
    // The clause belongs to the `if` statement whose body the parser has just parsed,
    // which is the nearest one.
    //
    if (lookUpSyntaxAtSyntaxOnlyPosition(SyntaxClass::ElseClause) == nullptr)
        return nullptr;
    const NodeStart start = beginNode();
    CSTElseClause* node = createNode<CSTElseClause>();
    node->elseKeyword = takeToken();
    node->body = parseSubStatement();
    return finishNode(node, start);
}

const CSTStatement* Parser::parseSwitchStatement(const StatementStart& start)
{
    CSTSwitchStatement* node = createNode<CSTSwitchStatement>();
    node->switchKeyword = takeToken();

    // The subject stands between parentheses. Where the `(` is missing, the subject
    // is whatever term follows.
    //
    node->openParenthesis = expectToken(LexemeKind::OpenParenthesis);
    if (node->openParenthesis != kNoToken)
    {
        const TokenIndex outerRegionEnd = beginBracketRegion(node->openParenthesis);
        node->subject = parseTerm();
        node->closeParenthesis = endBracketRegion(node->openParenthesis, outerRegionEnd);
    }
    else
    {
        node->subject = parseTerm();
    }

    node->openBrace = expectToken(LexemeKind::OpenCurlyBrace);
    if (node->openBrace != kNoToken)
    {
        const TokenIndex outerRegionEnd = beginBracketRegion(node->openBrace);
        node->cases = parseSwitchCasesToRegionEnd();
        node->closeBrace = endBracketRegion(node->openBrace, outerRegionEnd);
    }
    return finishStatement(node, start);
}

const SyntaxDeclaration* Parser::lookUpSwitchLabelSyntax()
{
    const SyntaxDeclaration* syntaxDeclaration =
        lookUpSyntaxAtMixedPosition(SyntaxClass::StatementCore);
    if (syntaxDeclaration == nullptr)
        return nullptr;
    const bool isLabel = syntaxDeclaration->production == CSTNodeClass::CaseLabel ||
                         syntaxDeclaration->production == CSTNodeClass::DefaultLabel;
    return isLabel ? syntaxDeclaration : nullptr;
}

CSTList<CSTSwitchCase> Parser::parseSwitchCasesToRegionEnd()
{
    // The body of a `switch` is one scope, and a list of cases. A case is one or more
    // labels, and then the statements up to the next label.
    //
    ParseScope bodyScope;
    enterScope(bodyScope);
    NodeListBuilder<CSTSwitchCase> cases;
    while (!isAtRegionEnd())
    {
        const NodeStart start = beginNode();
        CSTSwitchCase* node = createNode<CSTSwitchCase>();

        NodeListBuilder<CSTSwitchLabel> labels;
        while (const SyntaxDeclaration* syntaxDeclaration = lookUpSwitchLabelSyntax())
            labels.add(parseSwitchLabel(syntaxDeclaration));
        node->labels = finishList(labels);

        // Statements before the first label of the body belong to no case of the
        // grammar. We report the first of them, and keep them in a case without a
        // label.
        //
        if (labels.getCount() == 0)
            reportUnexpectedToken("'case' or 'default'");

        NodeListBuilder<CSTStatement> statements;
        while (!isAtRegionEnd() && lookUpSwitchLabelSyntax() == nullptr)
            statements.add(parseStatementOfList());
        node->statements = finishList(statements);
        cases.add(finishNode(node, start));
    }
    leaveScope(bodyScope);
    return finishList(cases);
}

const CSTSwitchLabel* Parser::parseSwitchLabel(const SyntaxDeclaration* syntaxDeclaration)
{
    const NodeStart start = beginNode();
    if (syntaxDeclaration->production == CSTNodeClass::DefaultLabel)
    {
        CSTDefaultLabel* node = createNode<CSTDefaultLabel>();
        node->defaultKeyword = takeToken();
        node->colon = expectToken(LexemeKind::Colon);
        return finishNode(node, start);
    }
    SLANG_ASSERT(syntaxDeclaration->production == CSTNodeClass::CaseLabel);
    CSTCaseLabel* node = createNode<CSTCaseLabel>();
    node->caseKeyword = takeToken();
    node->pattern = parseMatchingPattern();
    node->colon = expectToken(LexemeKind::Colon);
    return finishNode(node, start);
}

const CSTStatement* Parser::parseSwitchLabelStatement(
    const SyntaxDeclaration* syntaxDeclaration,
    const StatementStart& start)
{
    // The label stands outside the body of a `switch`, as inside a block of a case. We
    // report it, and keep it as a statement that holds the label alone, so that the
    // statements after it are parsed as they would be without it.
    //
    const SourceRange keywordRange = peekToken().getRange();
    if (syntaxDeclaration->production == CSTNodeClass::DefaultLabel)
        reportErrorAndGoOn(Diagnostics::DefaultOutsideSwitch{.stmt = keywordRange});
    else
        reportErrorAndGoOn(Diagnostics::CaseOutsideSwitch{.stmt = keywordRange});

    CSTSwitchLabelStatement* node = createNode<CSTSwitchLabelStatement>();
    node->label = parseSwitchLabel(syntaxDeclaration);
    return finishStatement(node, start);
}

//
// # Loops
//

bool Parser::doesBracketPairHoldSemicolon(TokenIndex openBracket) const
{
    // An opening bracket without a match holds what follows it in the region.
    //
    const TokenIndex closeBracket = m_tokenList.matchingBrackets[openBracket];
    const TokenIndex end = closeBracket != kNoToken ? closeBracket : m_regionEnd;

    // We look only at the tokens that are directly inside the pair. A `;` inside a
    // bracket pair between them, as in a lambda with a block for a body, belongs to
    // that pair.
    //
    TokenIndex tokenIndex = openBracket + 1;
    while (tokenIndex < end)
    {
        if (m_tokens[tokenIndex].getKind() == LexemeKind::Semicolon)
            return true;
        const TokenIndex indexAfterBracketPair = getIndexAfterBracketPair(tokenIndex);
        tokenIndex = indexAfterBracketPair != kNoToken ? indexAfterBracketPair : tokenIndex + 1;
    }
    return false;
}

const CSTStatement* Parser::parseForStatement(const StatementStart& start)
{
    const TokenIndex forKeyword = takeToken();

    // The two forms of the statement differ in what their parentheses hold, and only
    // the C-style form has a `;` there. A statement without the `(` has the fields of
    // neither form, and we keep it as a `for`-`in` statement that lacks them.
    //
    const bool isCStyle =
        isNext(LexemeKind::OpenParenthesis) && doesBracketPairHoldSemicolon(m_cursor);
    if (isCStyle)
        return parseCStyleForStatement(start, forKeyword);
    return parseForInStatement(start, forKeyword);
}

const CSTStatement* Parser::parseCStyleForStatement(
    const StatementStart& start,
    TokenIndex forKeyword)
{
    CSTCStyleForStatement* node = createNode<CSTCStyleForStatement>();
    node->forKeyword = forKeyword;
    node->openParenthesis = takeToken();
    const TokenIndex outerRegionEnd = beginBracketRegion(node->openParenthesis);

    // A name that the initializer binds is visible in the rest of the statement.
    //
    ParseScope loopScope;
    enterScope(loopScope);
    if (!isNext(LexemeKind::Semicolon))
        node->initializer = parseForInitializer();
    node->firstSemicolon = expectToken(LexemeKind::Semicolon);
    if (!isNext(LexemeKind::Semicolon))
        node->condition = parseTerm();
    node->secondSemicolon = expectToken(LexemeKind::Semicolon);
    if (!isAtRegionEnd())
        node->step = parseForAction();
    node->closeParenthesis = endBracketRegion(node->openParenthesis, outerRegionEnd);
    node->body = parseSubStatement();
    leaveScope(loopScope);
    return finishStatement(node, start);
}

const CSTForInitializer* Parser::parseForInitializer()
{
    if (lookUpSyntaxAtMixedPosition(SyntaxClass::ForInitializer) == nullptr)
        return parseForAction();

    const NodeStart start = beginNode();
    CSTBindingForInitializer* node = createNode<CSTBindingForInitializer>();
    const CSTBinding* binding = parseBinding();
    node->binding = binding;
    declareNamesOfBindingPattern(binding->pattern);
    return finishNode(node, start);
}

const CSTForAction* Parser::parseForAction()
{
    // An action is what an assignment statement or an expression statement holds
    // before its `;`.
    //
    const NodeStart start = beginNode();
    const CSTTerm* term = parseTerm();
    if (isNext(LexemeKind::Equals))
    {
        CSTAssignmentForAction* node = createNode<CSTAssignmentForAction>();
        node->assignment = parseAssignmentAfter(term, start);
        return finishNode(node, start);
    }
    CSTExpressionForAction* node = createNode<CSTExpressionForAction>();
    node->expression = term;
    return finishNode(node, start);
}

const CSTStatement* Parser::parseForInStatement(const StatementStart& start, TokenIndex forKeyword)
{
    CSTForInStatement* node = createNode<CSTForInStatement>();
    node->forKeyword = forKeyword;
    node->openParenthesis = expectToken(LexemeKind::OpenParenthesis);
    TokenIndex outerRegionEnd = m_regionEnd;
    if (node->openParenthesis != kNoToken)
        outerRegionEnd = beginBracketRegion(node->openParenthesis);

    // The variable of the loop is declared by its name alone. A `let` or a `var` before
    // the name is the habit of another form, so we name the rule and skip the keyword.
    // A name to be bound comes first, so the keyword is a keyword only when the token
    // after it is not the `in` that would make it the name.
    //
    const bool isKeywordBeforePattern =
        lookUpSyntaxAtSyntaxOnlyPosition(SyntaxClass::ForInitializer) != nullptr &&
        lookUpSyntaxAtSyntaxOnlyPosition(SyntaxClass::InClause, 1) == nullptr;
    if (isKeywordBeforePattern)
    {
        reportErrorAndGoOn(Diagnostics::ForInLoopVariableCannotHaveKeyword{
            .keyword = String(peekToken().getSpelling()),
            .location = peekToken().getRange()});
        skipTokensUntil(m_cursor + 1);
        skipRejectedTokens();
    }
    const CSTBindingPattern* pattern = parseBindingPattern();
    node->pattern = pattern;

    // Only an `in` clause can follow the pattern, so the place is a syntax-only
    // position.
    //
    if (lookUpSyntaxAtSyntaxOnlyPosition(SyntaxClass::InClause) != nullptr)
    {
        const NodeStart clauseStart = beginNode();
        CSTInClause* inClause = createNode<CSTInClause>();
        inClause->inKeyword = takeToken();
        inClause->sequence = parseTerm();
        node->inClause = finishNode(inClause, clauseStart);
    }
    else
    {
        node->inClause = createMissingNode<CSTInClause>("'in'");
    }
    if (node->openParenthesis != kNoToken)
        node->closeParenthesis = endBracketRegion(node->openParenthesis, outerRegionEnd);

    // The names of the pattern are visible in the body, and not in the sequence.
    //
    ParseScope loopScope;
    enterScope(loopScope);
    declareNamesOfBindingPattern(pattern);
    node->body = parseSubStatement();
    leaveScope(loopScope);
    return finishStatement(node, start);
}

const CSTStatement* Parser::parseWhileStatement(const StatementStart& start)
{
    CSTWhileStatement* node = createNode<CSTWhileStatement>();
    node->whileKeyword = takeToken();

    ParseScope conditionScope;
    enterScope(conditionScope);
    const CSTConditionClause* condition = parseConditionClause();
    declareNamesOfCondition(condition);
    node->condition = condition;
    node->body = parseSubStatement();
    leaveScope(conditionScope);
    return finishStatement(node, start);
}

const CSTStatement* Parser::parseDoStatement(const StatementStart& start)
{
    // What follows the body decides the class of the node, so we parse the fields that
    // the two classes share before we create it. The place after the body is a
    // syntax-only position for the keyword of either clause.
    //
    const TokenIndex doKeyword = takeToken();
    const CSTStatement* body = parseSubStatement();
    if (lookUpSyntaxAtSyntaxOnlyPosition(SyntaxClass::CatchClause) != nullptr)
    {
        CSTDoCatchStatement* node = createNode<CSTDoCatchStatement>();
        node->doKeyword = doKeyword;
        node->body = body;
        NodeListBuilder<CSTCatchClause> catchClauses;
        while (lookUpSyntaxAtSyntaxOnlyPosition(SyntaxClass::CatchClause) != nullptr)
            catchClauses.add(parseCatchClause());
        node->catchClauses = finishList(catchClauses);
        return finishStatement(node, start);
    }

    CSTDoWhileStatement* node = createNode<CSTDoWhileStatement>();
    node->doKeyword = doKeyword;
    node->body = body;
    if (lookUpSyntaxAtSyntaxOnlyPosition(SyntaxClass::DoWhileClause) != nullptr)
        node->whileClause = parseDoWhileClause();
    else
        node->whileClause = createMissingNode<CSTDoWhileClause>("'while' or 'catch'");
    return finishStatement(node, start);
}

const CSTDoWhileClause* Parser::parseDoWhileClause()
{
    const NodeStart start = beginNode();
    CSTDoWhileClause* node = createNode<CSTDoWhileClause>();
    node->whileKeyword = takeToken();

    // The condition is an expression between parentheses: the loop has run its body
    // by the time it tests the condition, so the condition can bind nothing for it.
    //
    node->openParenthesis = expectToken(LexemeKind::OpenParenthesis);
    if (node->openParenthesis != kNoToken)
    {
        const TokenIndex outerRegionEnd = beginBracketRegion(node->openParenthesis);
        node->condition = parseTerm();
        node->closeParenthesis = endBracketRegion(node->openParenthesis, outerRegionEnd);
    }
    else
    {
        node->condition = parseTerm();
    }
    node->semicolon = expectSemicolonOfStatement();
    return finishNode(node, start);
}

const CSTCatchClause* Parser::parseCatchClause()
{
    const NodeStart start = beginNode();
    CSTCatchClause* node = createNode<CSTCatchClause>();
    node->catchKeyword = takeToken();

    // A `(` after `catch` always opens the parameters clause, so a clause without
    // parameters whose body begins with `(` needs braces. The parameters are visible
    // in the body.
    //
    ParseScope clauseScope;
    enterScope(clauseScope);
    if (isNext(LexemeKind::OpenParenthesis))
    {
        const CSTParametersClause* parameters = parseParametersClause();
        declareNamesOfParameters(parameters);
        node->parameters = parameters;
    }
    node->body = parseSubStatement();
    leaveScope(clauseScope);
    return finishNode(node, start);
}

//
// # Jumps
//

const CSTStatement* Parser::parseReturnStatement(const StatementStart& start)
{
    CSTReturnStatement* node = createNode<CSTReturnStatement>();
    node->returnKeyword = takeToken();

    // A token that can begin no term leaves the statement without a value, so that a
    // statement that lacks only its `;` is reported as that.
    //
    if (canBeginTerm(peekKind()))
        node->value = parseTerm();
    node->semicolon = expectSemicolonOfStatement();
    return finishStatement(node, start);
}

const CSTStatement* Parser::parseBreakStatement(const StatementStart& start)
{
    CSTBreakStatement* node = createNode<CSTBreakStatement>();
    node->breakKeyword = takeToken();
    node->label = takeTokenIf(LexemeKind::Identifier);
    node->semicolon = expectSemicolonOfStatement();
    return finishStatement(node, start);
}

const CSTStatement* Parser::parseContinueStatement(const StatementStart& start)
{
    CSTContinueStatement* node = createNode<CSTContinueStatement>();
    node->continueKeyword = takeToken();
    node->label = takeTokenIf(LexemeKind::Identifier);
    node->semicolon = expectSemicolonOfStatement();
    return finishStatement(node, start);
}

const CSTStatement* Parser::parseDiscardStatement(const StatementStart& start)
{
    CSTDiscardStatement* node = createNode<CSTDiscardStatement>();
    node->discardKeyword = takeToken();
    node->semicolon = expectSemicolonOfStatement();
    return finishStatement(node, start);
}

const CSTStatement* Parser::parseDeferStatement(const StatementStart& start)
{
    CSTDeferStatement* node = createNode<CSTDeferStatement>();
    node->deferKeyword = takeToken();
    node->body = parseSubStatement();
    return finishStatement(node, start);
}

//
// # Labels, Assignments and Expressions
//

const CSTStatement* Parser::parseLabeledStatement(const StatementStart& start)
{
    // The caller has seen the identifier and the `:`. The statement after the label is
    // a statement of the scope around it, so a name that it binds is visible after it.
    //
    CSTLabeledStatement* node = createNode<CSTLabeledStatement>();
    node->label = takeToken();
    node->colon = takeToken();
    node->statement = parseStatement();
    return finishStatement(node, start);
}

bool Parser::isDeclarationKeywordInStatementScope()
{
    // The grammar allows no declaration among statements but a binding, which is a
    // statement of its own. A keyword that begins another declaration is also a name
    // that an expression can use, as `property` and `init` are, so we take the keyword
    // to begin a declaration only when a name follows it, which no expression allows.
    //
    if (peekKind(1) != LexemeKind::Identifier)
        return false;
    return lookUpSyntaxAtMixedPosition(SyntaxClass::DeclarationCore) != nullptr;
}

const CSTStatement* Parser::parseDeclarationInStatementScope(const StatementStart& start)
{
    // We report the declaration, and skip it as a whole, so that what is inside it
    // gets no diagnostic of its own.
    //
    StringBuilder declarationPhrase;
    declarationPhrase << "a '" << peekToken().getSpelling() << "' declaration";
    reportErrorAndGoOn(Diagnostics::DeclNotAllowed{
        .declType = declarationPhrase.produceString(),
        .location = peekToken().getRange()});
    skipTokensUntil(findDeclarationEnd(m_tokenList, m_cursor, m_regionEnd));
    skipRejectedTokens();
    return createErrorStatement(start);
}

const CSTStatement* Parser::parseTermStatement(const StatementStart& start)
{
    // The statement begins with a term, and an `=` after the term makes the statement
    // an assignment. The `=` is punctuation, so its kind alone decides.
    //
    const NodeStart termStart = beginNode();
    const CSTTerm* term = parseTerm();
    if (isNext(LexemeKind::Equals))
    {
        CSTAssignmentStatement* node = createNode<CSTAssignmentStatement>();
        node->assignment = parseAssignmentAfter(term, termStart);
        node->semicolon = expectSemicolonOfStatement();
        return finishStatement(node, start);
    }
    CSTExpressionStatement* node = createNode<CSTExpressionStatement>();
    node->expression = term;
    node->semicolon = expectSemicolonOfStatement();
    return finishStatement(node, start);
}

const CSTAssignment* Parser::parseAssignmentAfter(const CSTTerm* target, const NodeStart& start)
{
    // The productions make a conditional the target of the assignment, where the
    // languages that the grammar follows make the assignment part of the last operand
    // of the conditional, so the conditional needs parentheses.
    //
    if (is<CSTConditionalTerm>(target))
    {
        reportErrorAndGoOn(Diagnostics::ConditionalNeedsParentheses{
            .operatorSpelling = String(peekToken().getSpelling()),
            .location = peekToken().getRange()});
    }
    CSTAssignment* node = createNode<CSTAssignment>();
    node->target = target;
    node->equals = takeToken();
    node->value = parseTerm();
    return finishNode(node, start);
}

} // namespace SlangRemastered
