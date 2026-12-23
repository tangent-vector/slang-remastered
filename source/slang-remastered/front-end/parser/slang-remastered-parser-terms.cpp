// slang-remastered-parser-terms.cpp
#include "slang-remastered/front-end/parser/slang-remastered-operators.h"
#include "slang-remastered/front-end/parser/slang-remastered-parser-internal.h"

//
// # Parsing Terms
//
// This file implements the functions of `Parser` that parse terms. The comment at the
// head of `slang-remastered-parser.cpp` describes the parser as a whole.
//
// Types and expressions share one grammar, so the parser has no function that parses a
// type: a function that parses a clause with a type in it calls `parseTerm`.
//
// The grammar gives a term five levels, and the parser has a function for each, which
// calls the function of the next level for its operands:
//
// | Function               | Parses                                                    |
// |------------------------|-----------------------------------------------------------|
// | `parseTerm`            | Lambdas, function types, compound assignments, and the    |
// |                        | terms that begin with `throw`, `expand` or a passing mode |
// | `parseConditionalTerm` | Conditionals                                              |
// | `parseInfixTerm`       | Applications of the infix operators of the groups         |
// | `parsePrefixTerm`      | Applications of prefix operators, and of `try` and `each` |
// | `parsePostfixTerm`     | Member accesses, calls, subscripts, and applications of   |
// |                        | postfix operators                                         |
// | `parsePrimaryTerm`     | Literals, names, keywords, and terms in parentheses       |
//
// An operator token has a fixity, which the lexer gave it from the space around it. The
// parser reads that fixity, and never decides one: a `-` is a prefix operator where its
// fixity is prefix. Where the position of an operator token and its fixity disagree,
// the parser reports the token and goes by its position.
//

namespace SlangRemastered
{

/// Get the phrase for the fixity `fixity`, with its article, as a diagnostic about an
/// operator uses it. `fixity` must not be `OperatorFixity::None`.
///
static const char* getFixityPhrase(OperatorFixity fixity)
{
    switch (fixity)
    {
    case OperatorFixity::Prefix:
        return "a prefix";
    case OperatorFixity::Infix:
        return "an infix";
    case OperatorFixity::Postfix:
        return "a postfix";
    default:
        SLANG_RELEASE_ASSERT(!"an operator token has no fixity");
        return "";
    }
}

bool canBeginTerm(LexemeKind kind)
{
    // A term begins with a name or a keyword, a literal, a `(`, or a prefix operator.
    //
    return kind == LexemeKind::Identifier || kind == LexemeKind::OpenParenthesis ||
           LexemeClasses::kLiteral.contains(kind) || LexemeClasses::kOperator.contains(kind);
}

//
// # The Levels of a Term
//

const CSTTerm* Parser::parseTerm()
{
    const NodeStart start = beginNode();
    const CSTTerm* term = nullptr;

    // A term that begins with `(` can be a lambda or a function type, and the token
    // after the matching `)` tells which, before the parser has parsed anything
    // between the parentheses.
    //
    if (doesTermFollowParenthesesAsLambda())
    {
        term = parseLambdaTerm();
    }
    else if (doesTermFollowParenthesesAsFunctionType())
    {
        // The parentheses hold the types of the parameters.
        //
        const NodeStart clauseStart = beginNode();
        CSTParameterTypesClause* parameterTypes = createNode<CSTParameterTypesClause>();
        parameterTypes->openParenthesis = takeToken();
        const TokenIndex outerRegionEnd = beginBracketRegion(parameterTypes->openParenthesis);
        parameterTypes->types =
            parseSeparatedListToRegionEnd<CSTTerm>([this]() { return parseTerm(); });
        parameterTypes->closeParenthesis =
            endBracketRegion(parameterTypes->openParenthesis, outerRegionEnd);
        term = parseFunctionTypeTerm(start, finishNode(parameterTypes, clauseStart), nullptr);
    }
    else if (
        const SyntaxDeclaration* syntaxDeclaration = lookUpSyntaxAtMixedPosition(SyntaxClass::Term))
    {
        term = parseKeywordTerm(syntaxDeclaration);
    }
    else
    {
        term = parseConditionalTerm();

        // An infix term that a `->` or an effect clause follows is the one parameter
        // type of a function type.
        //
        if (!is<CSTConditionalTerm>(term) && isNextEffectClauseOrArrow())
            term = parseFunctionTypeTerm(start, nullptr, term);
    }

    // A compound assignment operator applies to everything that the parser has read,
    // and takes a whole term on its right, so `a += b += c` reads as `a += (b += c)`.
    //
    const bool isNextCompoundAssignmentOperator =
        LexemeClasses::kOperator.contains(peekKind()) &&
        getOperatorInfo(peekKind()).isCompoundAssignmentOperator;
    if (isNextCompoundAssignmentOperator)
    {
        // The productions make a conditional the left operand of the operator, where
        // the languages that the grammar follows make the operator part of the last
        // operand of the conditional, so the conditional needs parentheses.
        //
        if (is<CSTConditionalTerm>(term))
        {
            reportErrorAndGoOn(Diagnostics::ConditionalNeedsParentheses{
                .operatorSpelling = String(peekToken().getSpelling()),
                .location = peekToken().getRange()});
        }
        checkOperatorFixity(OperatorFixity::Infix);
        CSTInfixTerm* node = createNode<CSTInfixTerm>();
        node->left = term;
        node->operatorToken = takeToken();
        node->right = parseTerm();
        term = finishNode(node, start);
    }

    m_endOfLastTerm = m_cursor;
    return term;
}

const CSTTerm* Parser::parseKeywordTerm(const SyntaxDeclaration* syntaxDeclaration)
{
    // Each of these keywords takes a whole term on its right.
    //
    const NodeStart start = beginNode();
    switch (syntaxDeclaration->production)
    {
    case CSTNodeClass::ThrowTerm:
        {
            CSTThrowTerm* node = createNode<CSTThrowTerm>();
            node->throwKeyword = takeToken();
            node->error = parseTerm();
            return finishNode(node, start);
        }
    case CSTNodeClass::ExpandTerm:
        {
            CSTExpandTerm* node = createNode<CSTExpandTerm>();
            node->expandKeyword = takeToken();
            node->operand = parseTerm();
            return finishNode(node, start);
        }
    case CSTNodeClass::PassingModeTerm:
        {
            CSTPassingModeTerm* node = createNode<CSTPassingModeTerm>();
            node->passingMode = takeToken();
            node->type = parseTerm();
            return finishNode(node, start);
        }
    default:
        SLANG_RELEASE_ASSERT(!"a syntax declaration of a term has no parsing code");
        return createErrorTerm();
    }
}

const CSTTerm* Parser::parseConditionalTerm()
{
    const NodeStart start = beginNode();
    const CSTTerm* condition = parseInfixTerm(kLowestInfixGroupLevel);
    if (!isNext(LexemeKind::QuestionMark))
        return condition;

    // A `?` begins a conditional when a term follows it. Any other `?` after a term is
    // the postfix `?` that the language reserves, as in `int? = none`. We skip it, and
    // the term stands without it.
    //
    if (!canBeginTerm(peekKind(1)))
    {
        reportError(Diagnostics::PostfixQuestionMarkReserved{.location = peekToken().getRange()});
        skipTokensUntil(m_cursor + 1);
        skipRejectedTokens();
        return condition;
    }

    // The conditional associates to the right: its last operand is a conditional term,
    // and its middle operand is any term.
    //
    CSTConditionalTerm* node = createNode<CSTConditionalTerm>();
    node->condition = condition;
    node->questionMark = takeToken();
    node->thenTerm = parseTerm();
    node->colon = expectToken(LexemeKind::Colon);
    node->elseTerm = parseConditionalTerm();
    return finishNode(node, start);
}

const CSTTerm* Parser::parseInfixTerm(int minimumLevel)
{
    const NodeStart start = beginNode();
    const CSTTerm* left = parsePrefixTerm();
    return parseInfixTermAfter(left, start, minimumLevel);
}

const CSTTerm* Parser::parseInfixTermAfter(
    const CSTTerm* left,
    const NodeStart& start,
    int minimumLevel)
{
    // We parse the infix operators by precedence climbing. `left` is the operand that
    // the parser has read, and each pass of the loop applies one operator of at least
    // the level `minimumLevel` to it. The right operand of an operator holds only
    // operators of a higher level, so that operators of one level associate to the
    // left, and an operator of a higher level binds more tightly.
    //
    for (;;)
    {
        if (!LexemeClasses::kOperator.contains(peekKind()))
            return left;
        const OperatorInfo& operatorInfo = getOperatorInfo(peekKind());

        // A compound assignment operator ends the infix term. `parseTerm` takes it.
        //
        if (operatorInfo.isCompoundAssignmentOperator)
            return left;

        // Any other operator token after an operand stands where only an infix
        // operator can. A token that is no infix operator of the grammar, such as the
        // `!` of `a ! b`, is skipped, because the parser cannot tell what the token
        // was meant to apply to.
        //
        if (!operatorInfo.isInfixOperatorOfGroup)
        {
            const bool isPlacedAsPostfix = peekToken().fixity == OperatorFixity::Postfix;
            reportError(Diagnostics::NoOperatorOfFixity{
                .fixity = isPlacedAsPostfix ? "postfix" : "infix",
                .operatorSpelling = String(peekToken().getSpelling()),
                .location = peekToken().getRange()});
            skipTokensUntil(m_cursor + 1);
            skipRejectedTokens();
            continue;
        }
        if (operatorInfo.infixLevel < minimumLevel)
            return left;

        checkOperatorFixity(OperatorFixity::Infix);
        CSTInfixTerm* node = createNode<CSTInfixTerm>();
        node->left = left;
        node->operatorToken = takeToken();
        node->right = parseInfixTerm(operatorInfo.infixLevel + 1);
        finishNode(node, start);
        checkMixOfInfixOperators(node);
        left = node;
    }
}

const CSTTerm* Parser::parsePrefixTerm()
{
    const NodeStart start = beginNode();
    if (LexemeClasses::kOperator.contains(peekKind()))
    {
        // An operator token where an operand begins stands where only a prefix operator
        // can. A token that is no prefix operator of the grammar is skipped, and the
        // operand stands without it.
        //
        if (!getOperatorInfo(peekKind()).isPrefixOperator)
        {
            reportError(Diagnostics::NoOperatorOfFixity{
                .fixity = "prefix",
                .operatorSpelling = String(peekToken().getSpelling()),
                .location = peekToken().getRange()});
            skipTokensUntil(m_cursor + 1);
            skipRejectedTokens();
            return parsePrefixTerm();
        }

        checkOperatorFixity(OperatorFixity::Prefix);
        CSTPrefixOperatorTerm* node = createNode<CSTPrefixOperatorTerm>();
        node->operatorToken = takeToken();
        node->operand = parsePrefixTerm();
        return finishNode(node, start);
    }

    const SyntaxDeclaration* syntaxDeclaration =
        lookUpSyntaxAtMixedPosition(SyntaxClass::PrefixTerm);
    if (syntaxDeclaration == nullptr)
        return parsePostfixTerm();
    switch (syntaxDeclaration->production)
    {
    case CSTNodeClass::TryTerm:
        {
            CSTTryTerm* node = createNode<CSTTryTerm>();
            node->tryKeyword = takeToken();
            node->operand = parsePrefixTerm();
            return finishNode(node, start);
        }
    case CSTNodeClass::EachTerm:
        {
            CSTEachTerm* node = createNode<CSTEachTerm>();
            node->eachKeyword = takeToken();
            node->operand = parsePrefixTerm();
            return finishNode(node, start);
        }
    default:
        SLANG_RELEASE_ASSERT(!"a syntax declaration of a prefix term has no parsing code");
        return createErrorTerm();
    }
}

const CSTTerm* Parser::parsePostfixTerm()
{
    // A postfix term is a primary term and then any number of suffixes, each of which
    // applies to everything before it.
    //
    const NodeStart start = beginNode();
    const CSTTerm* term = parsePrimaryTerm();
    for (;;)
    {
        switch (peekKind())
        {
        case LexemeKind::Dot:
            term = parseMemberTerm(term, start);
            continue;

        case LexemeKind::OpenParenthesis:
            {
                CSTCallTerm* node = createNode<CSTCallTerm>();
                node->callee = term;
                node->arguments = parseCallArgumentsClause();
                term = finishNode(node, start);
                continue;
            }

        case LexemeKind::OpenSquareBracket:
            {
                CSTSubscriptTerm* node = createNode<CSTSubscriptTerm>();
                node->base = term;
                node->arguments = parseSubscriptArgumentsClause();
                term = finishNode(node, start);
                continue;
            }

        default:
            break;
        }

        // An operator token is a suffix when its fixity is postfix and the grammar has
        // a postfix operator of its kind. Any other operator token is left for the
        // function that parses infix operators, which reports a token that is out of
        // place.
        //
        const bool isPostfixOperator = LexemeClasses::kOperator.contains(peekKind()) &&
                                       peekToken().fixity == OperatorFixity::Postfix &&
                                       getOperatorInfo(peekKind()).isPostfixOperator;
        if (!isPostfixOperator)
            return term;
        CSTPostfixOperatorTerm* node = createNode<CSTPostfixOperatorTerm>();
        node->operand = term;
        node->operatorToken = takeToken();
        term = finishNode(node, start);
    }
}

const CSTTerm* Parser::parseMemberTerm(const CSTTerm* base, const NodeStart& start)
{
    CSTMemberTerm* node = createNode<CSTMemberTerm>();
    node->base = base;
    node->dot = takeToken();

    // The name of a member is an identifier, which we take as it is, whatever it
    // spells: no syntax declaration makes a keyword of a name after a `.`. A number
    // there is an access to an element of a tuple by its position, which the language
    // reserves, so we skip the number, and the node lacks its name.
    //
    if (LexemeClasses::kNumericLiteral.contains(peekKind()))
    {
        reportError(Diagnostics::TupleElementAccessReserved{.location = peekToken().getRange()});
        skipTokensUntil(m_cursor + 1);
        skipRejectedTokens();
        return finishNode(node, start);
    }
    node->name = expectToken(LexemeKind::Identifier);
    if (node->name != kNoToken)
        node->genericArguments = parseOptionalGenericArgumentsClause();
    return finishNode(node, start);
}

const CSTTerm* Parser::parsePrimaryTerm()
{
    const NodeStart start = beginNode();
    const LexemeKind kind = peekKind();
    if (LexemeClasses::kLiteral.contains(kind))
    {
        CSTLiteralTerm* node = createNode<CSTLiteralTerm>();
        node->literal = takeToken();
        return finishNode(node, start);
    }
    if (kind == LexemeKind::OpenParenthesis)
        return parseParenthesizedOrTupleTerm();

    if (kind == LexemeKind::Identifier)
    {
        // An identifier is a keyword such as `this` or `true`, or a name, which can
        // have generic arguments.
        //
        if (lookUpSyntaxAtMixedPosition(SyntaxClass::PrimaryTerm) != nullptr)
        {
            CSTKeywordTerm* node = createNode<CSTKeywordTerm>();
            node->keyword = takeToken();
            return finishNode(node, start);
        }
        CSTNameTerm* node = createNode<CSTNameTerm>();
        node->name = takeToken();
        node->genericArguments = parseOptionalGenericArgumentsClause();
        return finishNode(node, start);
    }

    // A `_` is no term. It is most often meant as a name that is not used, so we name
    // the rule, and skip the token.
    //
    if (kind == LexemeKind::Underscore)
    {
        reportError(Diagnostics::UnderscoreNotAllowed{.location = peekToken().getRange()});
        skipTokensUntil(m_cursor + 1);
        skipRejectedTokens();
        return createErrorNode<CSTErrorTerm>(start);
    }
    return createErrorTerm();
}

const CSTTerm* Parser::createErrorTerm()
{
    // The next token begins no term. We take nothing, so that the function that asked
    // for the term can go on with that token.
    //
    const NodeStart start = beginNode();
    reportUnexpectedToken("a term");
    return createErrorNode<CSTErrorTerm>(start);
}

const CSTTerm* Parser::parseParenthesizedOrTupleTerm()
{
    // What the parentheses hold decides the class of the node, so we parse the list of
    // terms between them before we create it.
    //
    const NodeStart start = beginNode();
    const TokenIndex openParenthesis = takeToken();
    const TokenIndex outerRegionEnd = beginBracketRegion(openParenthesis);
    const CSTSeparatedList<CSTTerm> elements =
        parseSeparatedListToRegionEnd<CSTTerm>([this]() { return parseTerm(); });

    // One term with no comma after it is a term in parentheses. One term with a comma
    // is neither that nor a tuple, and we report it and keep it as a tuple.
    //
    const bool isOneElement = elements.getCount() == 1;
    if (isOneElement && elements.getSeparator(0) != kNoToken)
    {
        reportErrorAndGoOn(Diagnostics::OneElementTuple{
            .location = m_tokens[elements.getSeparator(0)].getRange()});
    }
    const TokenIndex closeParenthesis = endBracketRegion(openParenthesis, outerRegionEnd);
    if (isOneElement && elements.getSeparator(0) == kNoToken)
    {
        CSTParenthesizedTerm* node = createNode<CSTParenthesizedTerm>();
        node->openParenthesis = openParenthesis;
        node->term = elements[0];
        node->closeParenthesis = closeParenthesis;
        return finishNode(node, start);
    }
    CSTTupleTerm* node = createNode<CSTTupleTerm>();
    node->openParenthesis = openParenthesis;
    node->elements = elements;
    node->closeParenthesis = closeParenthesis;
    return finishNode(node, start);
}

//
// # Lambdas and Function Types
//

bool Parser::doesTermFollowParenthesesAsLambda() const
{
    if (!isNext(LexemeKind::OpenParenthesis))
        return false;
    const TokenIndex indexAfterParentheses = getIndexAfterBracketPair(m_cursor);
    if (indexAfterParentheses == kNoToken || indexAfterParentheses >= m_regionEnd)
        return false;
    return m_tokens[indexAfterParentheses].getKind() == LexemeKind::DoubleArrow;
}

bool Parser::doesTermFollowParenthesesAsFunctionType() const
{
    if (!isNext(LexemeKind::OpenParenthesis))
        return false;
    const TokenIndex indexAfterParentheses = getIndexAfterBracketPair(m_cursor);
    if (indexAfterParentheses == kNoToken || indexAfterParentheses >= m_regionEnd)
        return false;

    // A `->` after the parentheses makes them the parameter types of a function type,
    // and so does a keyword that begins an effect clause. The place after a `)` is a
    // syntax-only position for such a keyword.
    //
    const Token& tokenAfterParentheses = m_tokens[indexAfterParentheses];
    if (tokenAfterParentheses.getKind() == LexemeKind::Arrow)
        return true;
    if (tokenAfterParentheses.getKind() != LexemeKind::Identifier)
        return false;
    return findSyntaxDeclaration(tokenAfterParentheses.getSpelling(), SyntaxClass::EffectClause) !=
           nullptr;
}

bool Parser::isNextEffectClauseOrArrow() const
{
    if (isNext(LexemeKind::Arrow))
        return true;
    return lookUpSyntaxAtSyntaxOnlyPosition(SyntaxClass::EffectClause) != nullptr;
}

const CSTTerm* Parser::parseFunctionTypeTerm(
    const NodeStart& start,
    const CSTParameterTypesClause* parameterTypes,
    const CSTTerm* parameterType)
{
    // The caller has parsed the domain of the function type, which is one of the two
    // arguments, and the other is null. The effect clauses stand between the domain and
    // the arrow, and the result type is a whole term, so `->` associates to the right.
    //
    CSTFunctionTypeTerm* node = createNode<CSTFunctionTypeTerm>();
    node->parameterTypes = parameterTypes;
    node->parameterType = parameterType;
    node->effects = parseEffectClauses();
    node->arrow = expectToken(LexemeKind::Arrow);
    node->resultType = parseTerm();
    return finishNode(node, start);
}

const CSTTerm* Parser::parseLambdaTerm()
{
    const NodeStart start = beginNode();
    CSTLambdaTerm* node = createNode<CSTLambdaTerm>();

    const NodeStart parametersStart = beginNode();
    CSTLambdaParametersClause* parameters = createNode<CSTLambdaParametersClause>();
    parameters->openParenthesis = takeToken();
    const TokenIndex outerRegionEnd = beginBracketRegion(parameters->openParenthesis);
    parameters->parameters = parseSeparatedListToRegionEnd<CSTLambdaParameter>(
        [this]()
        {
            const NodeStart parameterStart = beginNode();
            CSTLambdaParameter* parameter = createNode<CSTLambdaParameter>();
            parameter->name = expectToken(LexemeKind::Identifier);
            parameter->typeAscription = parseOptionalTypeAscriptionClause();
            return finishNode(parameter, parameterStart);
        });
    parameters->closeParenthesis = endBracketRegion(parameters->openParenthesis, outerRegionEnd);
    node->parameters = finishNode(parameters, parametersStart);

    // `doesTermFollowParenthesesAsLambda` has seen the `=>` after the parentheses.
    //
    node->doubleArrow = expectToken(LexemeKind::DoubleArrow);

    // The parameters are visible in the body, which is a block or an expression.
    //
    ParseScope lambdaScope;
    enterScope(lambdaScope);
    for (Index index = 0; index < parameters->parameters.getCount(); ++index)
        declareNameInScope(parameters->parameters[index]->name);
    if (isNext(LexemeKind::OpenCurlyBrace))
        node->blockBody = parseBlockStatement();
    else
        node->expressionBody = parseTerm();
    leaveScope(lambdaScope);
    return finishNode(node, start);
}

//
// # Arguments
//

const CSTGenericArgumentsClause* Parser::parseOptionalGenericArgumentsClause()
{
    // The lexer has decided which `<` tokens are opening angle brackets, so an opening
    // angle bracket after a name begins the generic arguments of the name.
    //
    if (!isNext(LexemeKind::OpenAngleBracket))
        return nullptr;
    reportSpaceBeforeAngleBracketIfAny();

    const NodeStart start = beginNode();
    CSTGenericArgumentsClause* node = createNode<CSTGenericArgumentsClause>();
    node->openAngleBracket = takeToken();
    const TokenIndex outerRegionEnd = beginBracketRegion(node->openAngleBracket);
    node->arguments = parseArgumentsToRegionEnd();
    node->closeAngleBracket = endBracketRegion(node->openAngleBracket, outerRegionEnd);
    return finishNode(node, start);
}

CSTSeparatedList<CSTArgument> Parser::parseArgumentsToRegionEnd()
{
    // Every list of arguments is a list of `Argument`, of which the grammar has one
    // form so far.
    //
    return parseSeparatedListToRegionEnd<CSTArgument>(
        [this]()
        {
            const NodeStart start = beginNode();
            CSTPositionalArgument* argument = createNode<CSTPositionalArgument>();
            argument->value = parseTerm();
            return static_cast<const CSTArgument*>(finishNode(argument, start));
        });
}

const CSTCallArgumentsClause* Parser::parseCallArgumentsClause()
{
    const NodeStart start = beginNode();
    CSTCallArgumentsClause* node = createNode<CSTCallArgumentsClause>();
    node->openParenthesis = takeToken();
    const TokenIndex outerRegionEnd = beginBracketRegion(node->openParenthesis);
    node->arguments = parseArgumentsToRegionEnd();
    node->closeParenthesis = endBracketRegion(node->openParenthesis, outerRegionEnd);
    return finishNode(node, start);
}

const CSTSubscriptArgumentsClause* Parser::parseSubscriptArgumentsClause()
{
    const NodeStart start = beginNode();
    CSTSubscriptArgumentsClause* node = createNode<CSTSubscriptArgumentsClause>();
    node->openBracket = takeToken();
    const TokenIndex outerRegionEnd = beginBracketRegion(node->openBracket);
    node->arguments = parseArgumentsToRegionEnd();
    node->closeBracket = endBracketRegion(node->openBracket, outerRegionEnd);
    return finishNode(node, start);
}

const CSTAttributeArgumentsClause* Parser::parseAttributeArgumentsClause()
{
    const NodeStart start = beginNode();
    CSTAttributeArgumentsClause* node = createNode<CSTAttributeArgumentsClause>();
    node->openParenthesis = takeToken();
    const TokenIndex outerRegionEnd = beginBracketRegion(node->openParenthesis);
    node->arguments = parseArgumentsToRegionEnd();
    node->closeParenthesis = endBracketRegion(node->openParenthesis, outerRegionEnd);
    return finishNode(node, start);
}

//
// # Rules about Operators
//

void Parser::checkOperatorFixity(OperatorFixity expectedFixity)
{
    // The next token is an operator token that stands where only an operator of the
    // fixity `expectedFixity` can. The space around the token gave it its own fixity,
    // and when the two differ, as for the `-` of `a -b`, we report the token and go by
    // where it stands.
    //
    const Token& operatorToken = peekToken();
    if (operatorToken.fixity == expectedFixity)
        return;
    reportErrorAndGoOn(Diagnostics::OperatorFixityNotAllowed{
        .operatorSpelling = String(operatorToken.getSpelling()),
        .actualFixity = getFixityPhrase(operatorToken.fixity),
        .expectedFixity = getFixityPhrase(expectedFixity),
        .location = operatorToken.getRange()});
}

void Parser::checkMixOfInfixOperators(const CSTInfixTerm* term)
{
    // The rule is about a term `a P b Q c` with no parentheses. The tree of such a term
    // has the operator of one of `P` and `Q` at its root, and the other as the root of
    // an operand, which is itself an infix term. An operand in parentheses is a node of
    // another class, so the class of an operand tells whether the rule applies to it.
    //
    const Token& operatorToken = m_tokens[term->operatorToken];
    const InfixOperatorGroup group = getOperatorInfo(operatorToken.getKind()).infixGroup;

    // The operator of a left operand is `P`, and the operator of the term is `Q`.
    //
    if (const CSTInfixTerm* leftOperand = as<CSTInfixTerm>(term->left))
    {
        const Token& leftOperatorToken = m_tokens[leftOperand->operatorToken];
        const InfixOperatorGroup leftGroup =
            getOperatorInfo(leftOperatorToken.getKind()).infixGroup;
        if (doInfixOperatorsNeedParentheses(leftGroup, group))
        {
            reportErrorAndGoOn(Diagnostics::OperatorsNeedParentheses{
                .firstOperator = String(leftOperatorToken.getSpelling()),
                .secondOperator = String(operatorToken.getSpelling()),
                .location = operatorToken.getRange()});
        }
    }

    // The operator of the term is `P`, and the operator of a right operand is `Q`.
    //
    if (const CSTInfixTerm* rightOperand = as<CSTInfixTerm>(term->right))
    {
        const Token& rightOperatorToken = m_tokens[rightOperand->operatorToken];
        const InfixOperatorGroup rightGroup =
            getOperatorInfo(rightOperatorToken.getKind()).infixGroup;
        if (doInfixOperatorsNeedParentheses(group, rightGroup))
        {
            reportErrorAndGoOn(Diagnostics::OperatorsNeedParentheses{
                .firstOperator = String(operatorToken.getSpelling()),
                .secondOperator = String(rightOperatorToken.getSpelling()),
                .location = rightOperatorToken.getRange()});
        }
    }
}

} // namespace SlangRemastered
