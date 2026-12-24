// slang-remastered-parser-internal.h
#pragma once

//
// This file declares the class `Parser`, which the four `.cpp` files of the parser
// implement between them. Only those files include it. `parser.md` describes the
// approach of the parser, and the comment at the head of `slang-remastered-parser.cpp`
// describes how the implementation is laid out over the files.
//

#include "slang-remastered/front-end/parser/slang-remastered-operators.h"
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
    const ParseScope* outer = nullptr;

    /// The names that the scope records. A name can be in the list more than once.
    ///
    List<UnownedStringSlice> names;
};

/// Is the token at `tokenIndex` a *rejected token*: a token that no production of the
/// grammar takes, so that the parser skips it wherever it stands?
///
/// The rejected tokens are the invalid tokens and the closing brackets that match no
/// opening bracket, both of which the lexer has reported, and the tokens `$` and `$$`.
///
bool isRejectedToken(const TokenList& tokenList, TokenIndex tokenIndex);

/// Get the index of the first token from `begin` on, and before `end`, that is not a
/// rejected token. Returns `end` when there is none.
///
TokenIndex findNextAcceptedToken(const TokenList& tokenList, TokenIndex begin, TokenIndex end);

/// Get the index of the token after the token at `tokenIndex`, or, when that token is an
/// opening bracket with a match, the index of the token after the matching bracket.
///
/// A loop that advances by this function visits the tokens that are directly in a
/// sequence, in the sense of the chapter on syntactic structure, and passes over the
/// tokens inside each bracket pair of the sequence.
///
TokenIndex getIndexAfterTokenOrBracketPair(const TokenList& tokenList, TokenIndex tokenIndex);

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
/// The function reads only the start of each declaration: its modifiers, its keyword,
/// and the name after the keyword. It reads them as the function that parses the
/// declaration does, so that both find the same name.
///
void declareNamesOfDeclarations(
    const TokenList& tokenList,
    TokenIndex begin,
    TokenIndex scopeEnd,
    ParseScope& scope);

/// Can a token of the kind `kind` begin a term?
///
bool canBeginTerm(LexemeKind kind);

///
/// The parser bounds how deep a tree it builds, so that no source text can exhaust the
/// stack of the parser, or of a function that walks the tree. Two limits do so between
/// them. The first bounds the recursion of the parser. The second bounds the one way in
/// which a tree grows deeper without recursion of the parser: an operator that is
/// applied to a term that the parser has already parsed, as each `+` of `a + b + c` and
/// each suffix of `a.b(c)[d]` is, puts a node above the node of that term.
///
/// The *height* of a node is the number of nodes on the longest path from the node down
/// to a node that has no child.
///
/// The two limits are sized for a stack of one megabyte, which is what a thread gets by
/// default on Windows, and for a build without optimization, which uses the most stack.
/// In such a build, one level of nesting costs the parser up to two kilobytes of stack,
/// and one level of a tree costs the verifier or the dump about a third of a kilobyte.
/// A tree is at most about `kMaxHeightOfOperand + 3 * kMaxNestingDepth` nodes deep, so
/// the limits keep the parser to a quarter of such a stack and those walks to half of
/// it. A phase that recurses over a tree with larger frames has to fit the same depth.
///

/// The greatest number of constructs that the parser lets nest inside one another,
/// where a construct is a term inside a term, a statement inside a statement, a
/// declaration inside a declaration, or a pattern inside a pattern.
///
inline constexpr Index kMaxNestingDepth = 128;

/// The greatest height of a term to which the parser applies a further infix operator
/// or suffix.
///
inline constexpr Index kMaxHeightOfOperand = 1024;

/// The state of the parse of one source unit: where the parser is in the token list,
/// which names the source text declares around that place, and what it has found wrong
/// so far.
///
/// A parser parses its source unit once, with `parseSourceUnit`.
///
class Parser
{
public:
    /// Create a parser for the source unit with the token list `tokenList`, which
    /// `lexSourceUnit` returned.
    ///
    /// `moduleScope` holds the names that the source units of the module declare at
    /// module scope.
    ///
    Parser(
        const TokenList& tokenList,
        const ParseScope& moduleScope,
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
    // The *next token* is the token at the cursor. It is never a rejected token: every
    // function of this section that moves the cursor leaves it at a token that is not
    // rejected, or at the end of the region.
    //

    /// Has the parser taken every token of the region that it is parsing?
    ///
    bool isAtRegionEnd() const { return m_cursor >= m_regionEnd; }

    /// Get the index of the token `offset` tokens after the next token, where the
    /// rejected tokens between them do not count. The result is the end of the region
    /// when the region has no such token.
    ///
    TokenIndex getIndexOfTokenAhead(Index offset) const;

    /// Is the token `offset` tokens after the next token outside the region?
    ///
    bool isRegionEndAt(Index offset) const { return getIndexOfTokenAhead(offset) >= m_regionEnd; }

    /// Get the token `offset` tokens after the next token of the region, where the
    /// rejected tokens between them do not count. Past the end of the region, the
    /// result is the end-of-source-unit token, so that code that tests the kind of the
    /// next token need not test for the end of the region first.
    ///
    const Token& peekToken(Index offset = 0) const;

    /// Get the kind of the token that `peekToken(offset)` returns.
    ///
    LexemeKind peekKind(Index offset = 0) const { return peekToken(offset).getKind(); }

    /// Is the next token of the region of the kind `kind`?
    ///
    bool isNext(LexemeKind kind) const { return peekKind() == kind; }

    /// Take the next token of the region, and return its index. The parser must not be
    /// at the end of the region. Taking a token ends a recovery from a syntax error.
    ///
    TokenIndex takeToken();

    /// Take the next token of the region, which the caller has found to be of the kind
    /// `kind`.
    ///
    TokenIndex takeToken(LexemeKind kind);

    /// Take the next token of the region, which the caller has found to be a keyword
    /// of the syntax class `syntaxClass`.
    ///
    TokenIndex takeKeyword(SyntaxClass syntaxClass);

    /// Take the next token of the region when it is of the kind `kind`. Returns its
    /// index, or `kNoToken` when it is of another kind. `kind` must not be the kind of
    /// the end-of-source-unit token.
    ///
    TokenIndex takeTokenIf(LexemeKind kind);

    /// Take the next token of the region, which the grammar requires to be of the kind
    /// `kind`. When it is of another kind, the function reports the error, takes
    /// nothing, and returns `kNoToken`.
    ///
    TokenIndex expectToken(LexemeKind kind);

    /// Skip each rejected token at the cursor, so that the next token is one that a
    /// production can take.
    ///
    /// Every function of this section that moves the cursor, or that widens the region,
    /// calls this function afterward. The function counts a syntax error for each token
    /// that it skips, and it notes where the tokens before them ended, from which
    /// `finishNode` tells that a rejected token after the last token of a node is no
    /// part of that node.
    ///
    void skipRejectedTokens();

    /// Skip the tokens from the cursor up to, but not including, the token at `end`,
    /// which is at most the end of the region.
    ///
    /// The function counts no syntax error. A node that has a skipped token among its
    /// tokens must have the flag `ContainsError`, so the caller must have recorded the
    /// syntax error that the tokens are skipped for, after the start of each node that
    /// is open.
    ///
    void skipTokensUntil(TokenIndex end);

    /// Skip the next token, as `skipTokensUntil` skips a run of tokens.
    ///
    void skipNextToken() { skipTokensUntil(m_cursor + 1); }

    /// Move the cursor to `end`, and add the tokens that it passes to the skipped
    /// ranges of the tree. `skipRejectedTokens` and `skipTokensUntil` are the two
    /// callers of this function, and each says what the tokens are skipped for.
    ///
    void moveCursorOverSkippedTokens(TokenIndex end);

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

    /// Get the index of the first token after the bracket pair that the next token
    /// opens that is not a rejected token. Returns `kNoToken` when the next token is no
    /// opening bracket with a match, or when the region has no such token.
    ///
    TokenIndex findTokenAfterBracketPairAtCursor() const;

    //
    // # Errors
    //
    // The comment on this section in `slang-remastered-parser.cpp` describes how the
    // parser counts syntax errors, and when it reports them.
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

    /// Record a syntax error after which the parser knows what the tokens that follow
    /// are, such as two operators that need parentheses, and report `diagnostic` unless
    /// the parser is recovering from an earlier error. The function starts no
    /// recovery.
    ///
    template<typename TDiagnostic>
    void reportErrorWithoutRecovery(const TDiagnostic& diagnostic)
    {
        ++m_errorCount;
        if (!m_isRecovering)
            m_sink->diagnose(diagnostic);
    }

    /// Report that the next token is not what the grammar requires.
    ///
    /// `expected` names what the grammar requires, as a diagnostic names it: `';'`,
    /// `identifier`, `a term`. It is null when the grammar requires nothing more where
    /// the token stands, as for a token that is left over at the end of a region.
    ///
    /// When the token is an `=` that directly follows a term that is not a type, the
    /// function reports that an assignment stands where only an expression can,
    /// whatever `expected` is.
    ///
    void reportUnexpectedToken(const char* expected);

    /// Report that the next token begins or continues a construct that would make the
    /// tree deeper than the parser allows, and skip the tokens that remain in the
    /// region.
    ///
    void reportNestingTooDeep();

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

    /// Finish `node`, which began at `start`: set its first and its last token, and
    /// give it the flag `ContainsError` when the parser has recorded a syntax error
    /// among its tokens.
    ///
    /// The last token of the node is the last token that the parser took, or skipped
    /// with `skipTokensUntil`, since `start`. A rejected token that the parser skipped
    /// after that token stands after the node, and the syntax error that it is belongs
    /// to the node around this one. A node for which the parser took and skipped
    /// nothing is empty, and stands before the next token.
    ///
    template<typename T>
    T* finishNode(T* node, const NodeStart& start)
    {
        // When the parser has moved past a token since `start`, the rejected tokens
        // that it skipped after its last move are no part of the node, and neither are
        // the errors that it counted for them. Otherwise those rejected tokens stand
        // before the node, and `start` has already counted their errors.
        //
        const bool hasTokens = m_endOfParsedTokens > start.firstToken;
        Index errorCountOfNode = m_errorCount - start.errorCount;
        if (hasTokens)
            errorCountOfNode -= m_errorCountOfTrailingRejectedTokens;
        else
            keepTrailingRejectedTokensInUnfinishedNodes();

        node->firstToken = start.firstToken;
        node->lastToken = hasTokens ? m_endOfParsedTokens - 1 : start.firstToken - 1;
        if (errorCountOfNode != 0)
            node->flags |= CSTNodeFlag::ContainsError;
        recordHeightOfFinishedNode(node);
        return node;
    }

    /// Make the rejected tokens that the parser skipped after the last token that it
    /// took tokens of every node that it has begun and not yet finished.
    ///
    /// A node without tokens stands before the next token, and so after those rejected
    /// tokens. The node around it holds the place where it stands, so that node cannot
    /// end before them, as `finishNode` would otherwise let it.
    ///
    void keepTrailingRejectedTokensInUnfinishedNodes()
    {
        m_endOfParsedTokens = m_cursor;
        m_errorCountOfTrailingRejectedTokens = 0;
    }

    /// Create a node of the class of `T` that stands for a construct that the grammar
    /// requires before the next token and that the source lacks, and report the error.
    /// `expected` names the construct as `reportUnexpectedToken` takes it.
    ///
    template<typename T>
    const T* createMissingNode(const char* expected)
    {
        reportUnexpectedToken(expected);
        keepTrailingRejectedTokensInUnfinishedNodes();
        T* node = createNode<T>();
        node->firstToken = m_cursor;
        node->lastToken = m_cursor - 1;
        node->flags = CSTNodeFlag::ContainsError | CSTNodeFlag::IsMissing;
        recordHeightOfFinishedNode(node);
        return node;
    }

    /// Create a node of the error class `T`, such as `CSTErrorTerm`, that began at
    /// `start`, and finish it as `finishNode` does. The caller has reported the error,
    /// and has skipped the tokens that the node stands for.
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

    /// Parse a list of items that runs to the end of the region, with a comma after
    /// each item but, optionally, the last. `parseItem` parses one item, and returns a
    /// node of the class of `T`.
    ///
    template<typename T, typename TParseItem>
    CSTSeparatedList<T> parseSeparatedListToRegionEnd(const TParseItem& parseItem)
    {
        // Each pass of the loop moves the cursor, so the loop ends: `parseItem` can
        // take no token, and the code after it then takes a comma, or skips at least
        // the next token, because the parser is neither at a comma nor at the end of
        // the region.
        //
        List<const CSTNode*> nodes;
        List<TokenIndex> separators;
        while (!isAtRegionEnd())
        {
            const T* item = parseItem();
            nodes.add(item);

            // After an item comes a comma or the end of the list. Anything else is an
            // error, and we skip to the next comma of the list, so that the items
            // after that comma are parsed as they would be without the error.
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

    /// Parse what `parseContents` parses, between a `(` and its `)`.
    ///
    /// The function sets `outOpenParenthesis` and `outCloseParenthesis` to the indices
    /// of the two tokens. Where the source lacks the `(`, the function reports the
    /// error, calls `parseContents` in the region around it, and sets both to
    /// `kNoToken`, so that a construct that lacks only its parentheses is still parsed.
    ///
    template<typename TParseContents>
    void parseInParentheses(
        TokenIndex& outOpenParenthesis,
        TokenIndex& outCloseParenthesis,
        const TParseContents& parseContents)
    {
        outOpenParenthesis = expectToken(LexemeKind::OpenParenthesis);
        outCloseParenthesis = kNoToken;
        if (outOpenParenthesis == kNoToken)
        {
            parseContents();
            return;
        }
        const TokenIndex outerRegionEnd = beginBracketRegion(outOpenParenthesis);
        parseContents();
        outCloseParenthesis = endBracketRegion(outOpenParenthesis, outerRegionEnd);
    }

    /// Counts one more construct as nested for as long as it lives.
    ///
    /// A parsing function that can call itself, directly or through other functions,
    /// has an object of this class as a local variable, and tests `isNestedTooDeeply`
    /// before it parses anything.
    ///
    class NestedConstructScope
    {
    public:
        explicit NestedConstructScope(Parser& parser)
            : m_parser(parser)
        {
            ++m_parser.m_nestingDepth;
        }
        ~NestedConstructScope() { --m_parser.m_nestingDepth; }

        NestedConstructScope(const NestedConstructScope&) = delete;
        NestedConstructScope& operator=(const NestedConstructScope&) = delete;

    private:
        Parser& m_parser;
    };

    /// Is the construct that the parser is about to parse nested more deeply than
    /// `kMaxNestingDepth` allows?
    ///
    bool isNestedTooDeeply() const { return m_nestingDepth > kMaxNestingDepth; }

    /// Note that the parser has finished `node`, whose first token is set, and work out
    /// the height of the node.
    ///
    void recordHeightOfFinishedNode(const CSTNode* node);

    /// Is `operand` too high for the parser to apply a further operator to it?
    ///
    /// `operand` must be the node that the parser finished last, because the parser
    /// keeps the height of no other node.
    ///
    bool isTooHighForFurtherOperator(const CSTNode* operand) const;

    //
    // # Keywords and Scopes
    //

    /// Find the syntax declaration of the class `syntaxClass` that has the name of the
    /// token `offset` tokens after the next token. Returns null when the token is no
    /// identifier, or when no syntax declaration of the class has its name.
    ///
    /// The function looks at no scope. It decides by itself whether the identifier is a
    /// keyword only at a syntax-only position: a place where the grammar allows no
    /// ordinary name, so that no declaration of the source text can hide the syntax
    /// declaration. A caller at another place says why the declared names do not
    /// matter there.
    ///
    const SyntaxDeclaration* lookUpSyntax(SyntaxClass syntaxClass, Index offset = 0) const;

    /// Find the syntax declaration of the class `syntaxClass` for the next token, at a
    /// mixed position: a place where the grammar allows an ordinary name as well.
    /// Returns null when the token is no identifier with such a syntax declaration, or
    /// when the source text declares the name of the identifier in a scope around the
    /// position.
    ///
    /// The function adds its decision to the mixed-position uses that `parseSourceUnit`
    /// returns, unless the token is no identifier with such a syntax declaration.
    ///
    const SyntaxDeclaration* lookUpSyntaxAtMixedPosition(SyntaxClass syntaxClass);

    /// Does the source text declare `name` in a scope around the position of the parser?
    ///
    /// `name` must be the name of a syntax declaration, because a scope records no
    /// other name.
    ///
    bool isNameDeclaredInSourceText(UnownedStringSlice name) const;

    /// A scope of the source text that is the innermost scope around the position of
    /// the parser for as long as the object lives.
    ///
    /// A parsing function that parses a construct with a scope has an object of this
    /// class as a local variable, from the place where the scope begins.
    ///
    class LocalScope
    {
    public:
        explicit LocalScope(Parser& parser)
            : m_parser(parser), m_outerScope(parser.m_scope)
        {
            m_scope.outer = m_outerScope;
            parser.m_scope = &m_scope;
        }
        ~LocalScope()
        {
            SLANG_ASSERT(m_parser.m_scope == &m_scope);
            m_parser.m_scope = m_outerScope;
        }

        LocalScope(const LocalScope&) = delete;
        LocalScope& operator=(const LocalScope&) = delete;

        /// Get the scope, to add names to it.
        ///
        ParseScope& getScope() { return m_scope; }

    private:
        Parser& m_parser;
        ParseScope* m_outerScope;
        ParseScope m_scope;
    };

    /// Add the name of the identifier token at `nameToken` to the innermost local
    /// scope, as the function `declareName` of this file does. The parser must be
    /// inside a `LocalScope`.
    ///
    void declareNameInScope(TokenIndex nameToken);

    //
    // # Declarations, Terms and Statements
    //
    // The functions of the three sections that follow share these rules. A function has
    // a documentation comment of its own where it needs more than them.
    //
    // - A function `parseX` parses the construct `X` of the grammar from the next token
    //   on, and returns its node, which is never null. Where the source lacks the
    //   construct, the function reports the error, and returns a missing node or an
    //   error node, as `../cst/cst.md` describes them.
    // - A function `parseOptionalX` returns null, and takes no token, when the next
    //   token does not begin an `X`.
    // - A function `parseXDeclaration(start)` or `parseXStatement(start)` parses the
    //   rest of a declaration or of a statement whose modifiers the caller has parsed
    //   into `start`. The next token is the keyword that selects the function, which the
    //   caller has looked up.
    // - A function `parseXToRegionEnd` parses a sequence of `X` that runs to the end of
    //   the region.
    // - A function `parseXAfter(first, start, ...)` parses the rest of an `X` whose first
    //   part, the node `first`, the caller has parsed, and which began at `start`.
    // - A function `declareNamesOfX` adds the names that an `X` binds to the innermost
    //   scope.
    //

    //
    // # Declarations
    //
    // `slang-remastered-parser-declarations.cpp` implements the functions of this
    // section.
    //

    /// What the modifiers of a construct can be, which depends on the construct.
    ///
    enum class ModifierContext
    {
        /// A declaration: attributes, rate modifiers, and keyword modifiers
        Declaration,
        /// A parameter: attributes and rate modifiers
        Parameter,
        /// A case of an enum case list: attributes
        EnumCase,
        /// A statement: attributes, rate modifiers, and `static`
        Statement,
    };

    /// The kind of a declaration scope, which decides what the parser reports there.
    ///
    enum class DeclarationScopeKind
    {
        /// The scope of a module, where the declarations of the head of a source unit
        /// can stand
        Module,
        /// The body of a `struct`, an `interface` or an `extension`
        TypeBody,
        /// The declaration body of an `enum`, where a name alone is most likely a case
        /// of the other form of body
        EnumBody,
    };

    /// What a function that parses one form of declaration needs to know about the
    /// start of the declaration.
    ///
    struct DeclarationStart
    {
        /// The start of the node of the declaration, which is before its modifiers.
        ///
        NodeStart nodeStart;

        /// The modifiers of the declaration, which the caller has parsed.
        ///
        CSTList<CSTModifier> modifiers;

        /// The kind of the scope that the declaration stands in.
        ///
        DeclarationScopeKind scopeKind;
    };

    /// How far the module-scope declarations of a source unit have come through the
    /// order that the grammar gives them. The stages are in that order.
    ///
    enum class HeaderStage
    {
        /// A `module` or an `implementing` declaration can still come.
        ModuleHeader,
        /// An `include` declaration can still come.
        Includes,
        /// An `import` declaration can still come.
        Imports,
        /// A declaration that is no part of the head of a source unit has come.
        OtherDeclarations,
    };

    /// Whether the `<` of a generic parameters clause must touch the token before it.
    ///
    enum class AngleBracketPlacement
    {
        /// The clause follows a name or a keyword, and no space can stand between them.
        MustTouchPreviousToken,
        /// The clause follows the name of a function that is an operator, where a space
        /// keeps the `<` from being read as part of the operator.
        CanFollowSpace,
    };

    /// Give `node` the modifiers of `start`, and finish it as `finishNode` does.
    ///
    template<typename T>
    const T* finishDeclaration(T* node, const DeclarationStart& start)
    {
        node->modifiers = start.modifiers;
        return finishNode(node, start.nodeStart);
    }

    /// Parse the declarations of a declaration scope of the kind `scopeKind`, whose
    /// names the caller has added to the innermost scope.
    ///
    CSTList<CSTDeclaration> parseDeclarationsToRegionEnd(DeclarationScopeKind scopeKind);

    /// Parse the declaration whose extent is the region. The parser must not be at the
    /// end of the region.
    ///
    const CSTDeclaration* parseDeclaration(DeclarationScopeKind scopeKind);

    /// Parse what follows the modifiers of a declaration: look the keyword up, and call
    /// the function for the form of declaration that it begins.
    ///
    const CSTDeclaration* parseDeclarationCore(const DeclarationStart& start);

    /// Report the tokens of the region, which begin no declaration, skip them, and
    /// return an error declaration that holds the modifiers of `start`.
    ///
    const CSTDeclaration* parseErrorDeclaration(const DeclarationStart& start);

    /// Create an error declaration that holds the modifiers of `start`. The caller has
    /// reported the error, and has skipped the tokens that the declaration stands for.
    ///
    const CSTDeclaration* createErrorDeclaration(const DeclarationStart& start);

    /// Report the declaration that begins at the next token when it is a declaration of
    /// the head of a source unit that stands out of place, and note how far the source
    /// unit has come through the order of its module-scope declarations.
    ///
    /// The parser calls the function for every declaration that begins with a keyword:
    /// a declaration of the head needs the check, and any other declaration ends the
    /// head of its source unit. `nodeClass` is the node class of the syntax declaration
    /// of the keyword.
    ///
    void checkAndAdvanceHeaderStage(const DeclarationStart& start, CSTNodeClass nodeClass);

    /// Parse the modifiers that stand at the next token, of which there can be none.
    ///
    CSTList<CSTModifier> parseModifiers(ModifierContext context);

    /// Parse an attribute. The next token is its `[`.
    ///
    const CSTAttribute* parseAttribute();

    /// Parse a rate modifier. The next token is its `@`.
    ///
    const CSTRateModifier* parseRateModifier();

    /// Parse a name of one identifier or more with a `.` between each two. An item of
    /// the result is `kNoToken` where the source lacks an identifier.
    ///
    CSTSeparatedTokens parseDottedName();

    const CSTDeclaration* parseModuleDeclaration(const DeclarationStart& start);
    const CSTDeclaration* parseImplementingDeclaration(const DeclarationStart& start);
    const CSTDeclaration* parseIncludeDeclaration(const DeclarationStart& start);
    const CSTDeclaration* parseImportDeclaration(const DeclarationStart& start);

    /// Parse a reference to a module. Where the source lacks one, the result is a
    /// reference by name whose name lacks its identifier.
    ///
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

    /// Parse the name of a function and what follows it up to the end of the
    /// declaration: the signature, and the body or the `;` in its place.
    ///
    /// `T` is the class of a declaration that is named as a function is, and `node` is
    /// its node, of which the function sets the fields `name`, `signature`, `body` and
    /// `semicolon`.
    ///
    template<typename T>
    void parseNamedFunctionAfterKeyword(T* node);

    /// Take the name of a function, which is an identifier or an operator token.
    /// Returns `kNoToken`, and reports the error, when the next token is neither.
    ///
    TokenIndex parseFunctionName();

    /// Parse a function signature. `angleBracketPlacement` says whether its generic
    /// parameters clause, when it has one, must touch the token before the signature.
    ///
    const CSTFunctionSignature* parseFunctionSignature(AngleBracketPlacement angleBracketPlacement);

    /// Parse the result type clause of a function signature. The next token is its
    /// `->`.
    ///
    const CSTResultTypeClause* parseResultTypeClause();

    /// Parse the body of a function, or the `;` that stands in place of one.
    ///
    /// The function sets `outBody` when the source has a block, and `outSemicolon` when
    /// it has a `;`. It reports the error and sets neither when the source has
    /// neither. `parameters` is the parameters clause of the function, whose names the
    /// function adds to the innermost scope before it parses a body, or null for an
    /// accessor that has no such clause.
    ///
    void parseFunctionBody(
        const CSTParametersClause* parameters,
        const CSTBlockStatement*& outBody,
        TokenIndex& outSemicolon);

    const CSTParametersClause* parseParametersClause();
    const CSTParameterDeclaration* parseParameterDeclaration();
    void declareNamesOfParameters(const CSTParametersClause* parameters);

    /// Parse a generic parameters clause, when the next token is an opening angle
    /// bracket, and add the names of its parameters to the innermost scope.
    ///
    const CSTGenericParametersClause* parseOptionalGenericParametersClause(
        AngleBracketPlacement angleBracketPlacement);

    const CSTGenericParameter* parseGenericParameter();

    /// Report the next token, which is an opening angle bracket, when space stands
    /// before it.
    ///
    void reportSpaceBeforeAngleBracketIfAny();

    const CSTTypeAscriptionClause* parseTypeAscriptionClause();
    const CSTTypeAscriptionClause* parseOptionalTypeAscriptionClause();
    const CSTInitialValueClause* parseOptionalInitialValueClause();
    const CSTDefaultValueClause* parseOptionalDefaultValueClause();
    const CSTBasesClause* parseOptionalBasesClause();

    /// Can the next token follow a bases clause: is it the start of a requirement
    /// clause, of a body, or a `;`, or is the parser at the end of the region?
    ///
    bool canNextTokenFollowBasesClause() const;

    /// Parse the effect clauses that stand at the next token, of which there can be
    /// none.
    ///
    CSTList<CSTEffectClause> parseEffectClauses();

    /// Parse the requirement clauses that stand at the next token, of which there can
    /// be none.
    ///
    CSTList<CSTRequirementClause> parseRequirementClauses();

    /// Parse a `where` clause. The next token is its keyword.
    ///
    const CSTWhereClause* parseWhereClause();

    /// Parse a declaration body, whose declarations stand in a scope of the kind
    /// `scopeKind`.
    ///
    const CSTDeclarationBody* parseDeclarationBody(DeclarationScopeKind scopeKind);

    const CSTAccessorBody* parseAccessorBody();

    /// Parse the accessor whose extent is the region. Where the tokens begin no
    /// accessor, the result lacks its keyword.
    ///
    const CSTAccessorDeclaration* parseAccessorDeclaration();

    /// Does the body of an `enum` begin at the next token, with a case of the list
    /// form?
    ///
    bool doesEnumBodyBeginWithCaseOfListForm() const;

    /// Parse the body of an `enum` that is a list of cases. The next token is its `{`.
    ///
    const CSTEnumCaseListBody* parseEnumCaseListBody();

    const CSTEnumCase* parseEnumCase();

    /// Add the name of each case of an enum case list to the innermost scope. The
    /// region is the inside of the body of the list, and the next token is its first.
    ///
    void declareNamesOfEnumCaseList();

    //
    // # Terms
    //
    // `slang-remastered-parser-terms.cpp` implements the functions of this section.
    //

    /// Parse a term.
    ///
    const CSTTerm* parseTerm();

    /// Parse a term at a place where the grammar has a `Type`.
    ///
    /// The function parses what `parseTerm` parses. It differs in what the parser
    /// reports for an `=` that follows the term and that the grammar does not allow
    /// there: after a type, such an `=` is no attempt to assign.
    ///
    const CSTTerm* parseType();

    const CSTTerm* parseConditionalTerm();

    /// Parse an infix term that holds no infix operator of a level below
    /// `minimumLevel`, which is at least `kLowestInfixLevelAboveConditional`.
    ///
    const CSTTerm* parseInfixTerm(int minimumLevel);

    /// Parse the rest of an infix term that holds no infix operator of a level below
    /// `minimumLevel`, and whose first operand is `left`. `minimumLevel` is at least
    /// `kLowestInfixLevelAboveConditional`.
    ///
    const CSTTerm* parseInfixTermAfter(
        const CSTTerm* left,
        const NodeStart& start,
        int minimumLevel);

    /// Parse the rest of an infix term whose operator binds less tightly than the
    /// conditional, as a compound assignment operator does, and whose left operand is
    /// `left`. The next token is the operator.
    ///
    const CSTTerm* parseInfixTermBelowConditionalAfter(const CSTTerm* left, const NodeStart& start);

    const CSTTerm* parsePrefixTerm();

    /// Parse the operand of a prefix operator, or of `try` or `each`, which is a prefix
    /// term.
    ///
    const CSTTerm* parseOperandOfPrefixTerm();

    const CSTTerm* parsePostfixTerm();
    const CSTTerm* parsePrimaryTerm();

    /// Parse a term that begins with `(` and is neither a lambda nor a function type: a
    /// term in parentheses, or a tuple.
    ///
    const CSTTerm* parseParenthesizedOrTupleTerm();

    /// Parse a lambda. The next token is the `(` of its parameters.
    ///
    const CSTTerm* parseLambdaTerm();

    /// Parse the parameters clause of a lambda. The next token is its `(`.
    ///
    const CSTLambdaParametersClause* parseLambdaParametersClause();

    const CSTLambdaParameter* parseLambdaParameter();

    /// Parse the parameter types clause of a function type. The next token is its `(`.
    ///
    const CSTParameterTypesClause* parseParameterTypesClause();

    /// Parse the rest of a function type whose domain the caller has parsed.
    ///
    /// Exactly one of `parameterTypes` and `parameterType` is not null, and it is the
    /// domain: a parameter types clause, or the one type of the one parameter.
    ///
    const CSTTerm* parseFunctionTypeTermAfter(
        const NodeStart& start,
        const CSTParameterTypesClause* parameterTypes,
        const CSTTerm* parameterType);

    /// Parse a term that begins with a keyword of the syntax class `Term`, which
    /// `syntaxDeclaration` is the syntax declaration of. Each such keyword takes a
    /// whole term on its right.
    ///
    const CSTTerm* parseTermOfSyntax(const SyntaxDeclaration* syntaxDeclaration);

    /// Parse the rest of a member term whose base is `base`. The next token is the `.`.
    ///
    const CSTTerm* parseMemberTermAfter(const CSTTerm* base, const NodeStart& start);

    const CSTGenericArgumentsClause* parseOptionalGenericArgumentsClause();

    CSTSeparatedList<CSTArgument> parseArgumentsToRegionEnd();
    const CSTArgument* parseArgument();

    /// Parse the arguments clause of a call. The next token is its `(`.
    ///
    const CSTCallArgumentsClause* parseCallArgumentsClause();

    /// Parse the arguments clause of a subscript. The next token is its `[`.
    ///
    const CSTSubscriptArgumentsClause* parseSubscriptArgumentsClause();

    /// Parse the arguments clause of an attribute. The next token is its `(`.
    ///
    const CSTAttributeArgumentsClause* parseAttributeArgumentsClause();

    /// Report the next token, which begins no term, and return an error term that
    /// holds no token, so that the caller can go on with that token.
    ///
    const CSTTerm* reportMissingTerm();

    /// Report that the term that begins at the next token is nested too deeply, skip
    /// the tokens that remain in the region, and return an error term that holds them.
    ///
    const CSTTerm* reportTermNestedTooDeeply();

    /// Does a lambda begin at the next token?
    ///
    bool isNextTermLambda() const;

    /// Does a function type whose domain is a parameter types clause begin at the next
    /// token?
    ///
    bool isNextTermFunctionTypeWithParameterTypes() const;

    /// Is the next token a `->` or the keyword of an effect clause, either of which
    /// makes the term before it the domain of a function type?
    ///
    bool isNextEffectClauseOrArrow() const;

    /// Is the next token an infix operator that binds less tightly than the
    /// conditional, as a compound assignment operator does?
    ///
    bool isNextInfixOperatorBelowConditional() const;

    /// Is the next token, which follows an operand, a postfix operator?
    ///
    bool isNextPostfixOperator() const;

    /// Report that a conditional needs parentheses before the operator at the next
    /// token, which is an `=` or an infix operator that binds less tightly than the
    /// conditional, when `target` is a conditional.
    ///
    void reportConditionalAsTargetIfAny(const CSTTerm* target);

    /// Report the next token, which is an operator token that stands where only an
    /// operator of the fixity `expectedFixity` can, when the lexer gave it another
    /// fixity.
    ///
    void checkOperatorFixity(OperatorFixity expectedFixity);

    /// Report each mix of infix operators that needs parentheses and that the operator
    /// of `term` is part of, with the operator of an operand of `term`.
    ///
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
        /// The start of the node of the statement, which is before its modifiers.
        ///
        NodeStart nodeStart;

        /// The modifiers of the statement, which the caller has parsed.
        ///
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

    /// Parse a statement. The function can take no token, when the next token begins no
    /// statement.
    ///
    const CSTStatement* parseStatement();

    /// Create an error statement that holds the modifiers of `start`. The caller has
    /// reported the error, and has skipped the tokens that the statement stands for.
    ///
    const CSTStatement* createErrorStatement(const StatementStart& start);

    /// Parse one statement of a list of statements that runs to the end of the region.
    /// The parser must not be at the end of the region, and the function takes or
    /// skips at least one token.
    ///
    const CSTStatement* parseStatementOfList();

    /// Parse a statement that is the body of another statement, in a scope of its own.
    ///
    const CSTStatement* parseSubStatement();

    /// Parse the rest of a statement that begins with a keyword of the syntax class
    /// `StatementCore`, which `syntaxDeclaration` is the syntax declaration of.
    ///
    const CSTStatement* parseStatementOfSyntax(
        const SyntaxDeclaration* syntaxDeclaration,
        const StatementStart& start);

    /// Parse a block that has no modifiers. The next token is its `{`.
    ///
    const CSTBlockStatement* parseBlockStatement();

    /// Parse the rest of a block. The next token is its `{`.
    ///
    const CSTBlockStatement* parseBlockStatement(const StatementStart& start);

    const CSTStatement* parseBindingStatement(const StatementStart& start);
    const CSTStatement* parseIfStatement(const StatementStart& start);
    const CSTStatement* parseSwitchStatement(const StatementStart& start);

    /// Find the syntax declaration of a `case` or `default` label for the next token,
    /// which stands where a statement can begin. Returns null when the token begins no
    /// label. The place is a mixed position, so the function records a mixed-position
    /// use, as `lookUpSyntaxAtMixedPosition` does.
    ///
    const SyntaxDeclaration* lookUpSwitchLabelSyntax();

    /// Parse the cases of the body of a `switch` statement.
    ///
    CSTList<CSTSwitchCase> parseSwitchCasesToRegionEnd();

    /// Parse a `case` or `default` label, which `syntaxDeclaration` is the syntax
    /// declaration of.
    ///
    const CSTSwitchLabel* parseSwitchLabel(const SyntaxDeclaration* syntaxDeclaration);

    /// Parse the rest of a statement that begins with the keyword of a `case` or
    /// `default` label, which stands where the grammar allows no such label, and report
    /// it.
    ///
    const CSTStatement* parseSwitchLabelStatement(
        const SyntaxDeclaration* syntaxDeclaration,
        const StatementStart& start);

    const CSTMatchingPattern* parseMatchingPattern();

    /// Is a `;` directly inside the bracket pair that the next token opens? The next
    /// token must be an opening bracket.
    ///
    bool doesBracketPairAtCursorHoldSemicolon() const;

    const CSTStatement* parseForStatement(const StatementStart& start);

    /// Parse the rest of a C-style `for` statement, after its keyword `forKeyword`. The
    /// next token is its `(`.
    ///
    const CSTStatement* parseCStyleForStatement(const StatementStart& start, TokenIndex forKeyword);

    /// Parse the rest of a `for`-`in` statement, after its keyword `forKeyword`.
    ///
    const CSTStatement* parseForInStatement(const StatementStart& start, TokenIndex forKeyword);

    /// Parse the `in` clause of a `for`-`in` statement. The next token is its keyword.
    ///
    const CSTInClause* parseInClause();

    /// Parse the initializer of a C-style `for` statement, and add the names that it
    /// binds to the innermost scope.
    ///
    const CSTForInitializer* parseForInitializer();

    const CSTForAction* parseForAction();
    const CSTStatement* parseWhileStatement(const StatementStart& start);
    const CSTStatement* parseDoStatement(const StatementStart& start);

    /// Parse the `while` clause of a `do` statement. The next token is its keyword.
    ///
    const CSTDoWhileClause* parseDoWhileClause();

    /// Parse a `catch` clause. The next token is its keyword.
    ///
    const CSTCatchClause* parseCatchClause();

    const CSTStatement* parseReturnStatement(const StatementStart& start);
    const CSTStatement* parseBreakStatement(const StatementStart& start);
    const CSTStatement* parseContinueStatement(const StatementStart& start);
    const CSTStatement* parseDiscardStatement(const StatementStart& start);
    const CSTStatement* parseDeferStatement(const StatementStart& start);

    /// Parse the rest of a labeled statement. The next two tokens are its label and its
    /// `:`.
    ///
    const CSTStatement* parseLabeledStatement(const StatementStart& start);

    /// Does a declaration that the grammar allows in no statement scope begin at the
    /// next token: is the token a keyword that begins a declaration, with a name after
    /// it?
    ///
    bool doesDeclarationBeginInStatementScope() const;

    /// Report the declaration that begins at the next token, skip it, and return an
    /// error statement that stands for it.
    ///
    const CSTStatement* parseDeclarationInStatementScope(const StatementStart& start);

    /// Parse the rest of a statement that begins with a term: an assignment statement
    /// or an expression statement.
    ///
    const CSTStatement* parseTermStatement(const StatementStart& start);

    /// Parse the rest of an assignment whose target is `target`. The next token is the
    /// `=`.
    ///
    const CSTAssignment* parseAssignmentAfter(const CSTTerm* target, const NodeStart& start);

    /// Parse a binding. The next token is its keyword, `let` or `var`, which the caller
    /// has looked up for the syntax class of its place.
    ///
    const CSTBinding* parseBinding();

    const CSTBindingPattern* parseBindingPattern();
    void declareNamesOfBindingPattern(const CSTBindingPattern* pattern);

    /// Parse a condition clause. Where the source lacks its `(`, the condition is still
    /// parsed, and where it lacks the whole clause, the result is a missing node.
    ///
    const CSTConditionClause* parseConditionClause();

    const CSTCondition* parseCondition();

    void declareNamesOfCondition(const CSTConditionClause* conditionClause);
    const CSTElseClause* parseOptionalElseClause();

    /// Take the `;` that ends a statement, and return its index.
    ///
    /// Where the next token is no `;`, the function reports the error, and skips the
    /// tokens up to the place where the next statement most likely begins. It returns
    /// the index of a `;` that it finds there, or `kNoToken`.
    ///
    TokenIndex takeSemicolonOfStatementOrRecover();

    /// Is the token at `tokenIndex` the keyword of a clause that continues a statement
    /// after a statement that is its body: `else`, `while`, or `catch`?
    ///
    bool isKeywordOfClauseAfterBody(TokenIndex tokenIndex) const;

    //
    // # State
    //

    /// The token list of the source unit.
    ///
    const TokenList& m_tokenList;

    /// The tokens of `m_tokenList`.
    ///
    const List<Token>& m_tokens;

    /// The memory arena that the nodes of the tree are allocated from.
    ///
    MemoryArena& m_arena;

    /// The sink that the parser reports its diagnostics to.
    ///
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

    /// The cursor as it was before `skipRejectedTokens` last skipped the rejected
    /// tokens at it: the index of the token after the last token that the parser took,
    /// or skipped as part of a construct.
    ///
    TokenIndex m_endOfParsedTokens = 0;

    /// The cursor as `skipRejectedTokens` last left it.
    ///
    TokenIndex m_cursorAfterRejectedTokens = 0;

    /// The number of syntax errors that the parser has recorded, whether or not it
    /// reported each of them.
    ///
    Index m_errorCount = 0;

    /// The number of the errors of `m_errorCount` that `skipRejectedTokens` counted for
    /// the rejected tokens between `m_endOfParsedTokens` and the cursor.
    ///
    Index m_errorCountOfTrailingRejectedTokens = 0;

    /// Is the parser recovering from a syntax error? The parser reports no error while
    /// it is recovering, so that one error of the source gets one diagnostic. The
    /// comment on the section "Errors" of `slang-remastered-parser.cpp` says when a
    /// recovery ends.
    ///
    bool m_isRecovering = false;

    /// The number of `NestedConstructScope` objects that are alive, which is the number
    /// of constructs that the place that the parser is parsing is nested in.
    ///
    Index m_nestingDepth = 0;

    /// The height of a finished node, with what the parser needs to find the nodes that
    /// become the children of a node that it finishes later.
    ///
    struct FinishedNodeHeight
    {
        /// The index of the first token of the node.
        ///
        TokenIndex firstToken;

        /// The height of the node.
        ///
        Index height;
    };

    /// The heights of the finished nodes whose parents are not finished, in the order
    /// in which the parser finished the nodes. `recordHeightOfFinishedNode` describes
    /// how the parser uses the list.
    ///
    List<FinishedNodeHeight> m_heightsOfParentlessNodes;

    /// The node that the parser finished last, or null when it has finished none.
    ///
    const CSTNode* m_lastFinishedNode = nullptr;

    /// The scope of the source unit, which is around every other local scope and
    /// inside the scope of the module. It records no name: it stands between the scope
    /// of the module, which the parser does not change, and the scopes that it does.
    ///
    ParseScope m_sourceUnitScope;

    /// The innermost scope around the position of the parser.
    ///
    ParseScope* m_scope;

    /// The cursor as it was when `parseTerm` last returned, or `kNoToken` when
    /// `parseType` has returned since. An `=` that the parser finds out of place at
    /// that position directly follows a term that is not a type.
    ///
    TokenIndex m_endOfLastTerm = kNoToken;

    /// The index of the `;` that ended the last function, entry point, constructor or
    /// accessor without a body, or `kNoToken`. A `{` directly after that token is a
    /// body after a `;`.
    ///
    TokenIndex m_semicolonOfLastFunctionWithoutBody = kNoToken;

    /// How far the module-scope declarations of the source unit have come through the
    /// order that the grammar gives them.
    ///
    HeaderStage m_headerStage = HeaderStage::ModuleHeader;

    /// Is the statement that the parser is parsing one that stands directly in the
    /// body of a `switch` statement, and not in a block or as the body of a statement
    /// inside that body?
    ///
    bool m_isDirectlyInSwitchBody = false;

    /// The skipped ranges of the tree, in ascending order.
    ///
    List<SkippedTokenRange> m_skippedRanges;

    /// The mixed-position uses, in the order of their tokens.
    ///
    List<MixedPositionUse> m_mixedPositionUses;
};

} // namespace SlangRemastered
