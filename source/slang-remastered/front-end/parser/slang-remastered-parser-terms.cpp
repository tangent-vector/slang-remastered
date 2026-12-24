// slang-remastered-parser-terms.cpp
#include "slang-remastered/front-end/parser/slang-remastered-parser-internal.h"

//
// # Parsing Terms
//
// This file implements the functions of `Parser` that parse terms. The comment at the
// head of `slang-remastered-parser.cpp` describes the parser as a whole.
//
// Types and expressions share one grammar, so a function that parses a clause with a
// type in it parses a term. It calls `parseType`, which parses what `parseTerm` parses,
// and differs from it only in what the parser reports for an `=` after the term.
//
// The grammar gives a term six levels, and the parser has a function for each, which
// calls the function of the next level for its operands:
//
// | Function               | Parses                                                    |
// |------------------------|-----------------------------------------------------------|
// | `parseTerm`            | Lambdas, function types, the terms that begin with        |
// |                        | `throw`, `expand` or a passing mode, and applications of  |
// |                        | the infix operators that bind less tightly than the       |
// |                        | conditional, such as `+=`                                 |
// | `parseConditionalTerm` | Conditionals                                              |
// | `parseInfixTerm`       | Applications of the infix operators that bind more        |
// |                        | tightly than the conditional                              |
// | `parsePrefixTerm`      | Applications of prefix operators, and of `try` and `each` |
// | `parsePostfixTerm`     | Member accesses, calls, subscripts, and applications of   |
// |                        | postfix operators                                         |
// | `parsePrimaryTerm`     | Literals, names, keywords, and terms in parentheses       |
//
// An operator token has a fixity, which the lexer gave it from the space around it,
// and the parser never changes that fixity. The place of an operator token says which
// fixity the grammar requires of it: only a prefix operator can stand where an operand
// begins, and only an infix or a postfix operator can stand after an operand. Where
// the fixity of a token is not one that its place allows, and the grammar has an
// operator with the spelling of the token and a fixity that the place allows, the
// parser reports the token, and goes on as if the token had that fixity. `-` is such a
// token in `a -b`. Where the grammar has no such operator, as for the `!` of `a ! b`,
// the parser reports the token and skips it.
//
// A term can hold terms, so the functions of this file call one another without a
// bound that the grammar sets. The comment on `kMaxNestingDepth` describes the two
// limits by which the parser bounds the depth of the tree, and the functions that call
// themselves, and the loops that apply an operator to a term, enforce them.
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
    if (kind == LexemeKind::Identifier || kind == LexemeKind::OpenParenthesis)
        return true;
    if (LexemeClasses::kLiteral.contains(kind))
        return true;
    if (!LexemeClasses::kOperator.contains(kind))
        return false;
    return getOperatorInfo(kind).isPrefixOperator;
}

//
// # The Levels of a Term
//

const CSTTerm* Parser::parseTerm()
{
    // Every term that stands inside another term is parsed by a call of this function,
    // or by one of the two other functions of this file that have a
    // `NestedConstructScope`.
    //
    NestedConstructScope nestedConstruct(*this);
    if (isNestedTooDeeply())
        return reportTermNestedTooDeeply();

    const NodeStart start = beginNode();
    const CSTTerm* term = nullptr;

    // A term that begins with `(` can be a lambda or a function type, and the token
    // after the matching `)` tells which, before the parser has parsed anything
    // between the parentheses.
    //
    if (isNextTermLambda())
    {
        term = parseLambdaTerm();
    }
    else if (isNextTermFunctionTypeWithParameterTypes())
    {
        term = parseFunctionTypeTermAfter(start, parseParameterTypesClause(), nullptr);
    }
    else if (
        const SyntaxDeclaration* syntaxDeclaration = lookUpSyntaxAtMixedPosition(SyntaxClass::Term))
    {
        term = parseTermOfSyntax(syntaxDeclaration);
    }
    else
    {
        // Any other term begins with a conditional term. An infix term that a `->` or
        // an effect clause follows is the one parameter type of a function type. An
        // infix operator that binds less tightly than the conditional, as a compound
        // assignment operator does, makes the conditional term its left operand.
        //
        term = parseConditionalTerm();
        if (!is<CSTConditionalTerm>(term) && isNextEffectClauseOrArrow())
            term = parseFunctionTypeTermAfter(start, nullptr, term);
        else if (isNextInfixOperatorBelowConditional())
            term = parseInfixTermBelowConditionalAfter(term, start);
    }

    m_endOfLastTerm = m_cursor;
    return term;
}

const CSTTerm* Parser::parseType()
{
    // `reportUnexpectedToken` takes an `=` that directly follows a term for an attempt
    // to assign. An `=` that the grammar does not allow after a type is no such
    // attempt, as in `func f() -> Int = 3`, so we forget where the term ended.
    //
    const CSTTerm* type = parseTerm();
    m_endOfLastTerm = kNoToken;
    return type;
}

const CSTTerm* Parser::reportTermNestedTooDeeply()
{
    const NodeStart start = beginNode();
    reportNestingTooDeep();
    return createErrorNode<CSTErrorTerm>(start);
}

const CSTTerm* Parser::parseTermOfSyntax(const SyntaxDeclaration* syntaxDeclaration)
{
    // Each of these keywords takes a whole term on its right.
    //
    const NodeStart start = beginNode();
    switch (syntaxDeclaration->nodeClass)
    {
    case CSTNodeClass::ThrowTerm:
        {
            CSTThrowTerm* node = createNode<CSTThrowTerm>();
            node->throwKeyword = takeKeyword(SyntaxClass::Term);
            node->operand = parseTerm();
            return finishNode(node, start);
        }
    case CSTNodeClass::ExpandTerm:
        {
            CSTExpandTerm* node = createNode<CSTExpandTerm>();
            node->expandKeyword = takeKeyword(SyntaxClass::Term);
            node->operand = parseTerm();
            return finishNode(node, start);
        }
    case CSTNodeClass::PassingModeTerm:
        {
            CSTPassingModeTerm* node = createNode<CSTPassingModeTerm>();
            node->passingMode = takeKeyword(SyntaxClass::Term);
            node->type = parseType();
            return finishNode(node, start);
        }
    default:
        SLANG_RELEASE_ASSERT(!"a syntax declaration of a term has no parsing code");
        return reportMissingTerm();
    }
}

bool Parser::isNextInfixOperatorBelowConditional() const
{
    if (!LexemeClasses::kOperator.contains(peekKind()))
        return false;
    const OperatorInfo& operatorInfo = getOperatorInfo(peekKind());
    if (!operatorInfo.isInfixOperator)
        return false;
    return operatorInfo.infixLevel < kConditionalLevel;
}

void Parser::reportConditionalAsTargetIfAny(const CSTTerm* target)
{
    // The productions make a conditional the target of an assignment or of a compound
    // assignment, where the languages that the grammar follows make the assignment
    // part of the last operand of the conditional, so the conditional needs
    // parentheses.
    //
    if (!is<CSTConditionalTerm>(target))
        return;
    reportErrorWithoutRecovery(Diagnostics::ConditionalNeedsParentheses{
        .operatorSpelling = String(peekToken().getSpelling()),
        .location = peekToken().getRange()});
}

const CSTTerm* Parser::parseInfixTermBelowConditionalAfter(
    const CSTTerm* left,
    const NodeStart& start)
{
    // An infix operator that binds less tightly than the conditional takes a whole term
    // on its right, so `a += b += c` reads as `a += (b += c)`.
    //
    reportConditionalAsTargetIfAny(left);
    checkOperatorFixity(OperatorFixity::Infix);
    CSTInfixTerm* node = createNode<CSTInfixTerm>();
    node->left = left;
    node->operatorToken = takeToken();
    node->right = parseTerm();
    checkMixOfInfixOperators(node);
    return finishNode(node, start);
}

const CSTTerm* Parser::parseConditionalTerm()
{
    const NodeStart start = beginNode();
    const CSTTerm* condition = parseInfixTerm(kLowestInfixLevelAboveConditional);
    if (!isNext(LexemeKind::QuestionMark))
        return condition;

    // A `?` begins a conditional when a term follows it. Any other `?` after a term is
    // the postfix `?` that the language reserves, as in `int? = none`. We skip it, and
    // the term stands without it.
    //
    if (!canBeginTerm(peekKind(1)))
    {
        reportError(Diagnostics::PostfixQuestionMarkReserved{.location = peekToken().getRange()});
        skipNextToken();
        return condition;
    }

    CSTConditionalTerm* node = createNode<CSTConditionalTerm>();
    node->condition = condition;
    node->questionMark = takeToken(LexemeKind::QuestionMark);
    node->thenTerm = parseTerm();
    node->colon = expectToken(LexemeKind::Colon);

    // The conditional associates to the right: its last operand is a conditional term,
    // for which this function calls itself.
    //
    NestedConstructScope nestedConstruct(*this);
    if (isNestedTooDeeply())
        node->elseTerm = reportTermNestedTooDeeply();
    else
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
    // An operator that binds less tightly than the conditional does not associate to
    // the left, so this function leaves it to `parseTerm`.
    //
    SLANG_ASSERT(minimumLevel >= kLowestInfixLevelAboveConditional);
    for (;;)
    {
        if (!LexemeClasses::kOperator.contains(peekKind()))
            return left;
        const OperatorInfo& operatorInfo = getOperatorInfo(peekKind());

        // `parsePostfixTerm` has taken each operator token after the operand that can
        // be a postfix operator there, so any other stands where only an infix
        // operator can. A token that is no infix operator of the grammar, such as the
        // `!` of `a ! b`, is skipped, because the parser cannot tell what the token
        // was meant to apply to.
        //
        if (!operatorInfo.isInfixOperator)
        {
            const bool isPlacedAsPostfix = peekToken().fixity == OperatorFixity::Postfix;
            reportError(Diagnostics::NoOperatorOfFixity{
                .fixity = isPlacedAsPostfix ? "postfix" : "infix",
                .operatorSpelling = String(peekToken().getSpelling()),
                .location = peekToken().getRange()});
            skipNextToken();
            continue;
        }
        if (operatorInfo.infixLevel < minimumLevel)
            return left;

        // The operator puts a node above `left`, with no recursion of the parser that
        // could bound how high the term grows.
        //
        if (isTooHighForFurtherOperator(left))
        {
            reportNestingTooDeep();
            return left;
        }

        checkOperatorFixity(OperatorFixity::Infix);
        CSTInfixTerm* node = createNode<CSTInfixTerm>();
        node->left = left;
        node->operatorToken = takeToken();
        node->right = parseInfixTerm(operatorInfo.infixLevel + 1);
        checkMixOfInfixOperators(node);
        left = finishNode(node, start);
    }
}

const CSTTerm* Parser::parsePrefixTerm()
{
    // An operator token where an operand begins stands where only a prefix operator
    // can. A token that is no prefix operator of the grammar is skipped, and the
    // operand stands without it.
    //
    while (LexemeClasses::kOperator.contains(peekKind()) &&
           !getOperatorInfo(peekKind()).isPrefixOperator)
    {
        reportError(Diagnostics::NoOperatorOfFixity{
            .fixity = "prefix",
            .operatorSpelling = String(peekToken().getSpelling()),
            .location = peekToken().getRange()});
        skipNextToken();
    }

    const NodeStart start = beginNode();
    if (LexemeClasses::kOperator.contains(peekKind()))
    {
        checkOperatorFixity(OperatorFixity::Prefix);
        CSTPrefixOperatorTerm* node = createNode<CSTPrefixOperatorTerm>();
        node->operatorToken = takeToken();
        node->operand = parseOperandOfPrefixTerm();
        return finishNode(node, start);
    }

    const SyntaxDeclaration* syntaxDeclaration =
        lookUpSyntaxAtMixedPosition(SyntaxClass::PrefixTerm);
    if (syntaxDeclaration == nullptr)
        return parsePostfixTerm();
    switch (syntaxDeclaration->nodeClass)
    {
    case CSTNodeClass::TryTerm:
        {
            CSTTryTerm* node = createNode<CSTTryTerm>();
            node->tryKeyword = takeKeyword(SyntaxClass::PrefixTerm);
            node->operand = parseOperandOfPrefixTerm();
            return finishNode(node, start);
        }
    case CSTNodeClass::EachTerm:
        {
            CSTEachTerm* node = createNode<CSTEachTerm>();
            node->eachKeyword = takeKeyword(SyntaxClass::PrefixTerm);
            node->operand = parseOperandOfPrefixTerm();
            return finishNode(node, start);
        }
    default:
        SLANG_RELEASE_ASSERT(!"a syntax declaration of a prefix term has no parsing code");
        return reportMissingTerm();
    }
}

const CSTTerm* Parser::parseOperandOfPrefixTerm()
{
    // The operand is a prefix term, so `parsePrefixTerm` calls itself through this
    // function.
    //
    NestedConstructScope nestedConstruct(*this);
    if (isNestedTooDeeply())
        return reportTermNestedTooDeeply();
    return parsePrefixTerm();
}

bool Parser::isNextPostfixOperator() const
{
    if (!LexemeClasses::kOperator.contains(peekKind()))
        return false;
    const OperatorInfo& operatorInfo = getOperatorInfo(peekKind());
    if (!operatorInfo.isPostfixOperator)
        return false;

    // A token whose fixity is postfix is meant as a postfix operator. A token of
    // another fixity is a postfix operator all the same when the grammar has no infix
    // operator with its spelling, because it can then be nothing else after an operand,
    // as the `++` of `x ++;` cannot.
    //
    if (peekToken().fixity == OperatorFixity::Postfix)
        return true;
    return !operatorInfo.isInfixOperator;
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
        // A suffix is a member access, the arguments of a call or of a subscript, or a
        // postfix operator. Any other token ends the term. An operator token that is
        // no postfix operator is left for the function that parses infix operators,
        // which reports a token that is out of place.
        //
        const LexemeKind kind = peekKind();
        const bool isSuffixPunctuation = kind == LexemeKind::Dot ||
                                         kind == LexemeKind::OpenParenthesis ||
                                         kind == LexemeKind::OpenSquareBracket;
        if (!isSuffixPunctuation && !isNextPostfixOperator())
            return term;

        // The suffix puts a node above `term`, with no recursion of the parser that
        // could bound how high the term grows.
        //
        if (isTooHighForFurtherOperator(term))
        {
            reportNestingTooDeep();
            return term;
        }

        switch (kind)
        {
        case LexemeKind::Dot:
            term = parseMemberTermAfter(term, start);
            break;

        case LexemeKind::OpenParenthesis:
            {
                CSTCallTerm* node = createNode<CSTCallTerm>();
                node->callee = term;
                node->arguments = parseCallArgumentsClause();
                term = finishNode(node, start);
                break;
            }

        case LexemeKind::OpenSquareBracket:
            {
                CSTSubscriptTerm* node = createNode<CSTSubscriptTerm>();
                node->base = term;
                node->arguments = parseSubscriptArgumentsClause();
                term = finishNode(node, start);
                break;
            }

        default:
            {
                checkOperatorFixity(OperatorFixity::Postfix);
                CSTPostfixOperatorTerm* node = createNode<CSTPostfixOperatorTerm>();
                node->operand = term;
                node->operatorToken = takeToken();
                term = finishNode(node, start);
                break;
            }
        }
    }
}

const CSTTerm* Parser::parseMemberTermAfter(const CSTTerm* base, const NodeStart& start)
{
    CSTMemberTerm* node = createNode<CSTMemberTerm>();
    node->base = base;
    node->dot = takeToken(LexemeKind::Dot);

    // The name of a member is an identifier, which we take as it is, whatever it
    // spells: no syntax declaration makes a keyword of a name after a `.`. A number
    // there is an access to an element of a tuple by its position, which the language
    // reserves, so we skip the number, and the node lacks its name.
    //
    if (LexemeClasses::kNumericLiteral.contains(peekKind()))
    {
        reportError(Diagnostics::TupleElementAccessReserved{.location = peekToken().getRange()});
        skipNextToken();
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
        skipNextToken();
        return createErrorNode<CSTErrorTerm>(start);
    }
    return reportMissingTerm();
}

const CSTTerm* Parser::reportMissingTerm()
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
    const TokenIndex openParenthesis = takeToken(LexemeKind::OpenParenthesis);
    const TokenIndex outerRegionEnd = beginBracketRegion(openParenthesis);
    const CSTSeparatedList<CSTTerm> elements =
        parseSeparatedListToRegionEnd<CSTTerm>([this]() { return parseTerm(); });

    // One term with no comma after it is a term in parentheses. One term with a comma
    // is neither that nor a tuple, and we report it and keep it as a tuple.
    //
    const bool isOneElement = elements.getCount() == 1;
    const bool isParenthesizedTerm = isOneElement && elements.getSeparator(0) == kNoToken;
    if (isOneElement && !isParenthesizedTerm)
    {
        reportErrorWithoutRecovery(Diagnostics::OneElementTuple{
            .location = m_tokens[elements.getSeparator(0)].getRange()});
    }
    const TokenIndex closeParenthesis = endBracketRegion(openParenthesis, outerRegionEnd);
    if (isParenthesizedTerm)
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

bool Parser::isNextTermLambda() const
{
    // The parameters of a lambda stand in parentheses, and a `=>` follows them.
    //
    if (!isNext(LexemeKind::OpenParenthesis))
        return false;
    const TokenIndex indexAfterParentheses = findTokenAfterBracketPairAtCursor();
    if (indexAfterParentheses == kNoToken)
        return false;
    return m_tokens[indexAfterParentheses].getKind() == LexemeKind::DoubleArrow;
}

bool Parser::isNextTermFunctionTypeWithParameterTypes() const
{
    if (!isNext(LexemeKind::OpenParenthesis))
        return false;
    const TokenIndex indexAfterParentheses = findTokenAfterBracketPairAtCursor();
    if (indexAfterParentheses == kNoToken)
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
    // The place after an infix term is a syntax-only position for the keyword of an
    // effect clause: no name can follow a term.
    //
    if (isNext(LexemeKind::Arrow))
        return true;
    return lookUpSyntax(SyntaxClass::EffectClause) != nullptr;
}

const CSTParameterTypesClause* Parser::parseParameterTypesClause()
{
    const NodeStart start = beginNode();
    CSTParameterTypesClause* node = createNode<CSTParameterTypesClause>();
    node->openParenthesis = takeToken(LexemeKind::OpenParenthesis);
    const TokenIndex outerRegionEnd = beginBracketRegion(node->openParenthesis);
    node->types = parseSeparatedListToRegionEnd<CSTTerm>([this]() { return parseType(); });
    node->closeParenthesis = endBracketRegion(node->openParenthesis, outerRegionEnd);
    return finishNode(node, start);
}

const CSTTerm* Parser::parseFunctionTypeTermAfter(
    const NodeStart& start,
    const CSTParameterTypesClause* parameterTypes,
    const CSTTerm* parameterType)
{
    // The effect clauses stand between the domain and the arrow, and the result type
    // is a whole term, so `->` associates to the right.
    //
    SLANG_ASSERT((parameterTypes == nullptr) != (parameterType == nullptr));
    CSTFunctionTypeTerm* node = createNode<CSTFunctionTypeTerm>();
    node->parameterTypes = parameterTypes;
    node->parameterType = parameterType;
    node->effects = parseEffectClauses();
    node->arrow = expectToken(LexemeKind::Arrow);
    node->resultType = parseType();
    return finishNode(node, start);
}

const CSTTerm* Parser::parseLambdaTerm()
{
    const NodeStart start = beginNode();
    CSTLambdaTerm* node = createNode<CSTLambdaTerm>();
    const CSTLambdaParametersClause* parameters = parseLambdaParametersClause();
    node->parameters = parameters;

    // `isNextTermLambda` has seen the `=>` after the parentheses.
    //
    node->doubleArrow = takeToken(LexemeKind::DoubleArrow);

    // The parameters are visible in the body, which is a block or an expression.
    //
    LocalScope lambdaScope(*this);
    for (Index index = 0; index < parameters->parameters.getCount(); ++index)
        declareNameInScope(parameters->parameters[index]->name);
    if (isNext(LexemeKind::OpenCurlyBrace))
        node->blockBody = parseBlockStatement();
    else
        node->expressionBody = parseTerm();
    return finishNode(node, start);
}

const CSTLambdaParametersClause* Parser::parseLambdaParametersClause()
{
    const NodeStart start = beginNode();
    CSTLambdaParametersClause* node = createNode<CSTLambdaParametersClause>();
    node->openParenthesis = takeToken(LexemeKind::OpenParenthesis);
    const TokenIndex outerRegionEnd = beginBracketRegion(node->openParenthesis);
    node->parameters = parseSeparatedListToRegionEnd<CSTLambdaParameter>(
        [this]() { return parseLambdaParameter(); });
    node->closeParenthesis = endBracketRegion(node->openParenthesis, outerRegionEnd);
    return finishNode(node, start);
}

const CSTLambdaParameter* Parser::parseLambdaParameter()
{
    // The name of a parameter is an identifier, which we take as it is, whatever it
    // spells.
    //
    const NodeStart start = beginNode();
    CSTLambdaParameter* node = createNode<CSTLambdaParameter>();
    node->name = expectToken(LexemeKind::Identifier);
    node->typeAscription = parseOptionalTypeAscriptionClause();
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

    const NodeStart start = beginNode();
    reportSpaceBeforeAngleBracketIfAny();
    CSTGenericArgumentsClause* node = createNode<CSTGenericArgumentsClause>();
    node->openAngleBracket = takeToken(LexemeKind::OpenAngleBracket);
    const TokenIndex outerRegionEnd = beginBracketRegion(node->openAngleBracket);
    node->arguments = parseArgumentsToRegionEnd();
    node->closeAngleBracket = endBracketRegion(node->openAngleBracket, outerRegionEnd);
    return finishNode(node, start);
}

CSTSeparatedList<CSTArgument> Parser::parseArgumentsToRegionEnd()
{
    return parseSeparatedListToRegionEnd<CSTArgument>([this]() { return parseArgument(); });
}

const CSTArgument* Parser::parseArgument()
{
    // The grammar has one form of argument so far.
    //
    const NodeStart start = beginNode();
    CSTPositionalArgument* node = createNode<CSTPositionalArgument>();
    node->value = parseTerm();
    return finishNode(node, start);
}

const CSTCallArgumentsClause* Parser::parseCallArgumentsClause()
{
    const NodeStart start = beginNode();
    CSTCallArgumentsClause* node = createNode<CSTCallArgumentsClause>();
    node->openParenthesis = takeToken(LexemeKind::OpenParenthesis);
    const TokenIndex outerRegionEnd = beginBracketRegion(node->openParenthesis);
    node->arguments = parseArgumentsToRegionEnd();
    node->closeParenthesis = endBracketRegion(node->openParenthesis, outerRegionEnd);
    return finishNode(node, start);
}

const CSTSubscriptArgumentsClause* Parser::parseSubscriptArgumentsClause()
{
    const NodeStart start = beginNode();
    CSTSubscriptArgumentsClause* node = createNode<CSTSubscriptArgumentsClause>();
    node->openBracket = takeToken(LexemeKind::OpenSquareBracket);
    const TokenIndex outerRegionEnd = beginBracketRegion(node->openBracket);
    node->arguments = parseArgumentsToRegionEnd();
    node->closeBracket = endBracketRegion(node->openBracket, outerRegionEnd);
    return finishNode(node, start);
}

const CSTAttributeArgumentsClause* Parser::parseAttributeArgumentsClause()
{
    const NodeStart start = beginNode();
    CSTAttributeArgumentsClause* node = createNode<CSTAttributeArgumentsClause>();
    node->openParenthesis = takeToken(LexemeKind::OpenParenthesis);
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
    // and when the two differ, as for the `-` of `a -b`, we report the token, and the
    // caller goes by where the token stands.
    //
    const Token& operatorToken = peekToken();
    if (operatorToken.fixity == expectedFixity)
        return;
    reportErrorWithoutRecovery(Diagnostics::OperatorFixityNotAllowed{
        .operatorSpelling = String(operatorToken.getSpelling()),
        .actualFixity = getFixityPhrase(operatorToken.fixity),
        .expectedFixity = getFixityPhrase(expectedFixity),
        .location = operatorToken.getRange()});
}

void Parser::checkMixOfInfixOperators(const CSTInfixTerm* term)
{
    // The rule that some mixes of infix operators need parentheses is about a term
    // `a P b Q c` with no parentheses, where `P` and `Q` are infix operators. The tree
    // of such a term has one of `P` and `Q` as the operator of its root, and the other
    // as the operator of an operand, which is itself an infix term. An operand in
    // parentheses is a node of another class, so the class of an operand tells whether
    // the rule applies to it.
    //
    const auto checkMix = [this](TokenIndex firstOperator, TokenIndex secondOperator)
    {
        const Token& firstToken = m_tokens[firstOperator];
        const Token& secondToken = m_tokens[secondOperator];
        const InfixOperatorGroup firstGroup = getOperatorInfo(firstToken.getKind()).infixGroup;
        const InfixOperatorGroup secondGroup = getOperatorInfo(secondToken.getKind()).infixGroup;
        if (!doesMixNeedParentheses(firstGroup, secondGroup))
            return;
        reportErrorWithoutRecovery(Diagnostics::OperatorsNeedParentheses{
            .firstOperator = String(firstToken.getSpelling()),
            .secondOperator = String(secondToken.getSpelling()),
            .location = secondToken.getRange()});
    };

    // The operator of a left operand is `P`, and the operator of the term is `Q`.
    //
    if (const CSTInfixTerm* leftOperand = as<CSTInfixTerm>(term->left))
        checkMix(leftOperand->operatorToken, term->operatorToken);

    // The operator of the term is `P`, and the operator of a right operand is `Q`.
    //
    if (const CSTInfixTerm* rightOperand = as<CSTInfixTerm>(term->right))
        checkMix(term->operatorToken, rightOperand->operatorToken);
}

} // namespace SlangRemastered
