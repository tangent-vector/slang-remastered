// slang-remastered-parser-internal.h
#pragma once

//
// This file declares the class `Parser`, which the four `.cpp` files of the parser
// implement between them. Only those files include it. `parser.md` describes the
// approach of the parser, and the comment at the head of `slang-remastered-parser.cpp`
// describes how the implementation is laid out over the files.
//

#include "slang-remastered/front-end/parser/slang-remastered-parser.h"
#include "slang-remastered/front-end/slang-remastered-diagnostics.h"

#include <new>

namespace SlangRemastered
{

/// The names that the source text declares in one scope, as far as the parser needs
/// them.
///
/// The parser asks one question of the scopes around a position: whether the source
/// text declares a given name there. Only a name that is also the name of a syntax
/// declaration can change how the parser reads a token, so a scope records only such
/// names.
///
struct ParseScope
{
    /// The scope around this one, or null for the scope of the module.
    ///
    ParseScope* outer = nullptr;

    /// The names that the scope records. A name can be in the list more than once.
    ///
    List<UnownedStringSlice> names;
};

/// Is the token at `tokenIndex` a *rejected token*: a token that the parser skips
/// wherever it stands, so that no parsing function meets it?
///
/// The rejected tokens are the invalid tokens and the closing brackets that match no
/// opening bracket, both of which the lexer has reported, and the tokens `$` and `$$`,
/// which no production of the grammar takes.
///
bool isRejectedToken(const TokenList& tokenList, TokenIndex tokenIndex);

/// Add the name of the identifier token at `nameToken` to `scope`, when the name is the
/// name of a syntax declaration.
///
/// `nameToken` can be `kNoToken`, or the index of a token that is not an identifier, and
/// the function then does nothing.
///
void declareName(const TokenList& tokenList, TokenIndex nameToken, ParseScope& scope);

/// Get the index of the token after the last token of the declaration that begins at
/// `begin`, in a declaration scope whose tokens end before `scopeEnd`.
///
/// `begin` must be less than `scopeEnd`, and the result is greater than `begin` and at
/// most `scopeEnd`. The chapter on syntactic structure states the rule.
///
TokenIndex findDeclarationEnd(const TokenList& tokenList, TokenIndex begin, TokenIndex scopeEnd);

/// Add to `scope` the name that each declaration between `begin` and `scopeEnd` adds to
/// its declaration scope.
///
/// The function reads only the head of each declaration: its modifiers, its keyword, and
/// the name after the keyword.
///
void declareNamesOfDeclarations(
    const TokenList& tokenList,
    TokenIndex begin,
    TokenIndex scopeEnd,
    ParseScope& scope);

/// Can a token of the kind `kind` begin a term?
///
/// The answer is an estimate that errs toward yes: every token that begins a term has
/// such a kind, and so has an operator token that is no prefix operator.
///
bool canBeginTerm(LexemeKind kind);

/// Parses one source unit.
///
class Parser
{
public:
    /// Create a parser for the source unit with the token list `tokenList`.
    ///
    /// `moduleScope` holds the names that the source units of the module declare at
    /// module scope, and the parser does not change it.
    ///
    Parser(
        const TokenList& tokenList,
        ParseScope& moduleScope,
        MemoryArena& arena,
        DiagnosticSink* sink);

    /// Parse the source unit. A parser parses its source unit once.
    ///
    ParsedSourceUnit parseSourceUnit();

private:
    //
    // # Tokens and Regions
    //
    // `slang-remastered-parser.cpp` implements the functions of this section, and of
    // the three sections that follow it.
    //

    /// Has the parser taken every token of the region that it is parsing?
    ///
    bool isAtRegionEnd() const { return m_cursor >= m_regionEnd; }

    /// Is the token `offset` tokens after the next token outside the region?
    ///
    bool isRegionEndAt(Index offset) const { return m_cursor + offset >= m_regionEnd; }

    /// Get the token `offset` tokens after the next token of the region. Past the end
    /// of the region, the result is the end-of-source-unit token, so that code that
    /// tests the kind of the next token need not test for the end of the region first.
    ///
    const Token& peekToken(Index offset = 0) const;

    /// Get the kind of the token that `peekToken(offset)` returns.
    ///
    LexemeKind peekKind(Index offset = 0) const { return peekToken(offset).getKind(); }

    /// Is the next token of the region of the kind `kind`?
    ///
    bool isNext(LexemeKind kind) const { return peekKind() == kind; }

    /// Take the next token of the region, and return its index. The parser must not be
    /// at the end of the region.
    ///
    TokenIndex takeToken();

    /// Take the next token of the region when it is of the kind `kind`. Returns its
    /// index, or `kNoToken` when it is of another kind.
    ///
    TokenIndex takeTokenIf(LexemeKind kind);

    /// Take the next token of the region, which the grammar requires to be of the kind
    /// `kind`. When it is of another kind, the function reports the error, takes
    /// nothing, and returns `kNoToken`.
    ///
    TokenIndex expectToken(LexemeKind kind);

    /// Skip each rejected token at the cursor, as `isRejectedToken` defines one, so
    /// that the next token is one that a production can take. Every function that moves
    /// the cursor calls this function afterward.
    ///
    void skipRejectedTokens();

    /// Skip the tokens from the cursor up to, but not including, the token at `end`,
    /// which is at most the end of the region.
    ///
    void skipTokensUntil(TokenIndex end);

    /// Skip the tokens that remain in the region, and report the first of them as
    /// unexpected.
    ///
    void skipRestOfRegion();

    /// Make the tokens before `regionEnd` the region. Returns the end of the region
    /// that the parser was parsing, for `endRegion`.
    ///
    TokenIndex beginRegion(TokenIndex regionEnd);

    /// Skip what remains of the region, and make the tokens before `outerRegionEnd` the
    /// region again.
    ///
    void endRegion(TokenIndex outerRegionEnd);

    /// Make the tokens inside the bracket pair that `openBracket` opens the region.
    /// `openBracket` is the index of the opening bracket, which the parser has just
    /// taken. Returns the end of the region that the parser was parsing, for
    /// `endBracketRegion`.
    ///
    TokenIndex beginBracketRegion(TokenIndex openBracket);

    /// Skip what remains inside the bracket pair that `openBracket` opens, make the
    /// tokens before `outerRegionEnd` the region again, and take the closing bracket.
    /// Returns the index of the closing bracket, or `kNoToken` when the lexer found no
    /// match for the opening bracket.
    ///
    TokenIndex endBracketRegion(TokenIndex openBracket, TokenIndex outerRegionEnd);

    /// Get the index of the token after the bracket pair that the token at `openBracket`
    /// opens, or `kNoToken` when the token is no opening bracket with a match.
    ///
    TokenIndex getIndexAfterBracketPair(TokenIndex openBracket) const;

    //
    // # Errors
    //

    /// Record a syntax error, and report `diagnostic` unless the parser is recovering
    /// from an earlier error. The parser is recovering afterward.
    ///
    template<typename TDiagnostic>
    void reportError(const TDiagnostic& diagnostic)
    {
        ++m_errorCount;
        if (!m_isRecovering)
            m_sink->diagnose(diagnostic);
        m_isRecovering = true;
    }

    /// Record a syntax error that does not disturb the parse, and report `diagnostic`
    /// unless the parser is recovering from an earlier error.
    ///
    /// The error is one after which the parser knows what the tokens that follow are,
    /// such as two operators that need parentheses, so the parser is not recovering
    /// afterward unless it was before.
    ///
    template<typename TDiagnostic>
    void reportErrorAndGoOn(const TDiagnostic& diagnostic)
    {
        ++m_errorCount;
        if (!m_isRecovering)
            m_sink->diagnose(diagnostic);
    }

    /// Report that the next token is not what the grammar requires. `expected` names
    /// what the grammar requires, as a diagnostic names it: `';'`, `identifier`, `a term`.
    ///
    void reportUnexpectedToken(const char* expected);

    /// Get the phrase by which a diagnostic names the token at `tokenIndex`.
    ///
    String describeToken(TokenIndex tokenIndex) const;

    //
    // # Nodes
    //

    /// Where a node begins: what `finishNode` needs to know about the state of the
    /// parser before the first token of the node.
    ///
    struct NodeStart
    {
        /// The index of the first token of the node.
        ///
        TokenIndex firstToken;

        /// The number of syntax errors that the parser had recorded.
        ///
        Index errorCount;
    };

    /// Get the start of a node whose first token is the next token.
    ///
    NodeStart beginNode() const { return NodeStart{m_cursor, m_errorCount}; }

    /// Create a node of the class of `T`, with every field empty.
    ///
    template<typename T>
    T* createNode()
    {
        T* node = new (m_arena.allocateAligned(sizeof(T), alignof(T))) T();
        node->nodeClass = T::kClass;
        return node;
    }

    /// Finish `node`, which began at `start` and whose last token is the token that the
    /// parser took last: set its first and its last token, and give it the flag
    /// `ContainsError` when the parser has recorded a syntax error since `start`.
    ///
    template<typename T>
    T* finishNode(T* node, const NodeStart& start)
    {
        node->firstToken = start.firstToken;
        node->lastToken = m_cursor - 1;
        if (m_errorCount != start.errorCount)
            node->flags |= CSTNodeFlag::ContainsError;
        return node;
    }

    /// Create a node of the class of `T` that stands for a construct that the grammar
    /// requires before the next token and that the source lacks, and report the error.
    /// `expected` names the construct as `reportUnexpectedToken` takes it.
    ///
    template<typename T>
    const T* createMissingNode(const char* expected)
    {
        reportUnexpectedToken(expected);
        T* node = createNode<T>();
        node->firstToken = m_cursor;
        node->lastToken = m_cursor - 1;
        node->flags = CSTNodeFlag::ContainsError | CSTNodeFlag::IsMissing;
        return node;
    }

    /// Create a node of the error class `T`, such as `CSTErrorTerm`, that begins at
    /// `start` and ends with the token that the parser took last. The caller has
    /// reported the error.
    ///
    template<typename T>
    const T* createErrorNode(const NodeStart& start)
    {
        T* node = finishNode(createNode<T>(), start);
        node->flags |= CSTNodeFlag::ContainsError;
        return node;
    }

    /// The nodes of a list field, while the parser collects them.
    ///
    template<typename T>
    struct NodeListBuilder
    {
        void add(const T* node) { nodes.add(node); }
        Index getCount() const { return nodes.getCount(); }

        List<const CSTNode*> nodes;
    };

    /// Make the list of the nodes that `builder` holds, in the memory arena.
    ///
    template<typename T>
    CSTList<T> finishList(const NodeListBuilder<T>& builder)
    {
        return CSTList<T>(copyToArena(builder.nodes), builder.nodes.getCount());
    }

    /// Copy the elements of `list` into the memory arena, and return the copy.
    ///
    template<typename T>
    const T* copyToArena(const List<T>& list)
    {
        if (list.getCount() == 0)
            return nullptr;
        return m_arena.allocateAndCopyArray(list.getBuffer(), size_t(list.getCount()));
    }

    /// Parse a list of items with a comma after each but, optionally, the last, which
    /// runs to the end of the region. `parseItem` parses one item, and returns a node of
    /// the class of `T`.
    ///
    template<typename T, typename TParseItem>
    CSTSeparatedList<T> parseSeparatedListToRegionEnd(const TParseItem& parseItem)
    {
        List<const CSTNode*> nodes;
        List<TokenIndex> separators;
        while (!isAtRegionEnd())
        {
            const T* item = parseItem();
            nodes.add(item);

            // After an item comes a comma or the end of the list. Anything else is an
            // error, and we skip to the next comma of the list so that one bad item
            // costs one item.
            //
            if (!isNext(LexemeKind::Comma) && !isAtRegionEnd())
            {
                reportUnexpectedToken("','");
                skipTokensUntil(findNextCommaOrRegionEnd());
            }
            separators.add(takeTokenIf(LexemeKind::Comma));
        }
        return CSTSeparatedList<T>(copyToArena(nodes), copyToArena(separators), nodes.getCount());
    }

    /// Get the index of the first comma from the cursor on that is directly in the
    /// region, and not inside a bracket pair of it, or the end of the region.
    ///
    TokenIndex findNextCommaOrRegionEnd() const;

    //
    // # Keywords and Scopes
    //

    /// Find the syntax declaration of the class `syntaxClass` for the token `offset`
    /// tokens after the next token, at a syntax-only position: a place where the grammar
    /// allows only syntax of that class, so that no declaration of the source text can
    /// hide the syntax declaration. Returns null when the token is no identifier with
    /// such a syntax declaration.
    ///
    const SyntaxDeclaration* lookUpSyntaxAtSyntaxOnlyPosition(
        SyntaxClass syntaxClass,
        Index offset = 0) const;

    /// Find the syntax declaration of the class `syntaxClass` for the next token, at a
    /// mixed position: a place where the grammar allows an ordinary name as well.
    /// Returns null when the token is no identifier with such a syntax declaration, or
    /// when the source text declares the name of the identifier in a scope around the
    /// position. The function records its decision in the mixed-position uses.
    ///
    const SyntaxDeclaration* lookUpSyntaxAtMixedPosition(SyntaxClass syntaxClass);

    /// Does the source text declare `name` in a scope around the position of the parser?
    ///
    bool isNameDeclaredInSourceText(UnownedStringSlice name) const;

    /// Make `scope` the innermost scope.
    ///
    void enterScope(ParseScope& scope);

    /// Make the scope around `scope`, which must be the innermost scope, the innermost
    /// scope again.
    ///
    void leaveScope(ParseScope& scope);

    /// Add the name of the identifier token at `nameToken` to the innermost scope, as
    /// the function `declareName` of this file does.
    ///
    void declareNameInScope(TokenIndex nameToken);

    //
    // # Declarations
    //
    // `slang-remastered-parser-declarations.cpp` implements the functions of this
    // section.
    //

    /// What the modifiers of a declaration can be, which depends on where the
    /// declaration stands.
    ///
    enum class ModifierContext
    {
        /// Attributes, rate modifiers, and keyword modifiers
        Declaration,
        /// Attributes and rate modifiers
        Parameter,
        /// Attributes
        EnumCase,
        /// Attributes, rate modifiers, and `static`
        Statement,
    };

    /// The kind of a declaration scope, which decides what the parser reports there.
    ///
    enum class DeclarationScopeKind
    {
        Module,
        TypeBody,
        EnumBody,
    };

    /// What a function that parses one form of declaration needs to know about the
    /// start of the declaration.
    ///
    struct DeclarationStart
    {
        NodeStart nodeStart;
        CSTList<CSTModifier> modifiers;
        DeclarationScopeKind scopeKind;
    };

    /// Give `node` the modifiers of `start`, and finish it as `finishNode` does.
    ///
    template<typename T>
    const T* finishDeclaration(T* node, const DeclarationStart& start)
    {
        node->modifiers = start.modifiers;
        return finishNode(node, start.nodeStart);
    }

    CSTList<CSTDeclaration> parseDeclarationsToRegionEnd(DeclarationScopeKind scopeKind);
    const CSTDeclaration* parseDeclaration(DeclarationScopeKind scopeKind);
    const CSTDeclaration* parseDeclarationCore(const DeclarationStart& start);
    const CSTDeclaration* parseErrorDeclaration(const DeclarationStart& start);
    void checkPlacementOfHeaderDeclaration(const DeclarationStart& start, CSTNodeClass production);

    CSTList<CSTModifier> parseModifiers(ModifierContext context);
    const CSTAttribute* parseAttribute();
    const CSTRateModifier* parseRateModifier();
    CSTSeparatedTokens parseDottedName();

    const CSTDeclaration* parseModuleDeclaration(const DeclarationStart& start);
    const CSTDeclaration* parseImplementingDeclaration(const DeclarationStart& start);
    const CSTDeclaration* parseIncludeDeclaration(const DeclarationStart& start);
    const CSTDeclaration* parseImportDeclaration(const DeclarationStart& start);
    const CSTModuleReference* parseModuleReference();

    const CSTDeclaration* parseFunctionDeclaration(const DeclarationStart& start);
    const CSTDeclaration* parseEntryPointDeclaration(const DeclarationStart& start);
    const CSTDeclaration* parseConstructorDeclaration(const DeclarationStart& start);
    const CSTDeclaration* parseSubscriptDeclaration(const DeclarationStart& start);
    const CSTDeclaration* parsePropertyDeclaration(const DeclarationStart& start);
    const CSTDeclaration* parseVariableDeclaration(const DeclarationStart& start);
    const CSTDeclaration* parseProgramParameterDeclaration(const DeclarationStart& start);
    const CSTDeclaration* parseStructDeclaration(const DeclarationStart& start);
    const CSTDeclaration* parseInterfaceDeclaration(const DeclarationStart& start);
    const CSTDeclaration* parseEnumDeclaration(const DeclarationStart& start);
    const CSTDeclaration* parseEnumCaseDeclaration(const DeclarationStart& start);
    const CSTDeclaration* parseExtensionDeclaration(const DeclarationStart& start);
    const CSTDeclaration* parseTypeAliasDeclaration(const DeclarationStart& start);
    const CSTDeclaration* parseAssociatedTypeDeclaration(const DeclarationStart& start);

    TokenIndex parseFunctionName();
    const CSTFunctionSignature* parseFunctionSignature(bool mustGenericParametersTouch);
    void parseFunctionBody(
        const CSTParametersClause* parameters,
        const CSTBlockStatement*& outBody,
        TokenIndex& outSemicolon);
    const CSTParametersClause* parseParametersClause();
    const CSTParameterDeclaration* parseParameterDeclaration();
    void declareNamesOfParameters(const CSTParametersClause* parameters);
    const CSTGenericParametersClause* parseOptionalGenericParametersClause(bool mustTouch);
    const CSTGenericParameter* parseGenericParameter();
    void reportSpaceBeforeAngleBracketIfAny();
    const CSTTypeAscriptionClause* parseTypeAscriptionClause();
    const CSTTypeAscriptionClause* parseOptionalTypeAscriptionClause();
    const CSTInitialValueClause* parseOptionalInitialValueClause();
    const CSTDefaultValueClause* parseOptionalDefaultValueClause();
    const CSTBasesClause* parseOptionalBasesClause();
    CSTList<CSTEffectClause> parseEffectClauses();
    CSTList<CSTRequirementClause> parseRequirementClauses();
    const CSTWhereClause* parseWhereClause();
    const CSTDeclarationBody* parseDeclarationBody(DeclarationScopeKind scopeKind);
    const CSTAccessorBody* parseAccessorBody();
    const CSTAccessorDeclaration* parseAccessorDeclaration();
    bool doesEnumBodyBeginWithCaseOfListForm() const;
    const CSTEnumCaseListBody* parseEnumCaseListBody();
    const CSTEnumCase* parseEnumCase();
    void declareNamesOfEnumCaseList();

    //
    // # Terms
    //
    // `slang-remastered-parser-terms.cpp` implements the functions of this section.
    //

    const CSTTerm* parseTerm();
    const CSTTerm* parseConditionalTerm();
    const CSTTerm* parseInfixTerm(int minimumLevel);
    const CSTTerm* parseInfixTermAfter(
        const CSTTerm* left,
        const NodeStart& start,
        int minimumLevel);
    const CSTTerm* parsePrefixTerm();
    const CSTTerm* parsePostfixTerm();
    const CSTTerm* parsePrimaryTerm();
    const CSTTerm* parseParenthesizedOrTupleTerm();
    const CSTTerm* parseLambdaTerm();
    const CSTTerm* parseFunctionTypeTerm(
        const NodeStart& start,
        const CSTParameterTypesClause* parameterTypes,
        const CSTTerm* parameterType);
    const CSTTerm* parseKeywordTerm(const SyntaxDeclaration* syntaxDeclaration);
    const CSTTerm* parseMemberTerm(const CSTTerm* base, const NodeStart& start);
    const CSTGenericArgumentsClause* parseOptionalGenericArgumentsClause();
    CSTSeparatedList<CSTArgument> parseArgumentsToRegionEnd();
    const CSTCallArgumentsClause* parseCallArgumentsClause();
    const CSTSubscriptArgumentsClause* parseSubscriptArgumentsClause();
    const CSTAttributeArgumentsClause* parseAttributeArgumentsClause();
    const CSTTerm* createErrorTerm();
    bool doesTermFollowParenthesesAsLambda() const;
    bool doesTermFollowParenthesesAsFunctionType() const;
    bool isNextEffectClauseOrArrow() const;
    void checkOperatorFixity(OperatorFixity expectedFixity);
    void checkMixOfInfixOperators(const CSTInfixTerm* term);

    //
    // # Statements
    //
    // `slang-remastered-parser-statements.cpp` implements the functions of this
    // section.
    //

    /// What a function that parses one form of statement needs to know about the start
    /// of the statement.
    ///
    struct StatementStart
    {
        NodeStart nodeStart;
        CSTList<CSTModifier> modifiers;
    };

    /// Give `node` the modifiers of `start`, and finish it as `finishNode` does.
    ///
    template<typename T>
    const T* finishStatement(T* node, const StatementStart& start)
    {
        node->modifiers = start.modifiers;
        return finishNode(node, start.nodeStart);
    }

    const CSTStatement* parseStatement();
    const CSTStatement* createErrorStatement(const StatementStart& start);
    const CSTStatement* parseStatementOfList();
    const CSTStatement* parseSubStatement();
    const CSTStatement* parseStatementOfSyntax(
        const SyntaxDeclaration* syntaxDeclaration,
        const StatementStart& start);
    const CSTBlockStatement* parseBlockStatement();
    const CSTBlockStatement* parseBlockStatement(const StatementStart& start);
    const CSTStatement* parseBindingStatement(const StatementStart& start);
    const CSTStatement* parseIfStatement(const StatementStart& start);
    const CSTStatement* parseSwitchStatement(const StatementStart& start);
    const SyntaxDeclaration* lookUpSwitchLabelSyntax();
    CSTList<CSTSwitchCase> parseSwitchCasesToRegionEnd();
    const CSTSwitchLabel* parseSwitchLabel(const SyntaxDeclaration* syntaxDeclaration);
    const CSTStatement* parseSwitchLabelStatement(
        const SyntaxDeclaration* syntaxDeclaration,
        const StatementStart& start);
    const CSTMatchingPattern* parseMatchingPattern();
    bool doesBracketPairHoldSemicolon(TokenIndex openBracket) const;
    const CSTStatement* parseForStatement(const StatementStart& start);
    const CSTStatement* parseCStyleForStatement(const StatementStart& start, TokenIndex forKeyword);
    const CSTStatement* parseForInStatement(const StatementStart& start, TokenIndex forKeyword);
    const CSTForInitializer* parseForInitializer();
    const CSTForAction* parseForAction();
    const CSTStatement* parseWhileStatement(const StatementStart& start);
    const CSTStatement* parseDoStatement(const StatementStart& start);
    const CSTDoWhileClause* parseDoWhileClause();
    const CSTCatchClause* parseCatchClause();
    const CSTStatement* parseReturnStatement(const StatementStart& start);
    const CSTStatement* parseBreakStatement(const StatementStart& start);
    const CSTStatement* parseContinueStatement(const StatementStart& start);
    const CSTStatement* parseDiscardStatement(const StatementStart& start);
    const CSTStatement* parseDeferStatement(const StatementStart& start);
    const CSTStatement* parseLabeledStatement(const StatementStart& start);
    const CSTStatement* parseDeclarationInStatementScope(const StatementStart& start);
    const CSTStatement* parseTermStatement(const StatementStart& start);
    const CSTAssignment* parseAssignmentAfter(const CSTTerm* target, const NodeStart& start);
    const CSTBinding* parseBinding();
    const CSTBindingPattern* parseBindingPattern();
    void declareNamesOfBindingPattern(const CSTBindingPattern* pattern);
    const CSTConditionClause* parseConditionClause();
    void declareNamesOfCondition(const CSTConditionClause* conditionClause);
    const CSTElseClause* parseOptionalElseClause();
    TokenIndex expectSemicolonOfStatement();
    bool isDeclarationKeywordInStatementScope();

    //
    // # State
    //

    const TokenList& m_tokenList;
    const List<Token>& m_tokens;
    MemoryArena& m_arena;
    DiagnosticSink* m_sink;

    /// The index of the end-of-source-unit token, which is the last token of the list.
    ///
    TokenIndex m_endOfSourceUnit;

    /// The index of the next token: the first token that the parser has neither taken
    /// nor skipped.
    ///
    TokenIndex m_cursor = 0;

    /// The index of the token after the last token of the region that the parser is
    /// parsing. A function that parses a construct takes no token from this index on.
    ///
    TokenIndex m_regionEnd = 0;

    /// The number of syntax errors that the parser has recorded, whether or not it
    /// reported each of them.
    ///
    Index m_errorCount = 0;

    /// Is the parser recovering from a syntax error? The parser reports no further
    /// error until it has taken a token, so that one error of the source gets one
    /// diagnostic.
    ///
    bool m_isRecovering = false;

    /// The innermost scope around the position of the parser.
    ///
    ParseScope* m_scope;

    /// The cursor as it was when `parseTerm` last returned. An `=` at that position
    /// follows a term, so it is an assignment where the grammar allows none.
    ///
    TokenIndex m_endOfLastTerm = kNoToken;

    /// The index of the `;` that ended the last function declaration without a body, or
    /// `kNoToken`. A `{` directly after that token is a body after a `;`.
    ///
    TokenIndex m_semicolonOfLastFunctionWithoutBody = kNoToken;

    /// How far the module-scope declarations of the source unit have come through the
    /// order that the grammar gives them: 0 while a `module` or `implementing`
    /// declaration can still come, 1 while an `include` declaration can, 2 while an
    /// `import` declaration can, and 3 once any other declaration has come.
    ///
    int m_headerStage = 0;

    /// The skipped ranges of the tree, in ascending order.
    ///
    List<SkippedTokenRange> m_skippedRanges;

    /// The mixed-position uses, in the order of their tokens.
    ///
    List<MixedPositionUse> m_mixedPositionUses;
};

} // namespace SlangRemastered
