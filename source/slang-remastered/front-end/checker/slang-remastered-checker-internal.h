// slang-remastered-checker-internal.h
#pragma once

///
/// This file declares the checker: the object that computes the facts of the analyses
/// of one module. Only the files that implement the checker include it, and
/// `slang-remastered-checker.h` declares what the rest of the compiler calls.
/// `checker.md` describes how the analyses run, and defines the terms *run*,
/// *requester* and *check context*.
///
/// The implementation of the checker is spread over several files, one for each part of
/// the work, and the class `Checker` below lists the parts.
///

#include "slang-remastered/front-end/checker/slang-remastered-checker.h"
#include "slang-remastered/front-end/slang-remastered-diagnostics.h"

namespace SlangRemastered
{

/// A list of diagnostics that have been reported and not yet shown to anyone.
///
/// The checker reports the diagnostics of one run of an analysis to a buffer, and not
/// to the sink of the compile, so that the diagnostics of a run can be dropped when its
/// work turns out not to count.
///
class DiagnosticBuffer
{
public:
    DiagnosticBuffer() = default;
    DiagnosticBuffer(const DiagnosticBuffer&) = delete;
    DiagnosticBuffer& operator=(const DiagnosticBuffer&) = delete;

    /// Drop the diagnostics that the buffer still holds.
    ///
    ~DiagnosticBuffer();

    /// Add `diagnostic`, a diagnostic struct, to the buffer.
    ///
    template<typename D>
    void add(const D& diagnostic)
    {
        // A sink takes a diagnostic struct only through a function template, so the
        // buffer keeps a copy of the struct, and the two functions that know its type.
        //
        Entry entry;
        entry.diagnostic = new D(diagnostic);
        entry.report = [](const void* held, DiagnosticSink* sink)
        { sink->diagnose(*static_cast<const D*>(held)); };
        entry.destroy = [](void* held) { delete static_cast<D*>(held); };
        m_entries.add(entry);
    }

    /// Report each diagnostic of the buffer to `sink`, in the order in which the buffer
    /// received them, and empty the buffer.
    ///
    void flushTo(DiagnosticSink* sink);

private:
    /// One diagnostic that the buffer holds.
    ///
    struct Entry
    {
        /// The diagnostic struct, which the buffer owns.
        ///
        void* diagnostic = nullptr;

        /// Report the diagnostic struct `held` to `sink`.
        ///
        void (*report)(const void* held, DiagnosticSink* sink) = nullptr;

        /// Delete the diagnostic struct `held`.
        ///
        void (*destroy)(void* held) = nullptr;
    };

    void clear();

    List<Entry> m_entries;
};

/// One run of an analysis: the computation of one fact.
///
struct AnalysisRun
{
    /// The key of the fact that the run computes.
    ///
    AnalysisKey key;

    /// The run whose request started this run, or null when the request came from the
    /// function that checks a module.
    ///
    AnalysisRun* requester = nullptr;

    /// The diagnostics that the run has reported.
    ///
    DiagnosticBuffer diagnostics;

    /// Has a diagnostic already reported that the fact of the run depends on itself?
    ///
    bool hasReportedCycle = false;
};

/// The accesses that a place allows: a set of the enumerators of `Access`.
///
using AccessSet = uint8_t;
struct Access
{
    enum Enum : AccessSet
    {
        /// The content of the place can be read.
        ///
        Read = 1 << 0,

        /// The content of the place can be replaced as a whole.
        ///
        Write = 1 << 1,

        /// The content of the place can be changed in part, as an `inout` parameter
        /// changes its argument.
        ///
        Modify = 1 << 2,

        Everything = Read | Write | Modify,
    };
};

/// What the checker knows about one local variable of the body that it is checking.
///
struct LocalInfo
{
    /// The type of the variable.
    ///
    const Value* type = nullptr;

    /// The accesses that the variable allows.
    ///
    AccessSet accesses = 0;
};

/// What the checker knows about the body that it is checking: the body of a callable,
/// or the initial value of a variable.
///
struct BodyContext
{
    /// The leaf content of the callable, or null for an initial value.
    ///
    const DeclContent* callable = nullptr;

    /// The type of the value that a `return` statement of the body returns, or null
    /// for an initial value.
    ///
    const Value* resultType = nullptr;

    /// The type of the instance that `this` denotes in the body, or null when the body
    /// has no instance.
    ///
    const Value* typeOfThis = nullptr;

    /// The accesses that `this` allows in the body.
    ///
    AccessSet accessesOfThis = 0;

    /// The innermost loop around the statement that the checker is checking, or null.
    ///
    BodyNode* innermostLoop = nullptr;

    /// The local variables that the checker has met in the body so far.
    ///
    Dictionary<const DeclBinding*, LocalInfo> locals;
};

/// A prepared term: what the checker makes of a term before it knows what the place
/// of the term needs. `checker.md` describes the kinds.
///
struct PreparedTerm
{
    enum class Kind : uint8_t
    {
        /// The term has an error, which has been reported.
        ///
        Error,

        /// The term denotes `value`, which the front end knows: a type, a module, a
        /// generic declaration.
        ///
        Normalized,

        /// The term denotes a value of the type `type`, which `expr` computes.
        ///
        Value,

        /// The term denotes a place that holds a value of the type `type` and allows
        /// `accesses`, which `expr` denotes.
        ///
        Location,

        /// The term names the functions of `candidates`, and only a call can choose
        /// among them.
        ///
        OverloadSet,

        /// The term is a numeric literal, which takes its type from its place.
        ///
        Literal,

        /// The term is a call that several functions of `candidates` can take, with the
        /// arguments `arguments`. The type that the place of the call needs can choose
        /// among them.
        ///
        PendingCall,
    };

    Kind kind = Kind::Error;

    /// The term of the syntax tree.
    ///
    const CSTTerm* syntax = nullptr;

    const Value* value = nullptr;
    BodyNode* expr = nullptr;
    const Value* type = nullptr;
    AccessSet accesses = 0;

    /// The name that the source text gives the functions of an overload set or of a
    /// pending call, for a message.
    ///
    UnownedStringSlice name;

    List<const DeclBinding*> candidates;
    List<PreparedTerm> arguments;
};

/// What varies while the checker checks a piece of syntax.
///
struct CheckContext
{
    /// The run that the checking is part of.
    ///
    AnalysisRun* run = nullptr;

    /// The scope from which the checking looks up each name of the syntax.
    ///
    const Scope* scope = nullptr;

    /// The syntax tree that holds the syntax.
    ///
    const SyntaxTree* tree = nullptr;

    /// What the checker knows about the body that the syntax is part of, or null for
    /// syntax outside a body, such as the type of a parameter.
    ///
    BodyContext* body = nullptr;
};

/// The checker of one module.
///
class Checker
{
public:
    /// Create a checker that stores its results in `compileScope`, and reports to
    /// `sink`.
    ///
    Checker(CompileScope& compileScope, DiagnosticSink* sink);

    //
    // Running the analyses, in `slang-remastered-checker.cpp`
    //

    /// Run each analysis for each declaration of the module of `moduleBinding` that the
    /// analysis is about.
    ///
    void checkDeclarationsOfModule(const DeclBinding* moduleBinding);

    /// Get the fact that the analysis `analysis` computes about the declaration of
    /// `binding`, and compute it first when nothing has asked for it before.
    ///
    /// `requester` is the run that asks for the fact, or null for the function that
    /// checks a module. When the fact is being computed already, the fact depends on
    /// itself: the function reports that once for the fact, to `requester`, and returns
    /// the error value as its result.
    ///
    /// The content class of the declaration must have the analysis.
    ///
    AnalysisResult require(AnalysisRun* requester, Analysis analysis, const DeclBinding* binding);

    /// Report `diagnostic`, a diagnostic struct, as a diagnostic of the run of
    /// `context`.
    ///
    template<typename D>
    void diagnose(const CheckContext& context, const D& diagnostic)
    {
        context.run->diagnostics.add(diagnostic);
    }

    /// Report that the compiler does not support `construct` yet, at `range`.
    /// `construct` is a noun phrase with an article.
    ///
    void diagnoseNotSupportedYet(
        const CheckContext& context,
        const char* construct,
        SourceRange range);

    //
    // The analysis `Signature`, in `slang-remastered-signatures.cpp`
    //

    /// Compute the fact of `run`, which must be a run of the analysis `Signature`.
    ///
    AnalysisResult computeSignature(AnalysisRun& run);

    //
    // Terms, in `slang-remastered-term-checking.cpp`
    //

    /// Check `term` as a term that must name a proper type.
    ///
    /// Returns the type, or the error value when the term names none, in which case the
    /// function has reported why, unless the parser already reported the term.
    ///
    const Value* checkTypeTerm(const CheckContext& context, const CSTTerm* term);

    /// Get the reference to the declaration of `binding` as code inside that
    /// declaration, or beside it in its scope, refers to it.
    ///
    /// The result is normalized: a reference to a type alias is the type that the alias
    /// names. Returns the error value, and reports at `range`, when the compiler does
    /// not support such a reference yet.
    ///
    const Value* getReferenceFromInside(
        const CheckContext& context,
        const DeclBinding* binding,
        SourceRange range);

    //
    // Expressions, in `slang-remastered-expressions.cpp`
    //

    /// Prepare `term`: find out what it denotes, as far as that can be told without
    /// knowing what the place of the term needs.
    ///
    PreparedTerm prepareTerm(const CheckContext& context, const CSTTerm* term);

    /// Check `prepared` as a term that must give a value of the type `expectedType`.
    ///
    /// Returns the expression that computes the value, or an `ErrorExpr` when the term
    /// gives no such value, in which case the function has reported why, unless the
    /// term already had an error.
    ///
    BodyNode* checkTerm(
        const CheckContext& context,
        const PreparedTerm& prepared,
        const Value* expectedType);

    /// Settle `prepared`: decide everything about it that its place leaves open. The
    /// result has the kind `Error`, `Normalized`, `Value` or `Location`.
    ///
    PreparedTerm settleTerm(const CheckContext& context, const PreparedTerm& prepared);

    /// Settle `prepared` as a term that must give a value of whatever type it has.
    ///
    /// Returns the expression that computes the value, or an `ErrorExpr`, as
    /// `checkTerm` does.
    ///
    BodyNode* settleTermAsValue(const CheckContext& context, const PreparedTerm& prepared);

    /// Create a body node of the class `nodeClass` that came from the syntax node
    /// `origin`.
    ///
    BodyNode* newNode(BodyNodeClass nodeClass, const CSTNode* origin);

    /// Make `children` the nodes beneath `node`.
    ///
    void setChildren(BodyNode* node, const List<const BodyNode*>& children);

    /// Create the expression that stands for a term with an error.
    ///
    BodyNode* newErrorExpr(const CSTNode* origin);

    /// Get the type of the core module with the name `name`, such as `Bool`.
    ///
    const Value* getTypeOfCoreModule(const char* name);

    //
    // Statements and bodies, in `slang-remastered-statements.cpp`
    //

    /// Compute the fact of `run`, which must be a run of the analysis `Body`.
    ///
    AnalysisResult computeBody(AnalysisRun& run);

    /// Compute the fact of `run`, which must be a run of the analysis `Initializer`.
    ///
    AnalysisResult computeInitializer(AnalysisRun& run);

private:
    AnalysisResult runAnalysis(AnalysisRun& run);
    void reportCycle(AnalysisRun* requester, const AnalysisKey& key);
    void checkDeclarationsOfScope(const Scope* scope);
    void checkDeclaration(const DeclBinding* binding);

    const Value* getTypeOfVariable(const CheckContext& context, const DeclBinding* binding);
    const Value* getFuncTypeOfCallable(const CheckContext& context, const DeclContent* content);
    const Value* getTypeOfEnumCase(const CheckContext& context, const DeclBinding* binding);
    const Value* getResultTypeOfConstructor(
        const CheckContext& context,
        const DeclBinding* binding);
    const Value* checkOptionalTypeTerm(const CheckContext& context, const CSTTerm* term);

    const Value* evaluateStaticTerm(const CheckContext& context, const CSTTerm* term);
    const Value* evaluateNameTerm(const CheckContext& context, const CSTNameTerm* term);
    const Value* evaluateMemberTerm(const CheckContext& context, const CSTMemberTerm* term);
    const Value* evaluateFunctionTypeTerm(
        const CheckContext& context,
        const CSTFunctionTypeTerm* term);
    const Value* checkParameterTypeTerm(
        const CheckContext& context,
        const CSTTerm* term,
        PassingMode& outPassingMode);
    const Value* normalizeReference(const CheckContext& context, const Value* path);
    bool isProperType(const Value* value) const;

    PreparedTerm makeErrorTerm(const CSTTerm* term);
    PreparedTerm makeValueTerm(const CSTTerm* term, BodyNode* expr);
    PreparedTerm prepareNameTerm(const CheckContext& context, const CSTNameTerm* term);
    PreparedTerm prepareReferenceToBinding(
        const CheckContext& context,
        const CSTTerm* term,
        const DeclBinding* binding);
    PreparedTerm prepareVariable(
        const CheckContext& context,
        const CSTTerm* term,
        const DeclBinding* binding);
    PreparedTerm prepareKeywordTerm(const CheckContext& context, const CSTKeywordTerm* term);
    PreparedTerm prepareLiteralTerm(const CheckContext& context, const CSTLiteralTerm* term);
    PreparedTerm prepareTupleTerm(const CheckContext& context, const CSTTupleTerm* term);
    PreparedTerm prepareMemberTerm(const CheckContext& context, const CSTMemberTerm* term);
    PreparedTerm prepareCallTerm(const CheckContext& context, const CSTCallTerm* term);
    PreparedTerm prepareOperatorTerm(
        const CheckContext& context,
        const CSTTerm* term,
        TokenIndex operatorToken,
        const CSTTerm* firstOperand,
        const CSTTerm* secondOperand);
    PreparedTerm resolveCall(
        const CheckContext& context,
        const CSTTerm* term,
        UnownedStringSlice name,
        const List<const DeclBinding*>& candidates,
        const List<PreparedTerm>& arguments);
    PreparedTerm finishCall(
        const CheckContext& context,
        const CSTTerm* term,
        const DeclBinding* callee,
        const List<PreparedTerm>& arguments);
    PreparedTerm choosePendingCall(
        const CheckContext& context,
        const PreparedTerm& pending,
        const Value* expectedType);
    bool canPass(
        const CheckContext& context,
        const PreparedTerm& argument,
        const Value* paramType,
        PassingMode passingMode);
    BodyNode* passArgument(
        const CheckContext& context,
        const PreparedTerm& argument,
        const Value* paramType,
        PassingMode passingMode);
    const Value* getDefaultType(const CheckContext& context, const PreparedTerm& prepared);
    BodyNode* makeConstantOfLiteral(const PreparedTerm& literal, const Value* type);
    void appendTypesOfArguments(
        const CheckContext& context,
        StringBuilder& builder,
        const List<PreparedTerm>& arguments);

    BodyNode* checkStatement(const CheckContext& context, const CSTStatement* statement);
    BodyNode* checkBlock(const CheckContext& context, const CSTBlockStatement* block);
    BodyNode* checkBindingStatement(CheckContext& context, const CSTBindingStatement* statement);
    BodyNode* checkAssignment(const CheckContext& context, const CSTAssignmentStatement* statement);
    BodyNode* checkExpressionStatement(
        const CheckContext& context,
        const CSTExpressionStatement* statement);
    BodyNode* checkIf(const CheckContext& context, const CSTIfStatement* statement);
    BodyNode* checkWhile(const CheckContext& context, const CSTWhileStatement* statement);
    BodyNode* checkReturn(const CheckContext& context, const CSTReturnStatement* statement);
    BodyNode* checkJump(const CheckContext& context, const CSTStatement* statement);
    BodyNode* checkCondition(const CheckContext& context, const CSTConditionClause* clause);
    BodyNode* newErrorStmt(const CSTNode* origin);

    CompileScope& m_compileScope;
    ValueTable& m_values;
    DiagnosticSink* m_sink;

    /// The binding of the module that the checker checks.
    ///
    const DeclBinding* m_moduleBinding = nullptr;
};

/// Get the passing mode of the parameter of `binding`, which must be the binding of a
/// parameter of a callable.
///
/// A parameter states its passing mode with a keyword before its type, and a parameter
/// without such a keyword has the mode `in`.
///
PassingMode getPassingModeOfParameter(const DeclBinding* binding);

/// Get the accesses that the variable of `binding` allows, which must be the binding of
/// a variable that collection created.
///
/// A parameter allows what its passing mode says, and any other variable allows every
/// access when its keyword is `var`, and reading alone otherwise.
///
AccessSet getAccessesOfVariable(const DeclBinding* binding);

/// Get the passing mode that the keyword of `term` states.
///
PassingMode getPassingModeOfTerm(const SyntaxTree& tree, const CSTPassingModeTerm* term);

/// Append to `builder` a phrase that names the fact with the key `key` in a message for
/// a person, such as `the type of field 'x'`.
///
void appendDescriptionOfFact(StringBuilder& builder, const AnalysisKey& key);

/// Append to `builder` a phrase that says what `value` is in a message for a person,
/// such as `function 'f'`.
///
void appendDescriptionOfValue(StringBuilder& builder, const Value* value);

} // namespace SlangRemastered
