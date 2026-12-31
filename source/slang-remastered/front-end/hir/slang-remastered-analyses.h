// slang-remastered-analyses.h
#pragma once

///
/// This file declares the tables that hold the results of the analyses of one compile,
/// and the compile scope that owns them. `hir.md` describes analyses, and defines the
/// terms *analysis*, *fact*, *entry* and *compile scope*.
///
/// The tables hold facts and compute none: the checker, which
/// `../checker/slang-remastered-checker.h` declares, runs each analysis and stores its
/// result here.
///

#include "slang-remastered/front-end/hir/slang-remastered-values.h"

namespace SlangRemastered
{

/// The key of a fact: an analysis, and the binding of the declaration that the fact is
/// about.
///
struct AnalysisKey
{
    Analysis analysis = Analysis::Count;
    const DeclBinding* binding = nullptr;

    bool operator==(const AnalysisKey& other) const
    {
        return analysis == other.analysis && binding == other.binding;
    }
    HashCode64 getHashCode() const;
};

/// The result of an analysis: the fact that it computed.
///
struct AnalysisResult
{
    /// The value that the analysis computed, which is never null in a result that a
    /// table holds.
    ///
    const Value* value = nullptr;
};

/// How far the computation of one fact has come.
///
enum class AnalysisEntryState : uint8_t
{
    /// Nothing has asked for the fact.
    ///
    Absent,

    /// The analysis is computing the fact, and the table holds no result for it.
    ///
    Running,

    /// The table holds the fact, which never changes again.
    ///
    Complete,
};

/// The tables of the analysis results of one compile: one entry for each fact that
/// something has asked for.
///
class AnalysisTables
{
public:
    /// Get how far the computation of the fact with the key `key` has come.
    ///
    AnalysisEntryState getStateOfEntry(const AnalysisKey& key) const;

    /// Get the fact with the key `key`, or null when its entry is not complete. The
    /// result is valid until the next call of `beginEntry`.
    ///
    const AnalysisResult* findResult(const AnalysisKey& key) const;

    /// Record that the analysis of `key` has begun to compute its fact. The entry must
    /// be absent, and the content class of the declaration must have the analysis.
    ///
    void beginEntry(const AnalysisKey& key);

    /// Store `result` as the fact with the key `key`. The entry must be running.
    ///
    void completeEntry(const AnalysisKey& key, const AnalysisResult& result);

private:
    struct Entry
    {
        AnalysisEntryState state = AnalysisEntryState::Absent;
        AnalysisResult result;
    };

    Dictionary<AnalysisKey, Entry> m_entries;
};

/// Check that `analyses` holds the facts of the module of `moduleBinding` that checking
/// the module leaves behind, whatever source text the module came from.
///
/// The function checks the following, for each declaration beneath `moduleBinding` and
/// each analysis that the content class of the declaration has:
///
/// - The entry of the fact is complete.
/// - The fact of `Signature` about a function, an entry point or a constructor is a
///   function type, which has one parameter for each parameter of the declaration, with
///   the type that is the fact of `Signature` about that parameter.
/// - The fact of `Signature` about any other declaration is a type or the error value.
///
/// Returns `true` when every property holds. Otherwise the function appends a
/// description of the first property that it found broken to `outProblem`, and returns
/// `false`.
///
/// `moduleBinding` must not be null.
///
bool verifyAnalyses(
    const DeclBinding* moduleBinding,
    const AnalysisTables& analyses,
    StringBuilder& outProblem);

/// The compile scope of one module: the owner of every object that the compile of the
/// module creates.
///
/// The declarations, the values and the facts of the compile refer to each other by
/// address, and all of them are valid for as long as the compile scope exists.
///
struct CompileScope
{
    CompileScope();

    /// The arena from which the compile allocates its declarations and its values.
    ///
    MemoryArena arena;

    /// The table that holds the values of the compile.
    ///
    ValueTable values;

    /// The tables that hold the facts of the compile.
    ///
    AnalysisTables analyses;
};

} // namespace SlangRemastered
