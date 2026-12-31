// slang-remastered-analyses.h
#pragma once

///
/// This file declares the tables that hold the results of the analyses of one compile.
/// `hir.md` describes analyses, and defines the terms *analysis*, *fact* and *entry*.
///
/// The tables hold facts and compute none: the checker, which
/// `../checker/slang-remastered-checker.h` declares, runs each analysis and stores its
/// result here.
///

#include "slang-remastered/front-end/hir/slang-remastered-bodies.h"

namespace SlangRemastered
{

/// The key of a fact: an analysis, and what the fact is about.
///
/// A fact of most analyses is about one declaration. A fact of `Satisfaction` is about
/// a conformance and one requirement of the interface that the conformance names.
///
struct AnalysisKey
{
    Analysis analysis = Analysis::Count;

    /// The binding of the declaration that the fact is about, which is the conformance
    /// for a fact of `Satisfaction`.
    ///
    const DeclBinding* binding = nullptr;

    /// The binding of the requirement that a fact of `Satisfaction` is about, and null
    /// in the key of a fact of any other analysis.
    ///
    const DeclBinding* requirement = nullptr;

    /// The implied witness whose interface has the requirement of `requirement`, in
    /// terms of the generic parameters that the struct of the conformance can name,
    /// when a fact of `Satisfaction` is about a requirement of the interface of a
    /// base that the struct does not state itself. The root of the implied witness is
    /// then the path to the conformance of `binding`. Null in every other key.
    ///
    const Value* impliedWitness = nullptr;

    bool operator==(const AnalysisKey& other) const
    {
        if (analysis != other.analysis || binding != other.binding)
            return false;
        return requirement == other.requirement && impliedWitness == other.impliedWitness;
    }
    HashCode64 getHashCode() const;
};

/// The result of an analysis: the fact that it computed.
///
/// The fact of `Signature`, of `ConformanceTarget` or of `Satisfaction` is a value.
/// The fact of `Initializer` or of `Body` is a body node, or nothing when the
/// declaration has no initial value or no body. The fact of `Body` is also nothing
/// when the checker does not check the body, for one of the reasons that `hir.md`
/// lists.
///
struct AnalysisResult
{
    /// The value that the analysis computed, or null for an analysis whose fact is no
    /// value.
    ///
    const Value* value = nullptr;

    /// The body node that the analysis computed, or null.
    ///
    const BodyNode* node = nullptr;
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
/// Each analysis has a table of its own, in which what a fact is about finds the entry
/// of the fact: the binding of a declaration, and for `Satisfaction` also the binding
/// of a requirement. An `AnalysisKey` names an entry by the analysis and those
/// bindings.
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
    /// be absent, the class of the leaf content of the declaration must have the
    /// analysis, and the key must name a requirement exactly when the analysis is
    /// `Satisfaction`.
    ///
    void beginEntry(const AnalysisKey& key);

    /// Store `result` as the fact with the key `key`. The entry must be running, and
    /// `result` must hold a value when the analysis is neither `Initializer` nor
    /// `Body`.
    ///
    void completeEntry(const AnalysisKey& key, const AnalysisResult& result);

private:
    struct Entry
    {
        AnalysisEntryState state = AnalysisEntryState::Absent;
        AnalysisResult result;
    };

    // We keep the tables of all the analyses in one dictionary, which can tell their
    // entries apart because a key holds its analysis.
    //
    Dictionary<AnalysisKey, Entry> m_entries;
};

/// Append to `outKeys` the key of each fact that the analysis `analysis` computes
/// about the declaration of `binding`, as far as `analyses` tells which facts those
/// are. The content class of the declaration must have the analysis.
///
/// Every analysis but `Satisfaction` computes one fact about a declaration.
/// `Satisfaction` computes one fact about a conformance for each requirement of the
/// interface that the conformance names, and one for each requirement of the
/// interface of each implied witness that one of these facts introduces. The function
/// appends the keys that `appendKeysOfFactsOfSatisfaction` gives for the conformance
/// itself, and directly after a key whose fact introduces an implied witness, the
/// keys that it appends in the same way for that witness. It therefore appends more
/// keys as `analyses` comes to hold more facts.
///
void appendKeysOfFacts(
    const AnalysisTables& analyses,
    Analysis analysis,
    const DeclBinding* binding,
    List<AnalysisKey>& outKeys);

/// Append to `outKeys` the key of the fact of `Satisfaction` about each requirement of
/// the interface of one witness of a struct, in the order of the requirements.
///
/// `conformance` is the binding of a conformance that the struct states. The witness
/// is the path to that conformance when `impliedWitness` is null. Otherwise it is
/// `impliedWitness`, an implied witness that has the path to the conformance as its
/// root, in terms of the generic parameters that the struct can name.
///
/// The interface is the one in the fact that states the proposition of the witness:
/// the fact of `ConformanceTarget` about the conformance, or the fact of `Signature`
/// about the conformance requirement that an implied witness refers to. The function
/// appends nothing while `analyses` does not hold that fact, or when that fact is the
/// error value.
///
void appendKeysOfFactsOfSatisfaction(
    const AnalysisTables& analyses,
    const DeclBinding* conformance,
    const Value* impliedWitness,
    List<AnalysisKey>& outKeys);

/// Find the implied witness that the fact with the key `key` *introduces*: the fact
/// itself, when it is the reference to the requirement of the key through the witness
/// of the key.
///
/// The fact of `Satisfaction` about the conformance requirement of a base of an
/// interface is the witness that the struct conforms to the base. That witness is
/// such a reference when the struct states no conformance to the base and no earlier
/// witness of the struct proves the same proposition, and the struct then has
/// something to provide for each requirement of the interface of the base, which
/// the facts with the keys of that implied witness state.
///
/// Returns null for any other fact, and while `analyses` does not hold the fact.
///
const Value* findImpliedWitnessThatFactIntroduces(
    const AnalysisTables& analyses,
    const AnalysisKey& key);

/// Check that `analyses` holds the facts of the module of `moduleBinding` that checking
/// the module leaves behind, whatever source text the module came from.
///
/// The function checks the following, for each declaration beneath `moduleBinding` and
/// each key that `appendKeysOfFacts` gives for the declaration and an analysis that its
/// content class has:
///
/// - The entry of the fact is complete.
/// - The fact of `Signature` about a function, an entry point or a constructor is a
///   function type, which has one parameter for each parameter of the declaration, with
///   the type that is the fact of `Signature` about that parameter. Before those, it
///   has a parameter of the mode `in` for the instance when the callable is called on
///   one. The function does not check the type of that parameter, because only the
///   checker computes the type of the instances of a declaration.
/// - The fact of `Signature` about a witness parameter or about a conformance
///   requirement is a conformance proposition or the error value.
/// - The fact of `Signature` about any other declaration is a type that is no
///   proposition, or the error value.
/// - The fact of `Initializer` is an expression or nothing, and the fact of `Body` is a
///   block statement or nothing. A body node that is a fact has the parts that
///   `verifyBodyNode` checks.
/// - The fact of `ConformanceTarget` is a conformance proposition or the error value.
/// - The fact of `Satisfaction` about an associated type is a type that is no
///   proposition, or the error value. The fact about a conformance requirement is a
///   witness or the error value. The fact about any other requirement is a path or
///   the error value.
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

} // namespace SlangRemastered
