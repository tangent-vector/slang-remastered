// slang-remastered-parser-declarations.cpp
#include "slang-remastered/front-end/parser/slang-remastered-operators.h"
#include "slang-remastered/front-end/parser/slang-remastered-parser-internal.h"

//
// # Parsing Declarations
//
// This file implements the functions of `Parser` that parse declarations, modifiers,
// and the clauses of declarations. The comment at the head of
// `slang-remastered-parser.cpp` describes the parser as a whole.
//
// A declaration scope is parsed in two passes, and this file holds the second: the
// first pass has read the name of each declaration of the scope, and the second pass
// parses each declaration in full. `parseDeclarationsToRegionEnd` divides the scope into
// declarations by the rule that `findDeclarationEnd` implements, and makes the tokens of
// each declaration the region while `parseDeclaration` parses it.
//
// A declaration is its modifiers and then a keyword, which decides the form of the
// declaration. `parseDeclarationCore` looks the keyword up and calls the function for
// the form, and each of those functions follows the production of its form in the
// grammar, field by field.
//

namespace SlangRemastered
{

//
// # Declaration Scopes
//

CSTList<CSTDeclaration> Parser::parseDeclarationsToRegionEnd(DeclarationScopeKind scopeKind)
{
    NodeListBuilder<CSTDeclaration> declarations;
    while (!isAtRegionEnd())
    {
        // The start of a declaration is a place from which the parser can go on
        // whatever came before it, so a recovery ends here.
        //
        m_isRecovering = false;

        // A `;` where a declaration begins ends no declaration. It is most often the
        // `;` that the legacy language requires after the `}` of a type.
        //
        if (isNext(LexemeKind::Semicolon))
        {
            reportErrorAndGoOn(Diagnostics::EmptyDeclaration{.location = peekToken().getRange()});
            skipTokensUntil(m_cursor + 1);
            skipRejectedTokens();
            continue;
        }

        const TokenIndex declarationEnd = findDeclarationEnd(m_tokenList, m_cursor, m_regionEnd);
        const TokenIndex outerRegionEnd = beginRegion(declarationEnd);
        declarations.add(parseDeclaration(scopeKind));
        endRegion(outerRegionEnd);
    }
    return finishList(declarations);
}

const CSTDeclaration* Parser::parseDeclaration(DeclarationScopeKind scopeKind)
{
    DeclarationStart start;
    start.nodeStart = beginNode();
    start.scopeKind = scopeKind;
    start.modifiers = parseModifiers(ModifierContext::Declaration);

    // A declaration has a scope of its own for its generic parameters, which are
    // visible from the end of their clause to the end of the declaration, and for its
    // parameters, which are visible in its body.
    //
    ParseScope declarationScope;
    enterScope(declarationScope);
    const CSTDeclaration* declaration = parseDeclarationCore(start);
    leaveScope(declarationScope);
    return declaration;
}

const CSTDeclaration* Parser::parseDeclarationCore(const DeclarationStart& start)
{
    // The start of a declaration is a syntax-only position, so a declaration of the
    // source text with the name of a keyword does not keep the keyword from beginning a
    // declaration. The keywords of the head of a source unit are parsed wherever they
    // stand, and reported where they are out of place.
    //
    const SyntaxDeclaration* syntaxDeclaration =
        lookUpSyntaxAtSyntaxOnlyPosition(SyntaxClass::DeclarationCore);
    if (syntaxDeclaration == nullptr)
        syntaxDeclaration = lookUpSyntaxAtSyntaxOnlyPosition(SyntaxClass::SourceUnitHeader);
    if (syntaxDeclaration == nullptr)
        return parseErrorDeclaration(start);

    checkPlacementOfHeaderDeclaration(start, syntaxDeclaration->production);
    switch (syntaxDeclaration->production)
    {
    case CSTNodeClass::ModuleDeclaration:
        return parseModuleDeclaration(start);
    case CSTNodeClass::ImplementingDeclaration:
        return parseImplementingDeclaration(start);
    case CSTNodeClass::IncludeDeclaration:
        return parseIncludeDeclaration(start);
    case CSTNodeClass::ImportDeclaration:
        return parseImportDeclaration(start);
    case CSTNodeClass::FunctionDeclaration:
        return parseFunctionDeclaration(start);
    case CSTNodeClass::EntryPointDeclaration:
        return parseEntryPointDeclaration(start);
    case CSTNodeClass::ConstructorDeclaration:
        return parseConstructorDeclaration(start);
    case CSTNodeClass::SubscriptDeclaration:
        return parseSubscriptDeclaration(start);
    case CSTNodeClass::PropertyDeclaration:
        return parsePropertyDeclaration(start);
    case CSTNodeClass::VariableDeclaration:
        return parseVariableDeclaration(start);
    case CSTNodeClass::ProgramParameterDeclaration:
        return parseProgramParameterDeclaration(start);
    case CSTNodeClass::StructDeclaration:
        return parseStructDeclaration(start);
    case CSTNodeClass::InterfaceDeclaration:
        return parseInterfaceDeclaration(start);
    case CSTNodeClass::EnumDeclaration:
        return parseEnumDeclaration(start);
    case CSTNodeClass::EnumCaseDeclaration:
        return parseEnumCaseDeclaration(start);
    case CSTNodeClass::ExtensionDeclaration:
        return parseExtensionDeclaration(start);
    case CSTNodeClass::TypeAliasDeclaration:
        return parseTypeAliasDeclaration(start);
    case CSTNodeClass::AssociatedTypeDeclaration:
        return parseAssociatedTypeDeclaration(start);

    // The schema of the syntax declarations gives the two classes no other production.
    //
    default:
        SLANG_RELEASE_ASSERT(!"a syntax declaration of a declaration has no parsing function");
        return parseErrorDeclaration(start);
    }
}

const CSTDeclaration* Parser::parseErrorDeclaration(const DeclarationStart& start)
{
    // The tokens of the region begin no declaration. We choose the diagnostic by what
    // they most likely are.
    //
    const bool followsFunctionWithoutBody = m_semicolonOfLastFunctionWithoutBody != kNoToken &&
                                            m_cursor == m_semicolonOfLastFunctionWithoutBody + 1;
    if (isNext(LexemeKind::OpenCurlyBrace) && followsFunctionWithoutBody)
    {
        // A block directly after the `;` of a function without a body is most likely
        // the body of that function.
        //
        reportError(Diagnostics::UnexpectedBodyAfterSemicolon{.location = peekToken().getRange()});
    }
    else if (start.scopeKind == DeclarationScopeKind::EnumBody && isNext(LexemeKind::Identifier))
    {
        // A name where a `case` declaration is expected is a case of the list form, in
        // a body whose first entry is a declaration.
        //
        reportError(Diagnostics::EnumCaseFormsMixed{.location = peekToken().getRange()});
    }
    else
    {
        reportUnexpectedToken("a declaration");
    }

    // The node holds the modifiers that the parser has taken, and the other tokens of
    // the region as skipped tokens.
    //
    skipTokensUntil(m_regionEnd);
    CSTErrorDeclaration* node = createNode<CSTErrorDeclaration>();
    node->flags |= CSTNodeFlag::ContainsError;
    return finishDeclaration(node, start);
}

void Parser::checkPlacementOfHeaderDeclaration(
    const DeclarationStart& start,
    CSTNodeClass production)
{
    // The grammar gives the module-scope declarations of a source unit an order, which
    // `m_headerStage` follows. Each kind of declaration has the stage that the source
    // unit is in once such a declaration has come, and a declaration is out of place
    // when the source unit is already past the stage in which its kind can come.
    //
    int stageAfterDeclaration = 3;
    int lastStageForDeclaration = 3;
    bool isHeaderDeclaration = true;
    switch (production)
    {
    case CSTNodeClass::ModuleDeclaration:
    case CSTNodeClass::ImplementingDeclaration:
        stageAfterDeclaration = 1;
        lastStageForDeclaration = 0;
        break;
    case CSTNodeClass::IncludeDeclaration:
        stageAfterDeclaration = 1;
        lastStageForDeclaration = 1;
        break;
    case CSTNodeClass::ImportDeclaration:
        stageAfterDeclaration = 2;
        lastStageForDeclaration = 2;
        break;
    default:
        isHeaderDeclaration = false;
        break;
    }

    // A declaration of the head of a source unit is out of place in every other scope.
    //
    const bool isAtModuleScope = start.scopeKind == DeclarationScopeKind::Module;
    const bool isOutOfPlace = !isAtModuleScope || m_headerStage > lastStageForDeclaration;
    if (isHeaderDeclaration && isOutOfPlace)
    {
        reportErrorAndGoOn(Diagnostics::MisplacedHeaderDeclaration{
            .keyword = String(peekToken().getSpelling()),
            .location = peekToken().getRange()});
    }
    if (isAtModuleScope && stageAfterDeclaration > m_headerStage)
        m_headerStage = stageAfterDeclaration;
}

//
// # Modifiers and Attributes
//

CSTList<CSTModifier> Parser::parseModifiers(ModifierContext context)
{
    NodeListBuilder<CSTModifier> modifiers;
    for (;;)
    {
        // An attribute and a rate modifier begin with punctuation, so the parser tells
        // them from a name without a lookup.
        //
        if (isNext(LexemeKind::OpenSquareBracket))
        {
            modifiers.add(parseAttribute());
            continue;
        }
        if (isNext(LexemeKind::At) && context != ModifierContext::EnumCase)
        {
            modifiers.add(parseRateModifier());
            continue;
        }

        // The keyword modifiers of a declaration stand at a syntax-only position. The
        // one keyword modifier of a statement stands where a term can begin, which is
        // a mixed position.
        //
        const SyntaxDeclaration* syntaxDeclaration = nullptr;
        if (context == ModifierContext::Declaration)
            syntaxDeclaration = lookUpSyntaxAtSyntaxOnlyPosition(SyntaxClass::Modifier);
        else if (context == ModifierContext::Statement)
            syntaxDeclaration = lookUpSyntaxAtMixedPosition(SyntaxClass::StatementModifier);
        if (syntaxDeclaration == nullptr)
            break;

        const NodeStart start = beginNode();
        switch (syntaxDeclaration->production)
        {
        case CSTNodeClass::VisibilityModifier:
            {
                CSTVisibilityModifier* modifier = createNode<CSTVisibilityModifier>();
                modifier->keyword = takeToken();
                modifiers.add(finishNode(modifier, start));
                break;
            }
        case CSTNodeClass::FixityModifier:
            {
                CSTFixityModifier* modifier = createNode<CSTFixityModifier>();
                modifier->keyword = takeToken();
                modifiers.add(finishNode(modifier, start));
                break;
            }
        case CSTNodeClass::StaticModifier:
            {
                CSTStaticModifier* modifier = createNode<CSTStaticModifier>();
                modifier->staticKeyword = takeToken();
                modifiers.add(finishNode(modifier, start));
                break;
            }
        default:
            SLANG_RELEASE_ASSERT(!"a syntax declaration of a modifier has no parsing code");
            break;
        }
    }
    return finishList(modifiers);
}

const CSTAttribute* Parser::parseAttribute()
{
    const NodeStart start = beginNode();
    CSTAttribute* node = createNode<CSTAttribute>();
    node->openBracket = takeToken();
    const TokenIndex outerRegionEnd = beginBracketRegion(node->openBracket);
    node->name = parseDottedName();
    if (isNext(LexemeKind::OpenParenthesis))
        node->arguments = parseAttributeArgumentsClause();

    // A pair of brackets holds one attribute. What follows the attribute inside the
    // brackets is most often a second attribute after a comma, as the legacy language
    // allows, so we name the rule, and `endBracketRegion` skips the tokens.
    //
    if (!isAtRegionEnd())
        reportError(Diagnostics::SeveralAttributesInBrackets{.location = peekToken().getRange()});
    node->closeBracket = endBracketRegion(node->openBracket, outerRegionEnd);
    return finishNode(node, start);
}

const CSTRateModifier* Parser::parseRateModifier()
{
    const NodeStart start = beginNode();
    CSTRateModifier* node = createNode<CSTRateModifier>();

    // The `@` is a prefix of the name of the rate, so the name directly follows it.
    //
    if (peekToken().hasFlag(TokenFlag::FollowedBySpace))
        reportErrorAndGoOn(Diagnostics::SpaceAfterRateSign{.location = peekToken().getRange()});
    node->atSign = takeToken();
    node->name = expectToken(LexemeKind::Identifier);
    return finishNode(node, start);
}

CSTSeparatedTokens Parser::parseDottedName()
{
    // A dotted name is one identifier or more, with a `.` between each two. The list
    // holds the separator of an item before the item, so the first item has none.
    //
    List<TokenIndex> items;
    List<TokenIndex> separators;
    items.add(expectToken(LexemeKind::Identifier));
    separators.add(kNoToken);
    while (isNext(LexemeKind::Dot))
    {
        separators.add(takeToken());
        items.add(expectToken(LexemeKind::Identifier));
    }
    return CSTSeparatedTokens(copyToArena(items), copyToArena(separators), items.getCount());
}

//
// # The Declarations of the Head of a Source Unit
//

const CSTDeclaration* Parser::parseModuleDeclaration(const DeclarationStart& start)
{
    CSTModuleDeclaration* node = createNode<CSTModuleDeclaration>();
    node->moduleKeyword = takeToken();
    node->name = expectToken(LexemeKind::Identifier);
    node->semicolon = expectToken(LexemeKind::Semicolon);
    return finishDeclaration(node, start);
}

const CSTDeclaration* Parser::parseImplementingDeclaration(const DeclarationStart& start)
{
    CSTImplementingDeclaration* node = createNode<CSTImplementingDeclaration>();
    node->implementingKeyword = takeToken();
    node->module = parseModuleReference();
    node->semicolon = expectToken(LexemeKind::Semicolon);
    return finishDeclaration(node, start);
}

const CSTDeclaration* Parser::parseIncludeDeclaration(const DeclarationStart& start)
{
    CSTIncludeDeclaration* node = createNode<CSTIncludeDeclaration>();
    node->includeKeyword = takeToken();
    node->module = parseModuleReference();
    node->semicolon = expectToken(LexemeKind::Semicolon);
    return finishDeclaration(node, start);
}

const CSTDeclaration* Parser::parseImportDeclaration(const DeclarationStart& start)
{
    CSTImportDeclaration* node = createNode<CSTImportDeclaration>();
    node->importKeyword = takeToken();
    node->module = parseModuleReference();
    node->semicolon = expectToken(LexemeKind::Semicolon);
    return finishDeclaration(node, start);
}

const CSTModuleReference* Parser::parseModuleReference()
{
    // A module is named by a string literal, which is a path, or by a dotted name.
    //
    const NodeStart start = beginNode();
    if (isNext(LexemeKind::StringLiteral))
    {
        CSTModulePathReference* node = createNode<CSTModulePathReference>();
        node->path = takeToken();
        return finishNode(node, start);
    }
    CSTModuleNameReference* node = createNode<CSTModuleNameReference>();
    node->name = parseDottedName();
    return finishNode(node, start);
}

//
// # Functions
//

const CSTDeclaration* Parser::parseFunctionDeclaration(const DeclarationStart& start)
{
    CSTFunctionDeclaration* node = createNode<CSTFunctionDeclaration>();
    node->funcKeyword = takeToken();
    node->name = parseFunctionName();

    // The generic parameters of a function directly follow a name that is an
    // identifier. After a name that is an operator they can stand apart, so that the
    // `<` is not read as part of the operator.
    //
    const bool isNamedByIdentifier =
        node->name != kNoToken && m_tokens[node->name].getKind() == LexemeKind::Identifier;
    node->signature = parseFunctionSignature(isNamedByIdentifier);
    parseFunctionBody(node->signature->parameters, node->body, node->semicolon);
    return finishDeclaration(node, start);
}

const CSTDeclaration* Parser::parseEntryPointDeclaration(const DeclarationStart& start)
{
    CSTEntryPointDeclaration* node = createNode<CSTEntryPointDeclaration>();
    node->entryPointKeyword = takeToken();
    node->name = parseFunctionName();
    const bool isNamedByIdentifier =
        node->name != kNoToken && m_tokens[node->name].getKind() == LexemeKind::Identifier;
    node->signature = parseFunctionSignature(isNamedByIdentifier);
    parseFunctionBody(node->signature->parameters, node->body, node->semicolon);
    return finishDeclaration(node, start);
}

const CSTDeclaration* Parser::parseConstructorDeclaration(const DeclarationStart& start)
{
    CSTConstructorDeclaration* node = createNode<CSTConstructorDeclaration>();
    node->initKeyword = takeToken();
    node->signature = parseFunctionSignature(true);
    parseFunctionBody(node->signature->parameters, node->body, node->semicolon);
    return finishDeclaration(node, start);
}

TokenIndex Parser::parseFunctionName()
{
    // The name of a function is an identifier or an operator token. The space around an
    // operator token gave it a fixity, which a name does not have, so we take the token
    // whatever its fixity is.
    //
    if (isNext(LexemeKind::Identifier) || LexemeClasses::kOperator.contains(peekKind()))
        return takeToken();
    reportUnexpectedToken("the name of a function");
    return kNoToken;
}

const CSTFunctionSignature* Parser::parseFunctionSignature(bool mustGenericParametersTouch)
{
    // The clauses of a signature come in the order of the fields: generic parameters,
    // parameters, effects, the result type, and requirements.
    //
    const NodeStart start = beginNode();
    CSTFunctionSignature* node = createNode<CSTFunctionSignature>();
    node->genericParameters = parseOptionalGenericParametersClause(mustGenericParametersTouch);
    node->parameters = parseParametersClause();
    node->effects = parseEffectClauses();
    if (isNext(LexemeKind::Arrow))
    {
        const NodeStart resultTypeStart = beginNode();
        CSTResultTypeClause* resultType = createNode<CSTResultTypeClause>();
        resultType->arrow = takeToken();
        resultType->type = parseTerm();
        node->resultType = finishNode(resultType, resultTypeStart);
    }
    node->requirements = parseRequirementClauses();
    return finishNode(node, start);
}

void Parser::parseFunctionBody(
    const CSTParametersClause* parameters,
    const CSTBlockStatement*& outBody,
    TokenIndex& outSemicolon)
{
    // A function has a block for a body, or a `;` in place of one.
    //
    if (isNext(LexemeKind::Semicolon))
    {
        outSemicolon = takeToken();
        m_semicolonOfLastFunctionWithoutBody = outSemicolon;
        return;
    }
    if (!isNext(LexemeKind::OpenCurlyBrace))
    {
        reportUnexpectedToken("'{' or ';'");
        return;
    }

    // The parameters are visible in the body, and not in the signature. An accessor
    // need not have a parameters clause.
    //
    if (parameters != nullptr)
        declareNamesOfParameters(parameters);
    outBody = parseBlockStatement();
}

const CSTParametersClause* Parser::parseParametersClause()
{
    if (!isNext(LexemeKind::OpenParenthesis))
        return createMissingNode<CSTParametersClause>("'('");

    const NodeStart start = beginNode();
    CSTParametersClause* node = createNode<CSTParametersClause>();
    node->openParenthesis = takeToken();
    const TokenIndex outerRegionEnd = beginBracketRegion(node->openParenthesis);
    node->parameters = parseSeparatedListToRegionEnd<CSTParameterDeclaration>(
        [this]() { return parseParameterDeclaration(); });
    node->closeParenthesis = endBracketRegion(node->openParenthesis, outerRegionEnd);
    return finishNode(node, start);
}

const CSTParameterDeclaration* Parser::parseParameterDeclaration()
{
    const NodeStart start = beginNode();
    CSTParameterDeclaration* node = createNode<CSTParameterDeclaration>();
    node->modifiers = parseModifiers(ModifierContext::Parameter);

    // Before the colon stands one identifier, which is the name of the parameter, or
    // two, of which the first is its external label. Nothing else that is a word can
    // stand there, so we take the identifiers as they are, whatever they spell.
    //
    if (isNext(LexemeKind::Identifier) && peekKind(1) == LexemeKind::Identifier)
        node->externalLabel = takeToken();
    node->name = expectToken(LexemeKind::Identifier);
    node->typeAscription = parseTypeAscriptionClause();
    node->defaultValue = parseOptionalDefaultValueClause();
    return finishNode(node, start);
}

void Parser::declareNamesOfParameters(const CSTParametersClause* parameters)
{
    for (Index index = 0; index < parameters->parameters.getCount(); ++index)
        declareNameInScope(parameters->parameters[index]->name);
}

//
// # Generic Parameters
//

void Parser::reportSpaceBeforeAngleBracketIfAny()
{
    // The lexer makes an opening angle bracket of a `<` that touches what follows it,
    // whatever stands before it. The grammar also requires the `<` to touch the name
    // or the keyword before it.
    //
    SLANG_ASSERT(isNext(LexemeKind::OpenAngleBracket));
    if (!peekToken().hasFlag(TokenFlag::PrecededBySpace))
        return;
    reportErrorAndGoOn(Diagnostics::SpaceBeforeAngleBracket{.location = peekToken().getRange()});
}

const CSTGenericParametersClause* Parser::parseOptionalGenericParametersClause(bool mustTouch)
{
    if (!isNext(LexemeKind::OpenAngleBracket))
        return nullptr;
    if (mustTouch)
        reportSpaceBeforeAngleBracketIfAny();

    const NodeStart start = beginNode();
    CSTGenericParametersClause* node = createNode<CSTGenericParametersClause>();
    node->openAngleBracket = takeToken();
    const TokenIndex outerRegionEnd = beginBracketRegion(node->openAngleBracket);
    node->parameters = parseSeparatedListToRegionEnd<CSTGenericParameter>(
        [this]() { return parseGenericParameter(); });

    // The clause has at least one parameter. The next token of an empty clause is its
    // `>`, which we report as standing where a parameter is required.
    //
    if (node->parameters.getCount() == 0)
        reportUnexpectedToken("a generic parameter");
    node->closeAngleBracket = endBracketRegion(node->openAngleBracket, outerRegionEnd);

    // The generic parameters are visible from the end of their clause, and so not in
    // the constraint or the default value of another parameter of the clause.
    //
    for (Index index = 0; index < node->parameters.getCount(); ++index)
    {
        const CSTGenericParameter* parameter = node->parameters[index];
        if (const CSTGenericValueParameter* valueParameter =
                as<CSTGenericValueParameter>(parameter))
            declareNameInScope(valueParameter->name);
        else if (
            const CSTGenericPackParameter* packParameter = as<CSTGenericPackParameter>(parameter))
            declareNameInScope(packParameter->name);
        else if (
            const CSTGenericTypeParameter* typeParameter = as<CSTGenericTypeParameter>(parameter))
            declareNameInScope(typeParameter->name);
    }
    return finishNode(node, start);
}

const CSTGenericParameter* Parser::parseGenericParameter()
{
    const NodeStart start = beginNode();

    // A generic parameter begins with a keyword or with the name of a type parameter. A
    // name to be bound comes first: an identifier that is followed by `,`, by `:`, or
    // by the end of the list is the name of a type parameter, whatever it spells, so a
    // type parameter can have the name of a keyword.
    //
    const LexemeKind kindAfterName = peekKind(1);
    const bool isFollowedAsName = kindAfterName == LexemeKind::Comma ||
                                  kindAfterName == LexemeKind::Colon || isRegionEndAt(1);
    const bool isNameToBeBound = isNext(LexemeKind::Identifier) && isFollowedAsName;
    const SyntaxDeclaration* syntaxDeclaration = nullptr;
    if (!isNameToBeBound)
        syntaxDeclaration = lookUpSyntaxAtSyntaxOnlyPosition(SyntaxClass::GenericParameter);

    // A parameter that begins with no keyword is a type parameter.
    //
    if (syntaxDeclaration == nullptr)
    {
        CSTGenericTypeParameter* node = createNode<CSTGenericTypeParameter>();
        node->name = expectToken(LexemeKind::Identifier);
        node->typeAscription = parseOptionalTypeAscriptionClause();
        node->defaultValue = parseOptionalDefaultValueClause();
        return finishNode(node, start);
    }

    switch (syntaxDeclaration->production)
    {
    case CSTNodeClass::GenericValueParameter:
        {
            CSTGenericValueParameter* node = createNode<CSTGenericValueParameter>();
            node->letKeyword = takeToken();
            node->name = expectToken(LexemeKind::Identifier);
            node->typeAscription = parseTypeAscriptionClause();
            node->defaultValue = parseOptionalDefaultValueClause();
            return finishNode(node, start);
        }
    case CSTNodeClass::GenericPackParameter:
        {
            CSTGenericPackParameter* node = createNode<CSTGenericPackParameter>();
            node->eachKeyword = takeToken();
            node->name = expectToken(LexemeKind::Identifier);
            node->typeAscription = parseOptionalTypeAscriptionClause();
            return finishNode(node, start);
        }
    default:
        SLANG_RELEASE_ASSERT(!"a syntax declaration of a generic parameter has no parsing code");
        return nullptr;
    }
}

//
// # Clauses
//

const CSTTypeAscriptionClause* Parser::parseTypeAscriptionClause()
{
    if (!isNext(LexemeKind::Colon))
        return createMissingNode<CSTTypeAscriptionClause>("':'");
    return parseOptionalTypeAscriptionClause();
}

const CSTTypeAscriptionClause* Parser::parseOptionalTypeAscriptionClause()
{
    if (!isNext(LexemeKind::Colon))
        return nullptr;
    const NodeStart start = beginNode();
    CSTTypeAscriptionClause* node = createNode<CSTTypeAscriptionClause>();
    node->colon = takeToken();
    node->type = parseTerm();
    return finishNode(node, start);
}

const CSTInitialValueClause* Parser::parseOptionalInitialValueClause()
{
    if (!isNext(LexemeKind::Equals))
        return nullptr;
    const NodeStart start = beginNode();
    CSTInitialValueClause* node = createNode<CSTInitialValueClause>();
    node->equals = takeToken();
    node->value = parseTerm();
    return finishNode(node, start);
}

const CSTDefaultValueClause* Parser::parseOptionalDefaultValueClause()
{
    if (!isNext(LexemeKind::Equals))
        return nullptr;
    const NodeStart start = beginNode();
    CSTDefaultValueClause* node = createNode<CSTDefaultValueClause>();
    node->equals = takeToken();
    node->value = parseTerm();
    return finishNode(node, start);
}

const CSTBasesClause* Parser::parseOptionalBasesClause()
{
    if (!isNext(LexemeKind::Colon))
        return nullptr;
    const NodeStart start = beginNode();
    CSTBasesClause* node = createNode<CSTBasesClause>();
    node->colon = takeToken();

    // The list of bases has no brackets around it, so it ends where no comma follows a
    // base. A comma can follow the last base, and what stands after such a comma is
    // what can follow the clause: a `where` clause, a body, a `;`, or nothing.
    //
    List<const CSTNode*> bases;
    List<TokenIndex> separators;
    for (;;)
    {
        bases.add(parseTerm());
        const TokenIndex separator = takeTokenIf(LexemeKind::Comma);
        separators.add(separator);
        if (separator == kNoToken)
            break;
        const bool doesClauseEnd =
            isAtRegionEnd() || isNext(LexemeKind::OpenCurlyBrace) ||
            isNext(LexemeKind::Semicolon) ||
            lookUpSyntaxAtSyntaxOnlyPosition(SyntaxClass::RequirementClause) != nullptr;
        if (doesClauseEnd)
            break;
    }
    node->bases =
        CSTSeparatedList<CSTTerm>(copyToArena(bases), copyToArena(separators), bases.getCount());
    return finishNode(node, start);
}

CSTList<CSTEffectClause> Parser::parseEffectClauses()
{
    // An effect clause begins with a keyword, after a parameter list or after the
    // domain of a function type, which is a syntax-only position.
    //
    NodeListBuilder<CSTEffectClause> effects;
    while (const SyntaxDeclaration* syntaxDeclaration =
               lookUpSyntaxAtSyntaxOnlyPosition(SyntaxClass::EffectClause))
    {
        SLANG_RELEASE_ASSERT(syntaxDeclaration->production == CSTNodeClass::ThrowsClause);
        const NodeStart start = beginNode();
        CSTThrowsClause* node = createNode<CSTThrowsClause>();
        node->throwsKeyword = takeToken();

        // The error type is a prefix term, so that a `->` after it begins the result
        // type of the signature, and is not read as part of the error type.
        //
        node->errorType = parsePrefixTerm();
        effects.add(finishNode(node, start));
    }
    return finishList(effects);
}

CSTList<CSTRequirementClause> Parser::parseRequirementClauses()
{
    // A requirement clause begins with a keyword after a complete term or clause, which
    // is a syntax-only position.
    //
    NodeListBuilder<CSTRequirementClause> requirements;
    while (const SyntaxDeclaration* syntaxDeclaration =
               lookUpSyntaxAtSyntaxOnlyPosition(SyntaxClass::RequirementClause))
    {
        SLANG_RELEASE_ASSERT(syntaxDeclaration->production == CSTNodeClass::WhereClause);
        requirements.add(parseWhereClause());
    }
    return finishList(requirements);
}

const CSTWhereClause* Parser::parseWhereClause()
{
    const NodeStart start = beginNode();
    CSTWhereClause* node = createNode<CSTWhereClause>();
    node->whereKeyword = takeToken();

    // A proposition begins with a prefix term. A `:` after that term makes the
    // proposition a conformance of the term to a type. Otherwise the proposition is an
    // expression, of which the prefix term is the first operand, so that an equality of
    // two types is parsed as any other use of `==`.
    //
    const NodeStart propositionStart = beginNode();
    const CSTTerm* subject = parsePrefixTerm();
    if (isNext(LexemeKind::Colon))
    {
        CSTConformanceProposition* proposition = createNode<CSTConformanceProposition>();
        proposition->subject = subject;
        proposition->colon = takeToken();
        proposition->type = parseTerm();
        node->proposition = finishNode(proposition, propositionStart);
        return finishNode(node, start);
    }
    CSTExpressionProposition* proposition = createNode<CSTExpressionProposition>();
    proposition->expression =
        parseInfixTermAfter(subject, propositionStart, kLowestInfixGroupLevel);
    node->proposition = finishNode(proposition, propositionStart);
    return finishNode(node, start);
}

//
// # Variables
//

const CSTDeclaration* Parser::parseVariableDeclaration(const DeclarationStart& start)
{
    CSTVariableDeclaration* node = createNode<CSTVariableDeclaration>();
    node->variableKeyword = takeToken();
    node->name = expectToken(LexemeKind::Identifier);
    node->typeAscription = parseOptionalTypeAscriptionClause();
    node->initialValue = parseOptionalInitialValueClause();
    node->semicolon = expectToken(LexemeKind::Semicolon);
    return finishDeclaration(node, start);
}

const CSTDeclaration* Parser::parseProgramParameterDeclaration(const DeclarationStart& start)
{
    CSTProgramParameterDeclaration* node = createNode<CSTProgramParameterDeclaration>();
    node->paramKeyword = takeToken();
    node->name = expectToken(LexemeKind::Identifier);
    node->typeAscription = parseOptionalTypeAscriptionClause();
    node->initialValue = parseOptionalInitialValueClause();
    node->semicolon = expectToken(LexemeKind::Semicolon);
    return finishDeclaration(node, start);
}

//
// # Types
//

const CSTDeclaration* Parser::parseStructDeclaration(const DeclarationStart& start)
{
    CSTStructDeclaration* node = createNode<CSTStructDeclaration>();
    node->structKeyword = takeToken();
    node->name = expectToken(LexemeKind::Identifier);
    node->genericParameters = parseOptionalGenericParametersClause(true);
    node->bases = parseOptionalBasesClause();
    node->requirements = parseRequirementClauses();
    node->body = parseDeclarationBody(DeclarationScopeKind::TypeBody);
    return finishDeclaration(node, start);
}

const CSTDeclaration* Parser::parseInterfaceDeclaration(const DeclarationStart& start)
{
    CSTInterfaceDeclaration* node = createNode<CSTInterfaceDeclaration>();
    node->interfaceKeyword = takeToken();
    node->name = expectToken(LexemeKind::Identifier);
    node->genericParameters = parseOptionalGenericParametersClause(true);
    node->bases = parseOptionalBasesClause();
    node->requirements = parseRequirementClauses();
    node->body = parseDeclarationBody(DeclarationScopeKind::TypeBody);
    return finishDeclaration(node, start);
}

const CSTDeclaration* Parser::parseExtensionDeclaration(const DeclarationStart& start)
{
    CSTExtensionDeclaration* node = createNode<CSTExtensionDeclaration>();
    node->extensionKeyword = takeToken();
    node->genericParameters = parseOptionalGenericParametersClause(true);
    node->extendedType = parseTerm();
    node->bases = parseOptionalBasesClause();
    node->requirements = parseRequirementClauses();
    node->body = parseDeclarationBody(DeclarationScopeKind::TypeBody);
    return finishDeclaration(node, start);
}

const CSTDeclaration* Parser::parseTypeAliasDeclaration(const DeclarationStart& start)
{
    CSTTypeAliasDeclaration* node = createNode<CSTTypeAliasDeclaration>();
    node->typealiasKeyword = takeToken();
    node->name = expectToken(LexemeKind::Identifier);
    node->genericParameters = parseOptionalGenericParametersClause(true);
    node->requirements = parseRequirementClauses();
    node->equals = expectToken(LexemeKind::Equals);
    node->type = parseTerm();
    node->semicolon = expectToken(LexemeKind::Semicolon);
    return finishDeclaration(node, start);
}

const CSTDeclaration* Parser::parseAssociatedTypeDeclaration(const DeclarationStart& start)
{
    CSTAssociatedTypeDeclaration* node = createNode<CSTAssociatedTypeDeclaration>();
    node->associatedtypeKeyword = takeToken();
    node->name = expectToken(LexemeKind::Identifier);
    node->bases = parseOptionalBasesClause();
    node->requirements = parseRequirementClauses();
    node->semicolon = expectToken(LexemeKind::Semicolon);
    return finishDeclaration(node, start);
}

const CSTDeclarationBody* Parser::parseDeclarationBody(DeclarationScopeKind scopeKind)
{
    if (!isNext(LexemeKind::OpenCurlyBrace))
        return createMissingNode<CSTDeclarationBody>("'{'");

    const NodeStart start = beginNode();
    CSTDeclarationBody* node = createNode<CSTDeclarationBody>();
    node->openBrace = takeToken();
    const TokenIndex outerRegionEnd = beginBracketRegion(node->openBrace);

    // The body is a declaration scope. The first pass over it gives the scope the names
    // of its declarations, and the second parses the declarations.
    //
    ParseScope bodyScope;
    enterScope(bodyScope);
    declareNamesOfDeclarations(m_tokenList, m_cursor, m_regionEnd, bodyScope);
    node->declarations = parseDeclarationsToRegionEnd(scopeKind);
    leaveScope(bodyScope);

    node->closeBrace = endBracketRegion(node->openBrace, outerRegionEnd);
    return finishNode(node, start);
}

//
// # Enums
//

const CSTDeclaration* Parser::parseEnumDeclaration(const DeclarationStart& start)
{
    CSTEnumDeclaration* node = createNode<CSTEnumDeclaration>();
    node->enumKeyword = takeToken();
    node->name = expectToken(LexemeKind::Identifier);
    node->genericParameters = parseOptionalGenericParametersClause(true);
    node->bases = parseOptionalBasesClause();
    node->requirements = parseRequirementClauses();

    // The body of an enum is a list of cases or a declaration body, and its first entry
    // decides which.
    //
    if (doesEnumBodyBeginWithCaseOfListForm())
        node->caseListBody = parseEnumCaseListBody();
    else
        node->declarationBody = parseDeclarationBody(DeclarationScopeKind::EnumBody);
    return finishDeclaration(node, start);
}

bool Parser::doesEnumBodyBeginWithCaseOfListForm() const
{
    if (!isNext(LexemeKind::OpenCurlyBrace))
        return false;

    // A case of the list form is attributes and then a name, which is followed by a
    // `,`, by an `=`, or by the `}` of the body. We pass over each leading attribute by
    // the match of its `[`, and look at the two tokens after the attributes. Anything
    // else, an empty body included, is a declaration body.
    //
    TokenIndex tokenIndex = m_cursor + 1;
    while (tokenIndex < m_regionEnd &&
           m_tokens[tokenIndex].getKind() == LexemeKind::OpenSquareBracket)
    {
        const TokenIndex indexAfterAttribute = getIndexAfterBracketPair(tokenIndex);
        if (indexAfterAttribute == kNoToken)
            return false;
        tokenIndex = indexAfterAttribute;
    }
    if (tokenIndex + 1 >= m_regionEnd)
        return false;
    if (m_tokens[tokenIndex].getKind() != LexemeKind::Identifier)
        return false;
    const LexemeKind kindAfterName = m_tokens[tokenIndex + 1].getKind();
    return kindAfterName == LexemeKind::Comma || kindAfterName == LexemeKind::Equals ||
           kindAfterName == LexemeKind::CloseCurlyBrace;
}

const CSTEnumCaseListBody* Parser::parseEnumCaseListBody()
{
    const NodeStart start = beginNode();
    CSTEnumCaseListBody* node = createNode<CSTEnumCaseListBody>();
    node->openBrace = takeToken();
    const TokenIndex outerRegionEnd = beginBracketRegion(node->openBrace);

    // The cases are declarations of the body, so their names are visible from the start
    // of the body, as the names of a declaration body are.
    //
    ParseScope bodyScope;
    enterScope(bodyScope);
    declareNamesOfEnumCaseList();
    node->cases = parseSeparatedListToRegionEnd<CSTEnumCase>([this]() { return parseEnumCase(); });
    leaveScope(bodyScope);

    node->closeBrace = endBracketRegion(node->openBrace, outerRegionEnd);
    return finishNode(node, start);
}

void Parser::declareNamesOfEnumCaseList()
{
    // The name of a case is the first token of the case that is not part of an
    // attribute, and a case ends at the next comma that is directly in the body. We
    // read the name of each case, and pass over the rest of it.
    //
    TokenIndex tokenIndex = m_cursor;
    while (tokenIndex < m_regionEnd)
    {
        while (tokenIndex < m_regionEnd &&
               m_tokens[tokenIndex].getKind() == LexemeKind::OpenSquareBracket)
        {
            const TokenIndex indexAfterAttribute = getIndexAfterBracketPair(tokenIndex);
            tokenIndex = indexAfterAttribute != kNoToken ? indexAfterAttribute : tokenIndex + 1;
        }
        if (tokenIndex < m_regionEnd)
            declareNameInScope(tokenIndex);

        while (tokenIndex < m_regionEnd && m_tokens[tokenIndex].getKind() != LexemeKind::Comma)
        {
            const TokenIndex indexAfterBracketPair = getIndexAfterBracketPair(tokenIndex);
            tokenIndex = indexAfterBracketPair != kNoToken ? indexAfterBracketPair : tokenIndex + 1;
        }
        ++tokenIndex;
    }
}

const CSTEnumCase* Parser::parseEnumCase()
{
    const NodeStart start = beginNode();
    CSTEnumCase* node = createNode<CSTEnumCase>();
    node->modifiers = parseModifiers(ModifierContext::EnumCase);
    node->name = expectToken(LexemeKind::Identifier);
    node->initialValue = parseOptionalInitialValueClause();

    // A case that is followed by neither a comma nor the end of the body is most often
    // a `case` declaration, in a body whose first entry is a case of the list form.
    //
    if (node->name != kNoToken && !isNext(LexemeKind::Comma) && !isAtRegionEnd())
        reportError(Diagnostics::EnumCaseFormsMixed{.location = m_tokens[node->name].getRange()});
    return finishNode(node, start);
}

const CSTDeclaration* Parser::parseEnumCaseDeclaration(const DeclarationStart& start)
{
    CSTEnumCaseDeclaration* node = createNode<CSTEnumCaseDeclaration>();
    node->caseKeyword = takeToken();
    node->name = expectToken(LexemeKind::Identifier);
    node->initialValue = parseOptionalInitialValueClause();
    node->semicolon = expectToken(LexemeKind::Semicolon);
    return finishDeclaration(node, start);
}

//
// # Subscripts, Properties and Accessors
//

const CSTDeclaration* Parser::parseSubscriptDeclaration(const DeclarationStart& start)
{
    CSTSubscriptDeclaration* node = createNode<CSTSubscriptDeclaration>();
    node->subscriptKeyword = takeToken();
    node->signature = parseFunctionSignature(true);

    // The parameters of a subscript are visible in the bodies of its accessors.
    //
    declareNamesOfParameters(node->signature->parameters);
    node->body = parseAccessorBody();
    return finishDeclaration(node, start);
}

const CSTDeclaration* Parser::parsePropertyDeclaration(const DeclarationStart& start)
{
    CSTPropertyDeclaration* node = createNode<CSTPropertyDeclaration>();
    node->propertyKeyword = takeToken();
    node->name = expectToken(LexemeKind::Identifier);
    node->typeAscription = parseTypeAscriptionClause();
    node->body = parseAccessorBody();
    return finishDeclaration(node, start);
}

const CSTAccessorBody* Parser::parseAccessorBody()
{
    if (!isNext(LexemeKind::OpenCurlyBrace))
        return createMissingNode<CSTAccessorBody>("'{'");

    const NodeStart start = beginNode();
    CSTAccessorBody* node = createNode<CSTAccessorBody>();
    node->openBrace = takeToken();
    const TokenIndex outerRegionEnd = beginBracketRegion(node->openBrace);

    // An accessor ends as a declaration does, so we divide the body into accessors by
    // the same rule, and make the tokens of each the region while we parse it.
    //
    NodeListBuilder<CSTAccessorDeclaration> accessors;
    while (!isAtRegionEnd())
    {
        m_isRecovering = false;
        const TokenIndex accessorEnd = findDeclarationEnd(m_tokenList, m_cursor, m_regionEnd);
        const TokenIndex outerAccessorRegionEnd = beginRegion(accessorEnd);
        accessors.add(parseAccessorDeclaration());
        endRegion(outerAccessorRegionEnd);
    }
    node->accessors = finishList(accessors);

    // The body has at least one accessor. The next token of an empty body is its `}`,
    // which we report as standing where an accessor is required.
    //
    if (accessors.getCount() == 0)
        reportUnexpectedToken("an accessor");
    node->closeBrace = endBracketRegion(node->openBrace, outerRegionEnd);
    return finishNode(node, start);
}

const CSTAccessorDeclaration* Parser::parseAccessorDeclaration()
{
    const NodeStart start = beginNode();
    const CSTList<CSTModifier> modifiers = parseModifiers(ModifierContext::Declaration);

    // The body of a property or a subscript holds accessors alone, so the place after
    // the modifiers is a syntax-only position. Where the tokens begin no accessor, the
    // node lacks its keyword, and the other tokens of the region are skipped.
    //
    CSTAccessorDeclaration* node = createNode<CSTAccessorDeclaration>();
    node->modifiers = modifiers;
    const SyntaxDeclaration* syntaxDeclaration =
        lookUpSyntaxAtSyntaxOnlyPosition(SyntaxClass::AccessorDeclaration);
    if (syntaxDeclaration == nullptr)
    {
        reportUnexpectedToken("'get', 'set' or 'ref'");
        skipTokensUntil(m_regionEnd);
        return finishNode(node, start);
    }
    node->accessorKeyword = takeToken();

    // An accessor can have parameters of its own, which are visible in its body, and
    // in no other accessor.
    //
    ParseScope accessorScope;
    enterScope(accessorScope);
    if (isNext(LexemeKind::OpenParenthesis))
        node->parameters = parseParametersClause();
    parseFunctionBody(node->parameters, node->body, node->semicolon);
    leaveScope(accessorScope);
    return finishNode(node, start);
}

} // namespace SlangRemastered
