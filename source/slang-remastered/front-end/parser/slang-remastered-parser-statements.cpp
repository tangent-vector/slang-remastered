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
// statement, so the parser adds the name to the innermost scope when the statement
// ends. Each block has a scope, and so has each statement that is the body of another
// statement, so that a name that the body binds does not outlive the body.
//
// Several functions of this file look a keyword up with `lookUpSyntax`, which ignores
// the names that the source text declares. The chapter on syntactic structure makes
// every place a syntax-only position but the start of a statement, of a term, of a
// `Condition` and of a `ForInitializer`, so the keyword of a clause that continues a
// statement, such as `else`, `in`, `while` and `catch`, is a keyword whatever the
// source text declares.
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

    // Every statement that stands inside another statement is parsed by a call of this
    // function.
    //
    NestedConstructScope nestedConstruct(*this);
    if (isNestedTooDeeply())
    {
        reportNestingTooDeep();
        return createErrorStatement(start);
    }

    start.modifiers = parseModifiers(ModifierContext::Statement);
    if (isNext(LexemeKind::OpenCurlyBrace))
        return parseBlockStatement(start);

    // A `;` where a statement begins ends no statement. We skip it, and an error
    // statement stands where it stood, so that a statement that requires a body has
    // one.
    //
    if (isNext(LexemeKind::Semicolon))
    {
        reportErrorWithoutRecovery(Diagnostics::EmptyStatement{.location = peekToken().getRange()});
        skipNextToken();
        return createErrorStatement(start);
    }

    // We look for the keyword of a statement before we look for a label, so `default:`
    // is a label of a `switch`, and not a statement with the label `default`. In every
    // other place, an identifier that can be the name that a construct declares is that
    // name, whatever it spells.
    //
    if (const SyntaxDeclaration* syntaxDeclaration =
            lookUpSyntaxAtMixedPosition(SyntaxClass::StatementCore))
        return parseStatementOfSyntax(syntaxDeclaration, start);

    if (isNext(LexemeKind::Identifier) && peekKind(1) == LexemeKind::Colon)
        return parseLabeledStatement(start);

    if (doesDeclarationBeginInStatementScope())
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
        skipNextToken();
    return statement;
}

const CSTStatement* Parser::parseSubStatement()
{
    // The statement is the body of another statement. It has a scope of its own, so
    // that the name of `if (c) let x = 1;` is not visible after the `if` statement. It
    // does not stand directly in the body of a `switch` statement, whatever the
    // statement that it is the body of does.
    //
    LocalScope bodyScope(*this);
    const bool wasDirectlyInSwitchBody = m_isDirectlyInSwitchBody;
    m_isDirectlyInSwitchBody = false;
    const CSTStatement* statement = parseStatement();
    m_isDirectlyInSwitchBody = wasDirectlyInSwitchBody;
    return statement;
}

const CSTStatement* Parser::parseStatementOfSyntax(
    const SyntaxDeclaration* syntaxDeclaration,
    const StatementStart& start)
{
    switch (syntaxDeclaration->nodeClass)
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

    // The function that parses the body of a `switch` takes the labels that begin a
    // case, so a label that reaches this function stands where the grammar allows
    // none.
    //
    case CSTNodeClass::CaseLabel:
    case CSTNodeClass::DefaultLabel:
        return parseSwitchLabelStatement(syntaxDeclaration, start);

    // The schema of the syntax declarations gives the class no other node class.
    //
    default:
        SLANG_RELEASE_ASSERT(!"a syntax declaration of a statement has no parsing function");
        return createErrorStatement(start);
    }
}

bool Parser::isKeywordOfClauseAfterBody(TokenIndex tokenIndex) const
{
    const Token& token = m_tokens[tokenIndex];
    if (token.getKind() != LexemeKind::Identifier)
        return false;
    const UnownedStringSlice name = token.getSpelling();
    if (findSyntaxDeclaration(name, SyntaxClass::ElseClause) != nullptr)
        return true;
    if (findSyntaxDeclaration(name, SyntaxClass::DoWhileClause) != nullptr)
        return true;
    return findSyntaxDeclaration(name, SyntaxClass::CatchClause) != nullptr;
}

TokenIndex Parser::takeSemicolonOfStatementOrRecover()
{
    if (isNext(LexemeKind::Semicolon))
        return takeToken();
    reportUnexpectedToken("';'");

    // The statement lacks its `;`. What follows is either what would follow the `;`,
    // when the `;` alone is missing, or tokens that fit nowhere. We skip the tokens up
    // to the first place where the source most likely goes on as the grammar has it:
    //
    // - A `;` ends this statement after all.
    // - The source text most often has one statement to a line, so a token that is the
    //   first on its line most likely begins the next statement.
    // - The keyword of a clause that follows the body of a statement, such as `else`,
    //   most likely continues the statement that this statement is the body of.
    //
    // The tokens inside a bracket pair are part of what the pair is part of, whatever
    // lines they stand on, so we pass over each pair in one step. A pair that begins in
    // the region ends in it, so the loop does not pass the end of the region.
    //
    TokenIndex tokenIndex = m_cursor;
    while (tokenIndex < m_regionEnd)
    {
        const Token& token = m_tokens[tokenIndex];
        if (token.getKind() == LexemeKind::Semicolon || token.hasFlag(TokenFlag::FirstOnLine))
            break;
        if (isKeywordOfClauseAfterBody(tokenIndex))
            break;
        tokenIndex = getIndexAfterTokenOrBracketPair(m_tokenList, tokenIndex);
    }
    SLANG_ASSERT(tokenIndex <= m_regionEnd);
    skipTokensUntil(tokenIndex);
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
    CSTBlockStatement* node = createNode<CSTBlockStatement>();
    node->openBrace = takeToken(LexemeKind::OpenCurlyBrace);
    const TokenIndex outerRegionEnd = beginBracketRegion(node->openBrace);

    // The block is a statement scope. Its statements do not stand directly in the body
    // of a `switch` statement, even when the block does.
    //
    {
        LocalScope blockScope(*this);
        const bool wasDirectlyInSwitchBody = m_isDirectlyInSwitchBody;
        m_isDirectlyInSwitchBody = false;
        NodeListBuilder<CSTStatement> statements;
        while (!isAtRegionEnd())
            statements.add(parseStatementOfList());
        node->statements = finishList(statements);
        m_isDirectlyInSwitchBody = wasDirectlyInSwitchBody;
    }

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
    node->semicolon = takeSemicolonOfStatementOrRecover();

    // The names are visible from the end of the statement, and not in the initial
    // value.
    //
    declareNamesOfBindingPattern(binding->pattern);
    return finishStatement(node, start);
}

const CSTBinding* Parser::parseBinding()
{
    const NodeStart start = beginNode();
    CSTBinding* node = createNode<CSTBinding>();
    node->variableKeyword = takeToken(LexemeKind::Identifier);
    node->pattern = parseBindingPattern();
    node->initialValue = parseOptionalInitialValueClause();
    return finishNode(node, start);
}

const CSTBindingPattern* Parser::parseBindingPattern()
{
    const NodeStart start = beginNode();

    // A tuple pattern holds patterns, for each of which this function calls itself.
    //
    NestedConstructScope nestedConstruct(*this);
    if (isNestedTooDeeply())
    {
        reportNestingTooDeep();
        return createErrorNode<CSTErrorBindingPattern>(start);
    }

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
    node->openParenthesis = takeToken(LexemeKind::OpenParenthesis);
    const TokenIndex outerRegionEnd = beginBracketRegion(node->openParenthesis);
    node->elements = parseSeparatedListToRegionEnd<CSTBindingPattern>(
        [this]() { return parseBindingPattern(); });
    if (node->elements.getCount() == 0)
    {
        reportUnexpectedToken("a binding pattern");
    }
    else if (node->elements.getCount() == 1)
    {
        reportErrorWithoutRecovery(Diagnostics::OneElementTuplePattern{
            .location = m_tokens[node->openParenthesis].getRange()});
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
    node->ifKeyword = takeKeyword(SyntaxClass::StatementCore);

    // A name that the condition binds is visible in the body, and not in the `else`
    // clause.
    //
    {
        LocalScope conditionScope(*this);
        const CSTConditionClause* condition = parseConditionClause();
        declareNamesOfCondition(condition);
        node->condition = condition;
        node->body = parseSubStatement();
    }
    node->elseClause = parseOptionalElseClause();
    return finishStatement(node, start);
}

const CSTConditionClause* Parser::parseConditionClause()
{
    // A condition without its `(`, as in `if c { }`, is still the condition, so we
    // parse what follows as one, and the clause lacks its parentheses. When what
    // follows can begin no condition either, as in `if { }`, the whole clause is
    // missing. A condition begins with a term, or with a keyword, which is an
    // identifier as a name is.
    //
    if (!isNext(LexemeKind::OpenParenthesis) && !canBeginTerm(peekKind()))
        return createMissingNode<CSTConditionClause>("'('");

    const NodeStart start = beginNode();
    CSTConditionClause* node = createNode<CSTConditionClause>();
    parseInParentheses(
        node->openParenthesis,
        node->closeParenthesis,
        [&]() { node->condition = parseCondition(); });
    return finishNode(node, start);
}

const CSTCondition* Parser::parseCondition()
{
    // A condition that begins with `let` or `var` binds the value of an optional.
    //
    const NodeStart start = beginNode();
    if (lookUpSyntaxAtMixedPosition(SyntaxClass::Condition) != nullptr)
    {
        CSTOptionalBindingCondition* node = createNode<CSTOptionalBindingCondition>();
        node->binding = parseBinding();
        return finishNode(node, start);
    }
    CSTExpressionCondition* node = createNode<CSTExpressionCondition>();
    node->expression = parseTerm();
    return finishNode(node, start);
}

void Parser::declareNamesOfCondition(const CSTConditionClause* conditionClause)
{
    // A clause that the source lacks holds no condition, and binds no name.
    //
    if (conditionClause->condition == nullptr)
        return;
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
    if (lookUpSyntax(SyntaxClass::ElseClause) == nullptr)
        return nullptr;
    const NodeStart start = beginNode();
    CSTElseClause* node = createNode<CSTElseClause>();
    node->elseKeyword = takeKeyword(SyntaxClass::ElseClause);
    node->body = parseSubStatement();
    return finishNode(node, start);
}

const CSTStatement* Parser::parseSwitchStatement(const StatementStart& start)
{
    CSTSwitchStatement* node = createNode<CSTSwitchStatement>();
    node->switchKeyword = takeKeyword(SyntaxClass::StatementCore);
    parseInParentheses(
        node->openParenthesis,
        node->closeParenthesis,
        [&]() { node->subject = parseTerm(); });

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
    const bool isLabel = syntaxDeclaration->nodeClass == CSTNodeClass::CaseLabel ||
                         syntaxDeclaration->nodeClass == CSTNodeClass::DefaultLabel;
    return isLabel ? syntaxDeclaration : nullptr;
}

CSTList<CSTSwitchCase> Parser::parseSwitchCasesToRegionEnd()
{
    // The body of a `switch` is one scope, and a list of cases. A case is one or more
    // labels, and then the statements up to the next label.
    //
    LocalScope bodyScope(*this);
    const bool wasDirectlyInSwitchBody = m_isDirectlyInSwitchBody;
    m_isDirectlyInSwitchBody = true;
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
    m_isDirectlyInSwitchBody = wasDirectlyInSwitchBody;
    return finishList(cases);
}

const CSTSwitchLabel* Parser::parseSwitchLabel(const SyntaxDeclaration* syntaxDeclaration)
{
    const NodeStart start = beginNode();
    if (syntaxDeclaration->nodeClass == CSTNodeClass::DefaultLabel)
    {
        CSTDefaultLabel* node = createNode<CSTDefaultLabel>();
        node->defaultKeyword = takeKeyword(SyntaxClass::StatementCore);
        node->colon = expectToken(LexemeKind::Colon);
        return finishNode(node, start);
    }
    SLANG_ASSERT(syntaxDeclaration->nodeClass == CSTNodeClass::CaseLabel);
    CSTCaseLabel* node = createNode<CSTCaseLabel>();
    node->caseKeyword = takeKeyword(SyntaxClass::StatementCore);
    node->pattern = parseMatchingPattern();
    node->colon = expectToken(LexemeKind::Colon);
    return finishNode(node, start);
}

const CSTStatement* Parser::parseSwitchLabelStatement(
    const SyntaxDeclaration* syntaxDeclaration,
    const StatementStart& start)
{
    // A label that stands directly in the body of a `switch` reaches this function
    // when modifiers or the label of a labeled statement stand before it, as in
    // `again: case 1:`. The label begins the next case of the body, and what the source
    // lacks is the statement that the tokens before the label belong to. We report
    // that, and leave the label for the function that parses the cases.
    //
    if (m_isDirectlyInSwitchBody)
    {
        reportUnexpectedToken("a statement");
        return createErrorStatement(start);
    }

    // Any other label stands in no body of a `switch`, or inside a statement of one,
    // as in a block of a case. We report it, and keep it as a statement that holds the
    // label alone, so that the statements after it are parsed as they would be without
    // it.
    //
    const SourceRange keywordRange = peekToken().getRange();
    if (syntaxDeclaration->nodeClass == CSTNodeClass::DefaultLabel)
        reportErrorWithoutRecovery(Diagnostics::DefaultOutsideSwitch{.stmt = keywordRange});
    else
        reportErrorWithoutRecovery(Diagnostics::CaseOutsideSwitch{.stmt = keywordRange});

    CSTSwitchLabelStatement* node = createNode<CSTSwitchLabelStatement>();
    node->label = parseSwitchLabel(syntaxDeclaration);
    return finishStatement(node, start);
}

//
// # Loops
//

bool Parser::doesBracketPairAtCursorHoldSemicolon() const
{
    // An opening bracket without a match holds what follows it in the region.
    //
    SLANG_ASSERT(LexemeClasses::kOpeningBracket.contains(peekKind()));
    const TokenIndex closeBracket = m_tokenList.matchingBrackets[m_cursor];
    const TokenIndex end = closeBracket != kNoToken ? closeBracket : m_regionEnd;

    // We look only at the tokens that are directly inside the pair. A `;` inside a
    // bracket pair between them, as in a lambda with a block for a body, belongs to
    // that pair.
    //
    TokenIndex tokenIndex = m_cursor + 1;
    while (tokenIndex < end)
    {
        if (m_tokens[tokenIndex].getKind() == LexemeKind::Semicolon)
            return true;
        tokenIndex = getIndexAfterTokenOrBracketPair(m_tokenList, tokenIndex);
    }
    return false;
}

const CSTStatement* Parser::parseForStatement(const StatementStart& start)
{
    const TokenIndex forKeyword = takeKeyword(SyntaxClass::StatementCore);

    // The two forms of the statement differ in what their parentheses hold, and only
    // the C-style form has a `;` there. A statement without the `(` does not show which
    // form was meant. We make it a `for`-`in` statement, which then lacks its
    // parentheses and what they hold.
    //
    const bool isCStyle =
        isNext(LexemeKind::OpenParenthesis) && doesBracketPairAtCursorHoldSemicolon();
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
    node->openParenthesis = takeToken(LexemeKind::OpenParenthesis);
    const TokenIndex outerRegionEnd = beginBracketRegion(node->openParenthesis);

    // A name that the initializer binds is visible in the rest of the statement.
    //
    LocalScope loopScope(*this);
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
    const CSTBindingPattern* pattern = nullptr;
    parseInParentheses(
        node->openParenthesis,
        node->closeParenthesis,
        [&]()
        {
            // The variable of the loop is declared by its name alone. A `let` or a
            // `var` before the name is the habit of another form, so we name the rule
            // and skip the keyword. The identifier is that keyword only when the token
            // after it is not the `in` that would make it the name of the variable.
            //
            const bool isKeywordBeforePattern =
                lookUpSyntax(SyntaxClass::ForInitializer) != nullptr &&
                lookUpSyntax(SyntaxClass::InClause, 1) == nullptr;
            if (isKeywordBeforePattern)
            {
                reportErrorWithoutRecovery(Diagnostics::ForInLoopVariableCannotHaveKeyword{
                    .keyword = String(peekToken().getSpelling()),
                    .location = peekToken().getRange()});
                skipNextToken();
            }
            pattern = parseBindingPattern();
            node->pattern = pattern;

            if (lookUpSyntax(SyntaxClass::InClause) != nullptr)
                node->inClause = parseInClause();
            else
                node->inClause = createMissingNode<CSTInClause>("'in'");
        });

    // The names of the pattern are visible in the body, and not in the sequence.
    //
    LocalScope loopScope(*this);
    declareNamesOfBindingPattern(pattern);
    node->body = parseSubStatement();
    return finishStatement(node, start);
}

const CSTInClause* Parser::parseInClause()
{
    const NodeStart start = beginNode();
    CSTInClause* node = createNode<CSTInClause>();
    node->inKeyword = takeKeyword(SyntaxClass::InClause);
    node->sequence = parseTerm();
    return finishNode(node, start);
}

const CSTStatement* Parser::parseWhileStatement(const StatementStart& start)
{
    CSTWhileStatement* node = createNode<CSTWhileStatement>();
    node->whileKeyword = takeKeyword(SyntaxClass::StatementCore);

    // A name that the condition binds is visible in the body.
    //
    LocalScope conditionScope(*this);
    const CSTConditionClause* condition = parseConditionClause();
    declareNamesOfCondition(condition);
    node->condition = condition;
    node->body = parseSubStatement();
    return finishStatement(node, start);
}

const CSTStatement* Parser::parseDoStatement(const StatementStart& start)
{
    // What follows the body decides the class of the node, so we parse the fields that
    // the two classes share before we create it.
    //
    const TokenIndex doKeyword = takeKeyword(SyntaxClass::StatementCore);
    const CSTStatement* body = parseSubStatement();
    if (lookUpSyntax(SyntaxClass::CatchClause) != nullptr)
    {
        CSTDoCatchStatement* node = createNode<CSTDoCatchStatement>();
        node->doKeyword = doKeyword;
        node->body = body;
        NodeListBuilder<CSTCatchClause> catchClauses;
        while (lookUpSyntax(SyntaxClass::CatchClause) != nullptr)
            catchClauses.add(parseCatchClause());
        node->catchClauses = finishList(catchClauses);
        return finishStatement(node, start);
    }

    CSTDoWhileStatement* node = createNode<CSTDoWhileStatement>();
    node->doKeyword = doKeyword;
    node->body = body;
    if (lookUpSyntax(SyntaxClass::DoWhileClause) != nullptr)
        node->whileClause = parseDoWhileClause();
    else
        node->whileClause = createMissingNode<CSTDoWhileClause>("'while' or 'catch'");
    return finishStatement(node, start);
}

const CSTDoWhileClause* Parser::parseDoWhileClause()
{
    const NodeStart start = beginNode();
    CSTDoWhileClause* node = createNode<CSTDoWhileClause>();
    node->whileKeyword = takeKeyword(SyntaxClass::DoWhileClause);

    // The condition is an expression between parentheses: the loop has run its body
    // by the time it tests the condition, so the condition can bind nothing for it.
    //
    parseInParentheses(
        node->openParenthesis,
        node->closeParenthesis,
        [&]() { node->condition = parseTerm(); });
    node->semicolon = takeSemicolonOfStatementOrRecover();
    return finishNode(node, start);
}

const CSTCatchClause* Parser::parseCatchClause()
{
    const NodeStart start = beginNode();
    CSTCatchClause* node = createNode<CSTCatchClause>();
    node->catchKeyword = takeKeyword(SyntaxClass::CatchClause);

    // A `(` after `catch` always opens the parameters clause, so a clause without
    // parameters whose body begins with `(` needs braces. The parameters are visible
    // in the body.
    //
    LocalScope clauseScope(*this);
    if (isNext(LexemeKind::OpenParenthesis))
    {
        const CSTParametersClause* parameters = parseParametersClause();
        declareNamesOfParameters(parameters);
        node->parameters = parameters;
    }
    node->body = parseSubStatement();
    return finishNode(node, start);
}

//
// # Jumps
//

const CSTStatement* Parser::parseReturnStatement(const StatementStart& start)
{
    CSTReturnStatement* node = createNode<CSTReturnStatement>();
    node->returnKeyword = takeKeyword(SyntaxClass::StatementCore);

    // A token that can begin no term leaves the statement without a value, so that a
    // statement that lacks only its `;` is reported as that.
    //
    if (canBeginTerm(peekKind()))
        node->value = parseTerm();
    node->semicolon = takeSemicolonOfStatementOrRecover();
    return finishStatement(node, start);
}

const CSTStatement* Parser::parseBreakStatement(const StatementStart& start)
{
    // The label is an identifier, which we take as it is, whatever it spells.
    //
    CSTBreakStatement* node = createNode<CSTBreakStatement>();
    node->breakKeyword = takeKeyword(SyntaxClass::StatementCore);
    node->label = takeTokenIf(LexemeKind::Identifier);
    node->semicolon = takeSemicolonOfStatementOrRecover();
    return finishStatement(node, start);
}

const CSTStatement* Parser::parseContinueStatement(const StatementStart& start)
{
    // The label is an identifier, which we take as it is, whatever it spells.
    //
    CSTContinueStatement* node = createNode<CSTContinueStatement>();
    node->continueKeyword = takeKeyword(SyntaxClass::StatementCore);
    node->label = takeTokenIf(LexemeKind::Identifier);
    node->semicolon = takeSemicolonOfStatementOrRecover();
    return finishStatement(node, start);
}

const CSTStatement* Parser::parseDiscardStatement(const StatementStart& start)
{
    CSTDiscardStatement* node = createNode<CSTDiscardStatement>();
    node->discardKeyword = takeKeyword(SyntaxClass::StatementCore);
    node->semicolon = takeSemicolonOfStatementOrRecover();
    return finishStatement(node, start);
}

const CSTStatement* Parser::parseDeferStatement(const StatementStart& start)
{
    CSTDeferStatement* node = createNode<CSTDeferStatement>();
    node->deferKeyword = takeKeyword(SyntaxClass::StatementCore);
    node->body = parseSubStatement();
    return finishStatement(node, start);
}

//
// # Labels, Assignments and Expressions
//

const CSTStatement* Parser::parseLabeledStatement(const StatementStart& start)
{
    // The statement after the label is a statement of the scope around it, so a name
    // that it binds is visible after it.
    //
    CSTLabeledStatement* node = createNode<CSTLabeledStatement>();
    node->label = takeToken(LexemeKind::Identifier);
    node->colon = takeToken(LexemeKind::Colon);
    node->statement = parseStatement();
    return finishStatement(node, start);
}

bool Parser::doesDeclarationBeginInStatementScope() const
{
    // The grammar allows no declaration among statements but a binding, which is a
    // statement of its own. A keyword that begins another declaration is also a name
    // that an expression can use, as `property` and `init` are, so we take the keyword
    // to begin a declaration only when a name follows it, which no expression allows.
    //
    if (peekKind(1) != LexemeKind::Identifier)
        return false;
    if (lookUpSyntax(SyntaxClass::DeclarationCore) == nullptr)
        return false;

    // The start of a statement is a mixed position, so a declaration of the source text
    // with the name of the keyword makes the identifier an ordinary name. The grammar
    // has no keyword of this class here, so the decision is no mixed-position use, and
    // we record none.
    //
    return !isNameDeclaredInSourceText(peekToken().getSpelling());
}

const CSTStatement* Parser::parseDeclarationInStatementScope(const StatementStart& start)
{
    // We report the declaration, and skip it as a whole, so that what is inside it
    // gets no diagnostic of its own.
    //
    StringBuilder declarationPhrase;
    declarationPhrase << "a '" << peekToken().getSpelling() << "' declaration";
    reportErrorWithoutRecovery(Diagnostics::DeclNotAllowed{
        .declType = declarationPhrase.produceString(),
        .location = peekToken().getRange()});
    skipTokensUntil(findDeclarationEnd(m_tokenList, m_cursor, m_regionEnd));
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
        node->semicolon = takeSemicolonOfStatementOrRecover();
        return finishStatement(node, start);
    }
    CSTExpressionStatement* node = createNode<CSTExpressionStatement>();
    node->expression = term;
    node->semicolon = takeSemicolonOfStatementOrRecover();
    return finishStatement(node, start);
}

const CSTAssignment* Parser::parseAssignmentAfter(const CSTTerm* target, const NodeStart& start)
{
    reportConditionalAsTargetIfAny(target);
    CSTAssignment* node = createNode<CSTAssignment>();
    node->target = target;
    node->equals = takeToken(LexemeKind::Equals);
    node->value = parseTerm();
    return finishNode(node, start);
}

} // namespace SlangRemastered
