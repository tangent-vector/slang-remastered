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

    CompileScope& m_compileScope;
    ValueTable& m_values;
    DiagnosticSink* m_sink;
};

/// Get the passing mode of the parameter of `binding`, which must be the binding of a
/// parameter of a callable.
///
/// A parameter states its passing mode with a keyword before its type, and a parameter
/// without such a keyword has the mode `in`.
///
PassingMode getPassingModeOfParameter(const DeclBinding* binding);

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
