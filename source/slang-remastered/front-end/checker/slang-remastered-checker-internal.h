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
#include "slang-remastered/front-end/checker/slang-remastered-lookup.h"
#include "slang-remastered/front-end/hir/slang-remastered-core-types.h"
#include "slang-remastered/front-end/hir/slang-remastered-value-refs.h"
#include "slang-remastered/front-end/parser/slang-remastered-operators.h"
#include "slang-remastered/front-end/slang-remastered-diagnostics.h"

namespace SlangRemastered
{

/// Parse the spelling `spelling` of an integer literal that is not malformed.
///
/// Returns `false` when the literal has a suffix, or when its value does not fit an
/// unsigned integer of 64 bits.
///
bool parseIntegerLiteral(UnownedStringSlice spelling, uint64_t& outValue);

/// A list of diagnostics that have been reported and not yet passed to a sink.
///
/// Each universe of a run has a buffer, which holds the diagnostics that the run
/// reports in that universe. `Universe` describes universes.
///
class DiagnosticBuffer
{
public:
    DiagnosticBuffer() = default;
    DiagnosticBuffer(const DiagnosticBuffer&) = delete;
    DiagnosticBuffer& operator=(const DiagnosticBuffer&) = delete;

    /// Take the diagnostics of `other`, which holds none afterward.
    ///
    /// A buffer owns its diagnostics and cannot be copied, so the two move operations
    /// are how what a universe holds passes by value to the code that keeps it, as a
    /// judgment of a candidate keeps the reports of its check.
    ///
    DiagnosticBuffer(DiagnosticBuffer&& other);

    /// Drop the diagnostics that the buffer holds, and take those of `other`, which
    /// holds none afterward.
    ///
    DiagnosticBuffer& operator=(DiagnosticBuffer&& other);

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
        entry.severity = D::getInfo()->severity;
        entry.report = [](const void* held, DiagnosticSink* sink)
        { sink->diagnose(*static_cast<const D*>(held)); };
        entry.destroy = [](void* held) { delete static_cast<D*>(held); };
        m_entries.add(entry);
    }

    /// Report each diagnostic of the buffer to `sink`, in the order in which the buffer
    /// received them, and empty the buffer.
    ///
    void flushTo(DiagnosticSink* sink);

    /// Get the number of diagnostics that the buffer holds.
    ///
    Index getCount() const { return m_entries.getCount(); }

    /// Does the buffer hold a diagnostic whose definition gives it the severity of an
    /// error, or a higher one?
    ///
    bool holdsError() const;

    /// Move each diagnostic of `other` to the end of this buffer, in the order in which
    /// `other` received them. `other` holds none afterward.
    ///
    void takeAllFrom(DiagnosticBuffer& other);

private:
    /// One diagnostic that the buffer holds.
    ///
    struct Entry
    {
        /// The diagnostic struct, which the buffer owns.
        ///
        void* diagnostic = nullptr;

        /// The severity that the definition of the diagnostic gives it.
        ///
        Severity severity = Severity::Error;

        /// Report the diagnostic struct `held` to `sink`.
        ///
        void (*report)(const void* held, DiagnosticSink* sink) = nullptr;

        /// Delete the diagnostic struct `held`.
        ///
        void (*destroy)(void* held) = nullptr;
    };

    /// Delete each diagnostic that the buffer holds, and empty the buffer.
    ///
    void clear();

    List<Entry> m_entries;
};

/// A *reduction* computes what a requirement of an interface is through a conformance
/// of a nominal type, at the generic arguments of a path to a stated conformance of the
/// nominal type.
///
struct Reduction
{
    /// The witness of the conformance: that path, or an implied witness with that path
    /// as its root.
    ///
    const Value* witnessOfConformance = nullptr;

    /// The binding of the requirement.
    ///
    const DeclBinding* requirement = nullptr;

    bool operator==(const Reduction& other) const
    {
        return witnessOfConformance == other.witnessOfConformance &&
               requirement == other.requirement;
    }
};

/// An *extension application* is the computation that decides whether a generic
/// extension applies to a type, for code that looks up its names from one scope:
/// whether the extension extends the type at some generic arguments for its declared
/// parameters, and each constraint of the extension holds for those arguments. Its
/// *answer* is what the checker finds for it: that the extension applies, that it does
/// not, or that an error which a diagnostic has reported keeps the checker from
/// telling. An answer of the last kind is *blocked by an error*.
///
/// An `ExtensionApplication` holds what identifies one such computation.
///
struct ExtensionApplication
{
    /// The binding of the generic extension.
    ///
    const DeclBinding* extension = nullptr;

    /// The type about which the application decides whether the extension applies to
    /// it, which is a nominal type.
    ///
    const Value* type = nullptr;

    /// The scope from which the code that asks looks up its names. The answer can
    /// depend on it, because a constraint of the extension can hold by a `where` clause
    /// of a declaration around that code.
    ///
    const Scope* scope = nullptr;

    bool operator==(const ExtensionApplication& other) const
    {
        return extension == other.extension && type == other.type && scope == other.scope;
    }
};

/// What a universe of a run holds: what the run has produced in the universe beside the
/// results of its checking. `Universe` describes universes.
///
/// A universe holds the diagnostics that the run has reported in it, and a *record* of
/// each of those diagnostics that the checker reports once for many requests. Such a
/// record keeps a later request from a second report, and tells it that an error keeps
/// the checker from answering. A record therefore stands exactly as long as its
/// diagnostic does, which is why the universe of the diagnostic holds it.
///
/// The contents of the universes that a run is in also form a chain, from the current
/// universe outward, through `outer`.
///
struct UniverseContents
{
    /// Move everything that `other` holds to the end of what these contents hold, in
    /// the order in which `other` received it. `other` holds nothing afterward.
    ///
    void takeAllFrom(UniverseContents& other);

    /// The diagnostics that the run has reported in the universe.
    ///
    DiagnosticBuffer diagnostics;

    /// The key of each fact that the run has asked for in the universe while the
    /// analysis of the fact was running. Such a request closes a cycle, which the run
    /// has reported in the universe.
    ///
    List<AnalysisKey> keysOfReportedCycles;

    /// The reductions that the run has reported in the universe as reductions without a
    /// result.
    ///
    List<Reduction> reportedReductionsWithoutResult;

    /// The extension applications that the run has reported in the universe as ones
    /// that the checker cannot decide.
    ///
    List<ExtensionApplication> reportedExtensionApplications;

    /// Has the run reported in the universe that more than
    /// `kMaxCountOfExtensionApplicationsOfOutermostOne` extension applications began
    /// while one was in progress?
    ///
    bool hasReportedTooManyExtensionApplications = false;

    /// The contents of the universe around this one. Null for the outermost universe of
    /// a run, and for the contents of a universe that its run has left.
    ///
    UniverseContents* outer = nullptr;
};

/// The checked term that a check of a pending call gave without a report.
///
struct KeptCheckOfPendingCall
{
    /// The classifier that the check expected of the call, or null for the call as
    /// `Checker::settleTerm` settles it.
    ///
    const Value* expectedClassifier = nullptr;

    BodyNode* checkedTerm = nullptr;
};

/// One run of an analysis: the computation of one fact.
///
struct AnalysisRun
{
    //
    // A run is not copied, because `contentsOfCurrentUniverse` can point to
    // `contentsOfOutermostUniverse`, a member of the run itself.
    //

    AnalysisRun() = default;
    AnalysisRun(const AnalysisRun&) = delete;
    AnalysisRun& operator=(const AnalysisRun&) = delete;

    /// The key of the fact that the run computes.
    ///
    AnalysisKey key;

    /// The run whose request started this run, or null when the request came from
    /// `Checker::checkDeclaration`, which asks for each fact of a module in turn.
    ///
    AnalysisRun* requester = nullptr;

    /// The contents of the outermost universe of the run, whose diagnostics the run
    /// passes to the sink of the checker when it ends.
    ///
    UniverseContents contentsOfOutermostUniverse;

    /// The contents of the current universe of the run: the universe in which the run
    /// reports now.
    ///
    UniverseContents* contentsOfCurrentUniverse = &contentsOfOutermostUniverse;

    /// The kept checks of each pending call that the run has made, at the index of the
    /// call, which `PreparedTerm::indexOfPendingCall` holds.
    ///
    /// The checker asks for the same check of a pending call many times: the inference
    /// of generic arguments asks which type an argument can have, the judgment of a
    /// candidate passes the argument, and the call that is built passes it again. Where
    /// an argument of a pending call is a pending call itself, each of those checks
    /// would check the inner call anew, and the work would multiply with each level of
    /// nesting, as in a sum of many literals. A check that reports nothing gives the
    /// same checked term each time, so the run keeps that term.
    ///
    List<List<KeptCheckOfPendingCall>> keptChecksOfPendingCalls;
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

/// A *jump target*: a statement around the statement that the checker is checking
/// that is a loop or a `switch` statement, or that has a label.
///
/// A jump with a label names the innermost jump target that has the label, and a jump
/// without a label takes the innermost jump target of a kind that the jump allows. A
/// `break` can leave only a loop or a `switch` statement, and a `continue` can
/// continue only a loop, so a label names a target of another kind by mistake. The
/// list of the jump targets also holds the targets around a `defer` statement, which
/// no jump in the deferred statement can take.
///
struct JumpTarget
{
    /// The label of the statement, or an empty slice when the statement has none.
    ///
    UnownedStringSlice label;

    /// The statement beneath the label, and beneath every other label that stands
    /// between the label and that statement, or null when the target has no label.
    ///
    const CSTStatement* statementBeneathLabels = nullptr;

    /// The node of the loop or of the `Switch` when the target is a loop or a `switch`
    /// statement, and null when the target is a statement of any other kind.
    ///
    /// The target of a label on such a statement exists before the checker reaches
    /// the statement, so `loopOrSwitch` is null in it until a `JumpTargetScope` fills
    /// it in. No jump meets the target in that state: between the label and the
    /// body of the loop or the cases of the `switch` statement, the checker checks
    /// only the initializer and the condition of the loop, or the subject of the
    /// `switch` statement, which hold no jump.
    ///
    BodyNode* loopOrSwitch = nullptr;
};

/// The labels that the checker has met so far in one `switch` statement. No later
/// label of the statement may state what one of them states.
///
struct LabelsOfSwitch
{
    /// Has a case stated the label `default`?
    ///
    bool hasDefault = false;

    /// The values that the `case` labels have stated.
    ///
    List<const Value*> values;
};

/// The innermost `defer` statement around the statement that the checker is checking:
/// whether there is one, and where it stands among the jump targets and among the
/// `do`-`catch` statements.
///
struct InnermostDefer
{
    /// Is a `defer` statement around the statement that the checker is checking?
    ///
    bool exists = false;

    /// The number of jump targets at the start of `BodyContext::jumpTargetsAround`
    /// that stand around the `defer` statement, or zero when `exists` does not hold.
    /// Control cannot leave a deferred statement by a jump, so no jump in the deferred
    /// statement can take one of those targets.
    ///
    Index countOfJumpTargetsAround = 0;

    /// The number of entries at the start of `BodyContext::doCatchesAround` whose
    /// `do`-`catch` statements stand around the `defer` statement, or zero when
    /// `exists` does not hold. A thrown error cannot leave a deferred statement, so no
    /// `catch` clause of one of those statements takes a thrown error of the deferred
    /// statement.
    ///
    Index countOfDoCatchesAround = 0;
};

/// The thrown errors that the `catch` clauses of one `do`-`catch` statement take.
///
struct ThrownErrorsThatDoCatchTakes
{
    /// The types of the thrown errors that the clauses with a parameter take.
    ///
    List<const Value*> types;

    /// Does a clause take the thrown errors of every type? A clause without a
    /// parameter does. So does a clause that a diagnostic has reported, for the form
    /// of its parameters or for the type of its parameter, so that a thrown error
    /// that the clause was meant to take gets no report of its own.
    ///
    bool takesEveryType = false;
};

/// What gives rise to a thrown error in the code of a body: a `throw`, or a `try`
/// whose call throws.
///
enum class OriginOfThrownError : uint8_t
{
    Throw,
    Try,
};

/// A body context: what the checker knows about the code that it is checking, which is
/// the body of a callable or the initial value of a variable.
///
struct BodyContext
{
    /// The leaf content of the callable, or null for an initial value.
    ///
    const DeclContent* callable = nullptr;

    /// The type of the value that a `return` statement of the code returns, or null
    /// for an initial value.
    ///
    const Value* resultType = nullptr;

    /// The error type of the callable, which is the type of the errors that the
    /// callable throws, or null when the callable does not throw, and for an initial
    /// value.
    ///
    const Value* errorType = nullptr;

    /// The type of the instance that `this` denotes in the code, or null when the code
    /// has no instance.
    ///
    const Value* typeOfThis = nullptr;

    /// The accesses that `this` allows in the code.
    ///
    AccessSet accessesOfThis = 0;

    /// The jump targets: the loops, the `switch` statements and the statements with
    /// labels around the statement that the checker is checking, from the outermost.
    /// A loop or a `switch` statement with labels has a target for each label, and no
    /// other.
    ///
    List<JumpTarget> jumpTargetsAround;

    /// The innermost `defer` statement around the statement that the checker is
    /// checking.
    ///
    InnermostDefer innermostDefer;

    /// For each `do`-`catch` statement whose `do` statement holds the statement that
    /// the checker is checking, from the outermost, the thrown errors that the `catch`
    /// clauses of that statement take.
    ///
    List<ThrownErrorsThatDoCatchTakes> doCatchesAround;

    /// The local variables that the checker has met in the code so far.
    ///
    Dictionary<const DeclBinding*, LocalInfo> locals;
};

/// A *candidate* of a call: a function that the call can choose, as the callee term of
/// the call names it.
///
/// A term leaves a generic function *partially specialized* when it states a generic
/// argument for fewer declared parameters than the function has: for none of them, as a
/// name alone does, or for the first of them, as `f<Int>` does for `func f<T, U>(a: T,
/// b: U)`. A call whose callee is the term infers the generic arguments of the other
/// declared parameters from its arguments.
///
struct CandidateOfCall
{
    /// The reference to the function with the generic arguments that the callee term
    /// gives it. For a function that the callee term leaves partially specialized, it
    /// is the reference to the generic declaration of the function, whose content
    /// `getContentOfPath` gives as a generic content.
    ///
    const Value* reference = nullptr;

    /// The generic arguments that the callee term states for the first declared
    /// parameters of a function that it leaves partially specialized, in the order of
    /// those parameters. The value of an argument depends on the classifier of the
    /// parameter that takes it, so each function has values of its own. The list is
    /// empty for a partially specialized function for which the callee term states
    /// none, and for any other function.
    ///
    List<const Value*> statedGenericArguments;
};

/// Make the candidate of a call for `reference`, the reference to a function for which
/// the callee term states no generic arguments beside those that the reference holds.
///
inline CandidateOfCall makeCandidateWithoutStatedGenericArguments(const Value* reference)
{
    CandidateOfCall candidate;
    candidate.reference = reference;
    return candidate;
}

/// The instance that the callee term of a call gives the call: the base of a member
/// term, or the instance of the body for a name alone.
///
/// A function that is called on an instance reads the instance, or changes it where it
/// is when the function states `[mutating]`, and only the callee that the call chooses
/// says which. The instance therefore stays what the callee term gives, a place with
/// its accesses or a value, until `Checker::buildCall` passes it to that callee.
///
struct InstanceOfCall
{
    /// The expression that denotes the place of the instance, or that computes the
    /// instance when the callee term gives a value: `expr->isPlace` tells which of the
    /// two it is. Null when the callee term gives no instance.
    ///
    BodyNode* expr = nullptr;
};

/// A candidate of a call that is applicable to the arguments of the call, with its
/// callee.
///
/// The two differ for a generic function that the callee term leaves partially
/// specialized, and each has a use of its own. The call is built with the callee, which
/// holds the inferred generic arguments. Two applicable candidates are compared for
/// which is better by their fields `candidate`, and not by their callees, because the
/// parameters of the callee of `f<T>(a: T)` no longer show that the function takes an
/// argument of any type.
///
struct ApplicableCandidate
{
    CandidateOfCall candidate;

    /// The callee of the candidate, which is the reference that the call calls when it
    /// chooses the candidate: the reference of the candidate itself, or, for a function
    /// that the callee term leaves partially specialized, the function at the generic
    /// arguments that the callee term states and that the checker infers.
    ///
    const Value* callee = nullptr;

    /// Does `callee` hold a generic argument that only the default types of the
    /// arguments of the call decide, as the callee of `f<T>(a: T)` does for the
    /// argument `1`? The type that is expected of the call can give such a candidate
    /// another callee.
    ///
    bool hasGenericArgumentFromDefaultTypes = false;
};

/// A prepared term: what the checker makes of a term before it knows which classifier,
/// if any, is expected of the term where it stands. `checker.md` describes the kinds.
///
/// Each kind uses some of the members, which the comment on the kind names, and leaves
/// the others at their defaults.
///
struct PreparedTerm
{
    enum class Kind : uint8_t
    {
        /// Preparing the term has settled it: `expr` is its checked term, which says
        /// everything about the term. A proper value, which an error term is and which
        /// can denote a place, and a term that denotes a type, an interface, a module
        /// or a generic declaration are each of this kind.
        ///
        Checked,

        /// The term names the functions of `candidates`, which have the name `name`,
        /// and only a call can choose among them. `instance` is the instance that the
        /// term gives such a call, when it gives one.
        ///
        OverloadSet,

        /// The term is a numeric literal whose type depends on the type that is
        /// expected of it, and no literal with a suffix that states its type.
        /// `defaultType` is the type that the literal has when no type is expected of
        /// it, and `value` holds the number that the literal states, as a constant of
        /// that type.
        ///
        Literal,

        /// The term is a tuple of the terms of `elements`, each of which is prepared
        /// and not finished. What the tuple denotes depends on what is expected of it:
        /// a proper value whose elements are proper values, or, where a type is
        /// expected, the tuple type whose element types the elements denote.
        ///
        Tuple,

        /// The term is a call with the arguments `arguments` that has not chosen its
        /// callee yet, because the type that is expected of the call can still decide
        /// it. `applicableCandidates` holds the applicable functions with the name
        /// `name` that are left once the checker has dropped each that another is
        /// better than: several of them, or one whose callee holds a generic argument
        /// that only the default types of the arguments decide. `instance` is the
        /// instance of the call, when the call has one. Without an expected type, the
        /// call calls `calleeWithoutExpectedType`. `tryTerm` is the `try` term whose
        /// operand the call is, when the call is the operand of one.
        ///
        PendingCall,
    };

    Kind kind = Kind::Checked;

    /// The term of the syntax tree that this prepared term was made from. A prepared
    /// term that stands for no term of the source text holds the syntax of the call
    /// whose argument it is.
    ///
    const CSTTerm* syntax = nullptr;

    /// The number that a term of the kind `Literal` states, as a constant of the
    /// default type of the term. The number of a floating-point literal need not be a
    /// value of that type: `Checker::createExprOfLiteral` makes the constant that the
    /// literal is at the type that it takes.
    ///
    const Value* value = nullptr;

    /// The checked term of a term of the kind `Checked`, which is never null for a term
    /// of that kind. A `PreparedTerm` that no function has filled in yet has the kind
    /// and no checked term, and is no prepared term.
    ///
    BodyNode* expr = nullptr;

    /// The default type of a term of the kind `Literal`, which is the type of `value`.
    ///
    const Value* defaultType = nullptr;

    /// The name of the functions of an overload set or of a pending call, for a
    /// message: the name that the source text writes, or the name of the nominal type
    /// whose constructors the functions are.
    ///
    UnownedStringSlice name;

    /// The functions among which a term of the kind `OverloadSet` still has to choose:
    /// the functions that the term names, each as a candidate of a call whose callee
    /// the term is.
    ///
    List<CandidateOfCall> candidates;

    /// The candidates among which a term of the kind `PendingCall` still has to choose:
    /// the applicable candidates that no other applicable candidate is better than. The
    /// callee of each is the reference to the function at the generic arguments at
    /// which the call calls it when no type is expected of the call.
    ///
    List<ApplicableCandidate> applicableCandidates;

    /// The arguments of a term of the kind `PendingCall`, each of which is prepared and
    /// not finished.
    ///
    List<PreparedTerm> arguments;

    /// The elements of a term of the kind `Tuple`, in their order.
    ///
    List<PreparedTerm> elements;

    /// For a term of the kind `PendingCall`, the index of the call among the pending
    /// calls that its run has made, at which `AnalysisRun::keptChecksOfPendingCalls`
    /// holds the kept checks of the call.
    ///
    Index indexOfPendingCall = -1;

    /// For a term of the kind `OverloadSet` or `PendingCall`, the instance on which a
    /// function of the term is called when the function takes one: the base of a member
    /// term, or `this` for a name alone in a body that has an instance. It gives no
    /// instance when the term gives none.
    ///
    InstanceOfCall instance;

    /// For a term of the kind `PendingCall`, the callee that the call calls when no
    /// type is expected of it: the callee of its only candidate, or, among several
    /// candidates, the callee of the one whose parameters have the default types of the
    /// arguments. Null when, among several candidates, no candidate or more than one
    /// has them.
    ///
    const Value* calleeWithoutExpectedType = nullptr;

    /// For a term of the kind `PendingCall`, the `try` term whose operand the call is,
    /// or null when the call is the operand of no `try` term.
    ///
    const CSTTryTerm* tryTerm = nullptr;
};

/// Is `checkedTerm` an *error term*: a checked term whose classifier is the error
/// value? Such a term stands for a term with a mistake that a diagnostic has reported.
///
inline bool isErrorTerm(const BodyNode* checkedTerm)
{
    return isErrorValue(checkedTerm->classifier);
}

/// Is `checkedTerm` a *proper value*: a checked term whose classifier is a proper type?
///
/// A term that denotes a type, an interface, a module or a generic declaration is no
/// proper value: its classifier is a kind, the type of modules, or the classifier of a
/// generic declaration. An error term is a proper value, because the error value stands
/// in for a proper type. A term that denotes a place is a proper value as well: its
/// classifier is the type of the value that the place holds, and the checker reads the
/// place where the code uses that value.
///
inline bool isProperValue(const BodyNode* checkedTerm)
{
    return ProperType::contains(checkedTerm->classifier);
}

/// Has preparing `prepared` settled it as an error term?
///
inline bool isErrorTerm(const PreparedTerm& prepared)
{
    // A term of any other kind has no checked term yet.
    //
    if (prepared.kind != PreparedTerm::Kind::Checked)
        return false;
    SLANG_ASSERT(prepared.expr);
    return isErrorTerm(prepared.expr);
}

/// Has preparing `prepared` settled it as a proper value?
///
inline bool isProperValue(const PreparedTerm& prepared)
{
    // A term of any other kind has no checked term yet.
    //
    if (prepared.kind != PreparedTerm::Kind::Checked)
        return false;
    SLANG_ASSERT(prepared.expr);
    return isProperValue(prepared.expr);
}

/// An *implicit conversion* is a way in which the language lets a value of one
/// classifier stand where a value of another classifier is expected, without a term
/// that asks for it. An `ImplicitConversion` says whether there is one from a
/// classifier to another, and which it is, so that `Checker::applyImplicitConversion`
/// can carry it out.
///
struct ImplicitConversion
{
    enum class Kind : uint8_t
    {
        /// The language has no implicit conversion from the one classifier to the
        /// other.
        ///
        None,

        /// The two classifiers differ, and one of them has an error, which a diagnostic
        /// has reported, so we cannot tell whether the code means a conversion. Two
        /// classifiers that are the same give `Identity` whether or not they have an
        /// error: a value stands where its own classifier is expected.
        ///
        BlockedByError,

        /// The two classifiers are the same, and the converted value is the value
        /// itself.
        ///
        Identity,

        /// The value is a parameter group, and the converted value is its element. An
        /// element that is a parameter group in turn can give its own element, and
        /// `parameterGroupCount` says how many parameter groups the conversion goes
        /// into. The element that it reaches has the expected classifier.
        ///
        ElementOfParameterGroup,
    };

    Kind kind = Kind::None;

    /// For the kind `ElementOfParameterGroup`, the number of parameter groups, each the
    /// element of the one before it, that the conversion goes into. The number is zero
    /// for any other kind.
    ///
    Index parameterGroupCount = 0;
};

/// Does `conversion` say that there is an implicit conversion, which
/// `Checker::applyImplicitConversion` can carry out?
///
inline bool doesImplicitConversionExist(const ImplicitConversion& conversion)
{
    switch (conversion.kind)
    {
    case ImplicitConversion::Kind::None:
    case ImplicitConversion::Kind::BlockedByError:
        return false;

    case ImplicitConversion::Kind::Identity:
    case ImplicitConversion::Kind::ElementOfParameterGroup:
        return true;
    }
    SLANG_UNREACHABLE("a conversion has no kind");
}

/// A part of an argument of a call, with the part of the declared type of the parameter
/// that takes it.
///
/// The *parts of an argument* are what the inference of generic arguments matches with
/// declared types, one by one:
///
/// - An argument that is a tuple, and whose parameter has a tuple type with as many
///   elements as the tuple, has the parts of its elements as its parts. The declared
///   type that takes an element is the element type at the position of the element.
///   Such a tuple is no part itself.
/// - Any other argument, and any other element of a tuple that the first rule takes
///   apart, is one part.
///
/// The inference looks at the parts of an argument, because an element of a tuple can
/// wait for a type as a whole argument can.
///
struct PartOfArgument
{
    /// The part of the argument.
    ///
    const PreparedTerm* term = nullptr;

    /// The declared type that takes the part: the declared type of the parameter of the
    /// argument, or the element type that stands in the place of the part in it.
    ///
    const Value* declaredType = nullptr;

    /// The passing mode with which the part is passed: the mode of the parameter for a
    /// whole argument, and `in` for an element of a tuple.
    ///
    PassingMode passingMode = PassingMode::In;

    /// The name of the parameter of the argument, with which a report names the
    /// parameter.
    ///
    UnownedStringSlice nameOfParam;
};

/// How a number of generic arguments compares with the generic parameters of a generic
/// declaration.
///
enum class FitOfGenericArgumentCount : uint8_t
{
    /// The declaration takes that number of arguments, and no parameter is left to a
    /// default value that the checker would have to pass.
    ///
    Fits,

    /// The declaration takes that number of arguments by the default value of each
    /// parameter that the arguments leave without an argument. The checker does not
    /// pass a default value yet.
    ///
    LeavesParameterToDefaultValue,

    /// The declaration takes no such number of arguments.
    ///
    WrongCount,
};

/// Get how `argumentCount` generic arguments compare with the generic parameters of
/// the declaration of `generic`, which must be a generic declaration.
///
FitOfGenericArgumentCount getFitOfGenericArgumentCount(
    const DeclBinding* generic,
    Index argumentCount);

/// What keeps the checker from taking generic arguments for a generic declaration,
/// whatever the arguments are.
///
enum class ObstacleToGenericArguments : uint8_t
{
    /// Nothing does: each declared parameter of the declaration is a type parameter
    /// or a value parameter, and each `where` clause of the declaration states a
    /// conformance proposition. The checker takes a type as the argument of each
    /// type parameter and a compile-time value as the argument of each value
    /// parameter, when each constraint of the declaration holds for those arguments.
    ///
    None,

    /// The declaration has a pack parameter, whose arguments the checker cannot
    /// evaluate yet.
    ///
    HasPackParameter,

    /// The declaration states a `where` clause whose proposition is no conformance
    /// proposition, which the checker does not read yet.
    ///
    HasWhereClauseWithoutWitnessParam,
};

/// Get what keeps the checker from taking generic arguments for the declaration of
/// `generic`, which must be a generic declaration.
///
ObstacleToGenericArguments getObstacleToGenericArgumentsFor(const DeclBinding* generic);

/// Does `parameter`, the node of a generic parameter, state a default value?
///
bool doesGenericParameterStateDefaultValue(const CSTNode* parameter);

/// Get the type term of the type ascription `clause`, or null when there is none.
///
/// There is none in two cases. `clause` is null for a declaration that may leave the
/// clause out, and does. `clause` is a missing node, which the parser has created and
/// reported, for a declaration that must have the clause, and lacks it.
///
const CSTTerm* getTypeTermOrNull(const CSTTypeAscriptionClause* clause);

///
/// Every declared parameter of a generic declaration that is no pack parameter has a
/// *classifier*, which says what a generic argument for the parameter has to be. The
/// classifier of a type parameter is the kind of proper types, and the classifier of a
/// value parameter is the type that the parameter states. A declared parameter
/// *accepts* a generic argument that meets two conditions:
///
/// - The argument *checks against* the classifier of the parameter, as
///   `Checker::checkTerm` checks any term against a classifier: against a kind, the
///   argument denotes a type of that kind, and against a type, it is an expression of
///   that type.
/// - The value of the checked argument is *known at link time*: no part of it reads
///   something that the program computes later, such as a variable of a function or a
///   global variable. The checker reads no rate of a function yet, so it takes the
///   result of a call to be known when the arguments of the call are, whatever the body
///   of the callee reads.
///
/// The value of an argument that a parameter accepts is what `Checker::evaluateExpr`
/// gives for the checked argument. For an argument of a type parameter, it is a type.
/// For an argument of a value parameter, it is a *compile-time value*: a constant, a
/// reference to an enum case, a reference to a generic value parameter, or a stuck
/// call, whose arguments are compile-time values.
///

/// A generic argument of a term: its prepared term, and the result of the check of the
/// argument against each classifier that a declared parameter has expected of it.
///
/// Several declarations can take the generic arguments of one term, as the functions of
/// an overload set can, and the classifier of the parameter that takes an argument says
/// what the argument is. The checker therefore prepares an argument once, and judges it
/// against the classifier of a declared parameter once for each declaration. It checks
/// the argument against a classifier, in a universe, the first time that a declared
/// parameter with that classifier takes it. A later judgment against the same
/// classifier uses the result of that check.
///
struct PreparedGenericArgument
{
    PreparedTerm term;

    /// The result of the check of the argument against one classifier.
    ///
    struct CheckAgainstClassifier
    {
        const Value* classifier = nullptr;

        /// The checked term of the argument against `classifier`, or null when the
        /// argument does not check against it.
        ///
        BodyNode* checkedTerm = nullptr;

        /// What the check has reported, for an argument that does not check against
        /// `classifier`: the contents of the universe of the check. The contents hold
        /// nothing for an argument that checks, and once
        /// `Checker::reportGenericArgumentWithoutValue` has committed them.
        ///
        UniverseContents reports;
    };

    /// The checks of the argument that the checker has made so far, each against
    /// another classifier.
    ///
    List<CheckAgainstClassifier> checks;
};

/// Does `result`, the result of a request for a fact of `Initializer` or of `Body`,
/// stand for a fact that is being computed, which is then a fact that depends on
/// itself?
///
/// The fact of either analysis is a body node or nothing, so a result of theirs has a
/// value only when `Checker::requireFact` gives the error value for a fact in progress.
///
inline bool isResultOfNodeFactInProgress(const AnalysisResult& result)
{
    return result.value != nullptr;
}

/// A rate by which a position of a program can require the value of a term to be known,
/// as the position of a generic argument requires the rate `Link`.
///
/// The rates are in the order of time: a value that is known at the rate `Compile` is
/// known at the rate `Link` as well. They are the two earliest of the rates that
/// `slang-remastered-decl-defs.lua` lists for the rate modifiers of the language. The
/// later rates are those at which the program computes a value while it runs, and no
/// position requires a value by one of them.
///
/// A value that is known at a rate can name a generic parameter of a declaration around
/// the term. Such a value stands for what it is at each argument of that parameter, and
/// a substitution gives it that argument later.
///
/// No position that the checker handles so far requires the rate `Compile`.
///
enum class Rate : uint8_t
{
    /// The value is known when the compiler checks the module that states the term.
    ///
    Compile,

    /// The value is known when the modules of the program are linked.
    ///
    Link,
};

/// What `Checker::evaluateExpr` finds for a checked term.
///
struct EvaluationOfExpr
{
    enum class Kind : uint8_t
    {
        /// The expression has the value `value` at the rate that the evaluation was
        /// asked for.
        ///
        Evaluated,

        /// The expression reads something whose value is known only after the rate that
        /// the evaluation was asked for.
        ///
        IsKnownTooLate,

        /// The expression has no value, because it divides by a constant that is zero.
        ///
        DividesByZero,

        /// The checker cannot evaluate the expression yet. `unsupportedConstruct` names
        /// what it does not handle.
        ///
        NotSupported,

        /// The expression has an error, or what it names has one, which a diagnostic
        /// has reported.
        ///
        BlockedByError,
    };

    Kind kind = Kind::BlockedByError;

    /// The value of the expression, in an evaluation of the kind `Evaluated`.
    ///
    const Value* value = nullptr;

    /// What the checker does not handle yet, in an evaluation of the kind
    /// `NotSupported`: a phrase for the diagnostic that reports it.
    ///
    const char* unsupportedConstruct = nullptr;
};

/// What one evaluation by `Checker::evaluateExpr` has found so far for the initial
/// values of compile-time constants: the evaluation of the initial value of each
/// constant, by the binding of the constant.
///
typedef Dictionary<const DeclBinding*, EvaluationOfExpr> EvaluationsOfInitialValues;

/// What `Checker::judgeGenericArgument` finds for one generic argument and the declared
/// parameter that takes it.
///
struct JudgmentOfGenericArgument
{
    enum class Kind : uint8_t
    {
        /// The argument checks against the classifier of the parameter, and `value` is
        /// the value of the argument.
        ///
        HasValue,

        /// The argument does not check against the classifier: it is a term of another
        /// classifier, or one that waits for something that a generic argument does not
        /// give it, as a name of several functions waits for a call.
        ///
        DoesNotCheck,

        /// The argument checks against the classifier, and its value is not known at
        /// link time.
        ///
        IsKnownTooLate,

        /// The argument checks against the classifier, and it has no value, because it
        /// divides by a constant that is zero.
        ///
        DividesByZero,

        /// The argument checks against the classifier, and the checker cannot evaluate
        /// it yet. `unsupportedConstruct` names what it does not handle.
        ///
        NotSupported,

        /// The checker cannot tell whether the argument checks against the classifier,
        /// because the argument or the classifier has an error, which a diagnostic has
        /// reported.
        ///
        BlockedByError,
    };

    Kind kind = Kind::BlockedByError;

    /// The value of the argument, in a judgment of the kind `HasValue`.
    ///
    const Value* value = nullptr;

    /// What the checker does not handle yet, in a judgment of the kind `NotSupported`:
    /// a phrase for the diagnostic that reports it.
    ///
    const char* unsupportedConstruct = nullptr;
};

/// Does `judgment` say that the parameter does not accept the argument: that the
/// argument does not check against the classifier of the parameter, or that its value
/// is not known at link time? It does not say so of an argument that has a value, of
/// one that the parameter accepts and that has no value, or of one that the checker
/// cannot judge or does not support.
///
bool isJudgmentThatParamDoesNotAcceptArgument(const JudgmentOfGenericArgument& judgment);

/// What `Checker::judgeGenericArguments` finds for the generic arguments of a term and
/// one generic declaration.
///
struct JudgmentOfGenericArguments
{
    /// The index of the first argument whose judgment is not of the kind `HasValue`, or
    /// -1 when the judgment of each argument is of that kind.
    ///
    Index indexOfFirstWithoutValue = -1;

    /// The judgment of that argument. No argument has such a judgment when
    /// `indexOfFirstWithoutValue` is -1, which is the test for that case. The field is
    /// then of the kind `HasValue`, so that code which reads the field alone does not
    /// take an error to block the arguments.
    ///
    JudgmentOfGenericArgument judgmentOfFirstWithoutValue;

    /// The value of each argument, in the order of the arguments, when each argument
    /// has one. The list is empty otherwise.
    ///
    List<const Value*> values;
};

/// What the checker finds when it infers the generic arguments of a generic function
/// from the arguments of a call.
///
enum class OutcomeOfInference : uint8_t
{
    /// The arguments of the call give each declared parameter of the function a
    /// generic argument.
    ///
    Inferred,

    /// No generic arguments that the arguments of the call imply for the declared
    /// parameters make the function applicable to the call, for one of the following
    /// reasons:
    ///
    /// - An argument has a type that the type of its parameter cannot be.
    /// - Two arguments ask one declared parameter to be two types, or two
    ///   compile-time values.
    /// - No argument gives a declared parameter a generic argument.
    /// - An argument is no proper value: it is a name of functions, or it denotes a
    ///   type, an interface, a module or a generic declaration.
    ///
    NotApplicable,

    /// An argument of the call, or the type of a parameter of the function, has an
    /// error that a diagnostic has reported, and the rest of the call leaves a
    /// declared parameter without a generic argument.
    ///
    BlockedByError,

    /// The checker infers no generic arguments for the function. The checker would
    /// not take stated generic arguments for the function either, because the
    /// function has a pack parameter or states a `where` clause whose proposition is
    /// no conformance proposition.
    ///
    FunctionBeyondInference,

    /// The arguments leave a declared parameter without a generic argument, and each
    /// such parameter states a default value, which the checker does not pass yet.
    ///
    NeedsDefaultValue,
};

/// The witnesses that the checker has gathered for one type, which
/// `slang-remastered-conformances.cpp` defines: the abstract witnesses of a type, or
/// the stated conformances of a nominal type and its implied witnesses.
///
struct GatheredWitnesses;

/// What a search among the abstract witnesses of a type looks for, which
/// `slang-remastered-conformances.cpp` defines.
///
struct WitnessSearch;

/// The result of `Checker::findMembersThroughWitnesses`: the members of one name that
/// a type has through a witness that it conforms to an interface.
///
struct MembersThroughWitness
{
    enum class Kind
    {
        /// The type has no witness whose interface requires a member of the name.
        ///
        None,

        /// The interface of `witness` requires `members`. No other witness of the
        /// type gives a member of the name, where a witness whose proposition has an
        /// error, or is being computed, gives none.
        ///
        Found,

        /// The interfaces of two witnesses of the type each require a member of the
        /// name. The checker does not gather members through more than one witness
        /// yet.
        ///
        RequiredThroughTwoWitnesses,

        /// No witness gives a member of the name, and a diagnostic has reported a
        /// witness of the type that could be the one that gives it: a witness whose
        /// proposition has an error, or one whose proposition is being computed and
        /// therefore depends on itself.
        ///
        BlockedByError,
    };

    Kind kind = Kind::None;

    /// The witness through which the type has `members`, when `kind` is `Found`.
    ///
    const Value* witness = nullptr;

    /// The requirements with the name, when `kind` is `Found`.
    ///
    ConstArrayView<const DeclBinding*> members;
};

/// The result of `Checker::lookUpNameFromCode`: what the lookup of a name finds from
/// code, with the extended type through which the code reaches some of it.
///
struct LookupFromCode
{
    /// What the lookup found.
    ///
    LookupResult result;

    /// The type that the innermost extension around the code extends, as the code of
    /// that extension sees it. It is the error value when a diagnostic has reported
    /// that type, and null when no extension lies around the code.
    ///
    /// The code reaches an item of `result` that is a member of the extended type
    /// through this type. No item is such a member when this value is null or the error
    /// value.
    ///
    const Value* extendedType = nullptr;
};


/// A conformance of a nominal type that the facts of `Satisfaction` are about: a stated
/// conformance of the nominal type, or an implied conformance.
///
struct ConformanceOfNominalType
{
    /// The witness of the conformance, in terms of the generic parameters that the
    /// stating declaration can name: the reference from inside the stating declaration
    /// to a stated conformance of the nominal type, or the implied witness of an
    /// implied conformance, whose root is such a reference.
    /// `getConformanceKeyOfWitness` gives the part of the key of a fact of
    /// `Satisfaction` that names the conformance.
    ///
    const Value* witness = nullptr;

    /// The proposition of the witness, a conformance proposition: the fact of
    /// `ConformanceTarget` about a stated conformance of the nominal type, and what
    /// `getPropositionOfWitness` gives for the implied witness of an implied
    /// conformance.
    ///
    const Value* proposition = nullptr;
};

/// The result of `Checker::findMembersWithName`: the members with one name that a
/// module or a type has, and what a reference to one of them goes through.
///
struct MembersWithName
{
    /// The members with the name. Empty when a diagnostic has reported why the name
    /// finds no member.
    ///
    ConstArrayView<const DeclBinding*> members;

    /// The witness through which the type has `members`, which are then requirements
    /// of the interface of the witness. Null when `members` are declarations in the
    /// member scope of the module or of the type.
    ///
    const Value* witness = nullptr;

    /// What stands in the place of the container in a reference to one of `members`:
    /// `witness` when it is not null, and the module or the type otherwise.
    ///
    const Value* container = nullptr;
};

/// The conforming type of the proposition of a `where` clause, for a clause whose
/// proposition is being computed.
///
struct ConformingTypeOfWhereClause
{
    /// The binding of the witness parameter of the clause.
    ///
    const DeclBinding* witnessParam = nullptr;

    /// The type that the subject of the clause names.
    ///
    const Value* conformingType = nullptr;
};

/// A constraint of a generic declaration that does not hold for the generic arguments
/// that a term or a call gives the declared parameters of the declaration.
///
struct UnmetConstraint
{
    /// The binding of the witness parameter of the constraint.
    ///
    const DeclBinding* witnessParam = nullptr;

    /// The proposition of the constraint at those generic arguments, for which the
    /// checker finds no witness.
    ///
    const Value* proposition = nullptr;
};

/// What the checker finds when it looks for the witnesses that a generic declaration
/// takes at given generic arguments for its declared parameters.
///
struct SpecializationOfGeneric
{
    enum class Kind : uint8_t
    {
        /// Each constraint of the declaration holds for the generic arguments, and
        /// `reference` states a witness for each.
        ///
        Specialized,

        /// The constraint `unmetConstraint` does not hold for the generic arguments.
        ///
        LacksWitness,

        /// A diagnostic has reported an error that keeps the checker from telling
        /// whether a constraint holds. The error is in a constraint of the
        /// declaration, or in what could state that a type conforms as a constraint
        /// asks, which the documentation of `Checker::findWitness` lists.
        ///
        BlockedByError,

        /// The checker finds no witness for a constraint, and cannot tell whether the
        /// constraint holds, because a statement that the checker does not read yet
        /// could say that it does. `unsupportedConstruct` names that statement.
        ///
        NotSupported,
    };

    Kind kind = Kind::BlockedByError;

    /// The reference to what the declaration wraps at the generic arguments and at
    /// the witnesses, for a specialization of the kind `Specialized`, and null for
    /// any other.
    ///
    const Value* reference = nullptr;

    /// The first constraint, in the order in which the checker looks for the
    /// witnesses, that does not hold, for a specialization of the kind
    /// `LacksWitness`.
    ///
    UnmetConstraint unmetConstraint;

    /// The noun phrase with which a report names what the checker does not support
    /// yet, for a specialization of the kind `NotSupported`, and null for any other.
    ///
    const char* unsupportedConstruct = nullptr;
};

/// A parameter of the callee of a call, as the call passes an argument to it.
///
struct ParamOfCallee
{
    /// The type of the parameter, as the function type of the callee states it. Code
    /// that asks whether an argument could be passed to a parameter of some type states
    /// that supposed type here.
    ///
    const Value* type = nullptr;

    /// The passing mode of the parameter.
    ///
    PassingMode passingMode = PassingMode::In;

    /// The name of the parameter, with which a report names the parameter.
    ///
    UnownedStringSlice name;
};

/// Get the parameter at `index` among the parameters that `function`, the function of a
/// callee, declares. `params` must be the declared parameters of the function type of
/// the callee, as `getDeclaredParamsOfFuncType` gives them.
///
ParamOfCallee getParamOfCallee(
    const DeclBinding* function,
    ConstArrayView<const Value*> params,
    Index index);

/// A step in which the checker judges whether a candidate of a call is applicable. The
/// enumerators are in the order of the steps.
///
/// A candidate that is not applicable fails at one step, and a candidate that fails at
/// a later step is closer to being applicable than one that fails at an earlier step.
///
/// No step is one that only a generic candidate can fail at, or only a candidate that
/// is not generic, so a candidate of neither kind is closer for being of its kind. The
/// types of the arguments rule a generic candidate out where they give it no generic
/// arguments, and any other candidate where an argument has a type that its parameter
/// does not take, and both fail at the same step.
///
enum class StepOfJudgingCandidate : uint8_t
{
    /// The call has a number of arguments that the candidate takes.
    ///
    ArgumentCount,

    /// The arguments of the call have types that the candidate takes: the candidate has
    /// a generic argument for each of its generic parameters, each of its constraints
    /// holds for those generic arguments, and each argument has a type that the
    /// parameter that takes it takes.
    ///
    ArgumentTypes,

    /// Each argument that a parameter takes as a place denotes a place that allows what
    /// the candidate does to it.
    ///
    ArgumentPlaces,
};

/// What the checker finds when it judges whether one candidate of a call is applicable
/// to the arguments of the call.
///
struct JudgmentOfCandidate
{
    enum class Kind : uint8_t
    {
        /// The candidate is applicable, and `callee` is its callee.
        ///
        Applicable,

        /// The candidate is not applicable: the call has a mistake when it is read as a
        /// call of the candidate. The candidate fails at `failedStep`, and
        /// `reportsOfCall` holds the report of each such mistake.
        ///
        NotApplicable,

        /// The checker cannot tell whether the candidate is applicable, because of an
        /// error that a diagnostic has reported: in an argument of the call, in the
        /// type of a parameter of the candidate, or where it keeps the checker from
        /// telling whether a constraint of the candidate holds.
        ///
        BlockedByError,

        /// The checker cannot tell whether the candidate is applicable, because it
        /// lacks what `unsupportedConstruct` names: an inference of the generic
        /// arguments of the candidate, or the reading of a statement that could say
        /// that a constraint of the candidate holds.
        ///
        NotSupported,
    };

    Kind kind = Kind::NotApplicable;

    /// The callee of the candidate, for a judgment of the kind `Applicable`, and null
    /// for any other.
    ///
    const Value* callee = nullptr;

    /// Does `callee` hold a generic argument that only the default types of the
    /// arguments of the call decide, for a judgment of the kind `Applicable`? The field
    /// means nothing for a judgment of any other kind.
    ///
    bool hasGenericArgumentFromDefaultTypes = false;

    /// The noun phrase with which a report names what the checker does not support
    /// yet, for a judgment of the kind `NotSupported`, and null for any other.
    ///
    const char* unsupportedConstruct = nullptr;

    /// The step at which the candidate fails, for a judgment of the kind
    /// `NotApplicable`. The field means nothing for a judgment of any other kind.
    ///
    StepOfJudgingCandidate failedStep = StepOfJudgingCandidate::ArgumentCount;

    /// What the call reports when it is checked as a call of the candidate alone, for a
    /// judgment of the kind `NotApplicable`: the contents of the universe in which the
    /// checker judged the candidate. The contents hold nothing for a judgment of any
    /// other kind.
    ///
    UniverseContents reportsOfCall;
};

/// The candidates of a call that are closest to being applicable, among those that are
/// not applicable: the candidates that fail at the latest step at which any candidate
/// of the call fails.
///
struct ClosestInapplicableCandidates
{
    /// The number of those candidates, which is 0 while the checker has judged no
    /// candidate of the call to be not applicable.
    ///
    Index count = 0;

    /// The step at which those candidates fail. The field means nothing while `count`
    /// is 0.
    ///
    StepOfJudgingCandidate failedStep = StepOfJudgingCandidate::ArgumentCount;

    /// What the call reports when it is checked as a call of the first of those
    /// candidates alone.
    ///
    UniverseContents reportsOfCallOfFirst;
};

/// What has kept the checker from telling which of two applicable candidates of a
/// call is better, when something has.
///
struct ObstacleToComparison
{
    /// Has an error that a diagnostic has reported kept the checker from comparing
    /// two candidates?
    ///
    bool isBlockedByError = false;

    /// The noun phrase with which a report names what the checker lacks in order to
    /// compare two candidates, or null when it has lacked nothing.
    ///
    const char* unsupportedConstruct = nullptr;
};

/// The time for which a loop or a `switch` statement is a jump target. An object of
/// this class makes the statement a jump target for the statements that the checker
/// checks while the object exists.
///
class JumpTargetScope
{
public:
    /// Make `loopOrSwitch`, the node of a loop or of a `Switch`, a jump target of
    /// `body`.
    ///
    /// The syntax node of `loopOrSwitch` must be the statement of the loop or the
    /// `switch` statement, which is the statement that a label of it stands on.
    ///
    JumpTargetScope(BodyContext& body, BodyNode* loopOrSwitch);

    /// End the time for which the statement is a jump target.
    ///
    ~JumpTargetScope();

    JumpTargetScope(const JumpTargetScope&) = delete;
    JumpTargetScope& operator=(const JumpTargetScope&) = delete;

private:
    BodyContext& m_body;

    /// Did the constructor add a jump target to `m_body`, which the destructor
    /// removes?
    ///
    bool m_didAddTarget = false;
};

/// An extension application that is in progress.
///
struct ExtensionApplicationInProgress
{
    /// The extension application.
    ///
    ExtensionApplication application;

    /// The run that the checker was in when the application began.
    ///
    AnalysisRun* run = nullptr;

    /// The value that the field `requiredCountOfApplicationsInProgress` of the answer
    /// of the application has so far, while the checker is finding that answer.
    ///
    Index requiredCountOfApplicationsInProgress = 0;

    /// The value that the field `dependsOnOtherComputationInProgress` of the answer of
    /// the application has so far, while the checker is finding that answer.
    ///
    bool dependsOnOtherComputationInProgress = false;
};

/// The answer of an extension application.
///
struct AnswerOfExtensionApplication
{
    /// The extension application that the answer is of.
    ///
    ExtensionApplication application;

    /// The reference to the extension at the generic arguments, and at the witnesses of
    /// its constraints, at which the extension applies to the type. Null when the
    /// extension does not apply, and when the checker cannot tell whether it does.
    ///
    const Value* reference = nullptr;

    /// Has a diagnostic reported what keeps the checker from telling whether the
    /// extension applies?
    ///
    bool isBlockedByError = false;

    /// The number of extension applications that have to be in progress for the answer
    /// to hold, counted from the first of those that were in progress when the checker
    /// found the answer. A search passed over the last of them while the checker found
    /// the answer, so the answer can be another one once that application has ended
    /// with an answer other than that its extension does not apply. Zero for an answer
    /// that depends on no application in progress.
    ///
    Index requiredCountOfApplicationsInProgress = 0;

    /// Does the answer depend on a computation that is no extension application and
    /// that was in progress when the checker found the answer? A search passed over
    /// something because of that computation, so the answer holds only while the
    /// computation is in progress. Nothing tells the checker when that computation
    /// ends, so the checker does not keep such an answer.
    ///
    bool dependsOnOtherComputationInProgress = false;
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

    /// The body context of the code that the syntax is part of, or null for syntax
    /// that is part of neither a body nor an initial value, such as the type of a
    /// parameter.
    ///
    BodyContext* body = nullptr;

    /// The parameter scope of a generic declaration that need not be around the syntax,
    /// and whose `where` clauses hold for the checking all the same, or null when there
    /// is no such declaration.
    ///
    /// Such a scope is needed where the checking asks whether one candidate of a call
    /// takes arguments of the parameter types of another candidate: a generic parameter
    /// of the other candidate is a type of its own there, about which the `where`
    /// clauses of that candidate hold.
    ///
    const Scope* parameterScopeWhoseWhereClausesHold = nullptr;
};

/// A *universe* holds what a stretch of checking produces beside its result: the
/// diagnostics that the checking reports, and a record of each of those diagnostics
/// that the checker reports once for many requests, as `UniverseContents` describes.
///
/// The checker checks in a universe of its own where it does not know yet whether the
/// code means what it checks: whether a call calls a given candidate, for example. It
/// does the operation there, which reports a failure as it does anywhere, and then it
/// decides what becomes of the universe:
///
/// - To *commit* a universe is to pass what it holds to the universe around it, as if
///   the checking had run there.
/// - To *discard* a universe is to drop what it holds.
///
/// An operation has succeeded when its universe holds no error. The rules of an
/// operation are therefore stated once, in the operation, and the diagnostics of an
/// operation that failed are those that the checker reports when it commits the
/// universe. A warning is no failure: the universe holds it like any other diagnostic,
/// and the user sees it when the universe is committed.
///
/// A run reports in its *current universe*. Constructing a `Universe` *enters* a
/// universe inside the current one, which is then the current universe, until the run
/// *leaves* it and the universe around it is current again. The contents of a universe
/// that the run has left can be kept, and committed later or dropped.
///
/// An analysis that the checking asks for in the meantime is a run of its own. Its
/// diagnostics are about another declaration, and they hold whatever becomes of the
/// universe, so they are no part of it.
///
/// This sense of the word has nothing to do with the universes of values that the HIR
/// defines, which are the collections of the values of one level.
///
class Universe
{
public:
    /// Enter a universe inside the current universe of the run of `context`.
    ///
    explicit Universe(const CheckContext& context);

    Universe(const Universe&) = delete;
    Universe& operator=(const Universe&) = delete;

    /// Leave the universe, when the run has not left it, and discard it.
    ///
    ~Universe();

    /// Has the run reported an error in the universe: a diagnostic whose definition
    /// gives it the severity of an error, or a higher one?
    ///
    bool hasReportedError() const;

    /// Has the run reported a diagnostic of any severity in the universe?
    ///
    bool hasReported() const;

    /// Is the universe the current universe of its run?
    ///
    bool isCurrent() const;

    /// Leave the universe, which must be the current universe of its run, and commit
    /// it.
    ///
    void commit();

    /// Leave the universe, which must be the current universe of its run, and give the
    /// caller what it holds. The caller commits the contents with
    /// `commitContentsOfUniverse`, or discards them by destroying them.
    ///
    /// The run does not see the records of contents that a caller holds, so a report
    /// that the run makes while the caller holds them can repeat one of theirs. Of the
    /// contents that a caller takes from the checks of one term, it therefore commits
    /// those of one check at most, and it commits nothing else that the run reports
    /// about the term in the meantime.
    ///
    UniverseContents leaveAndTakeContents();

private:
    /// Leave the universe, which must be the current universe of its run.
    ///
    void leave();

    /// The run that entered the universe.
    ///
    AnalysisRun& m_run;

    /// What the universe holds.
    ///
    UniverseContents m_contents;

    /// Has the run left the universe?
    ///
    bool m_hasRunLeft = false;
};

/// Commit `contents`, which `Universe::leaveAndTakeContents` took from a universe of
/// the run of `context`, to the current universe of that run. `contents` holds nothing
/// afterward.
///
void commitContentsOfUniverse(const CheckContext& context, UniverseContents& contents);

/// The checker of one module.
///
class Checker
{
public:
    //
    // A member function of this class that has no comment here is used by one file
    // only, and has its documentation comment at its definition in that file. Such a
    // declaration can stand right after a documented one, whose comment does not
    // cover it.
    //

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

    /// Get the fact with the key `key`, and compute it first when nothing has asked
    /// for it before.
    ///
    /// `requester` is the run that asks for the fact, or null when no run does. When
    /// the fact is being computed already, the fact depends on itself: `requireFact`
    /// reports the cycle to `requester`, once for each run that asks, and returns a
    /// result whose value is the error value and whose node is null, whichever of the
    /// two the fact of the analysis is.
    ///
    /// The content class of the declaration of the key must have the analysis of the
    /// key. The requirement of a key of `Satisfaction` must be a requirement of the
    /// interface of the witness that the key names: of the conformance, or of the
    /// implied witness of the key.
    ///
    AnalysisResult requireFact(AnalysisRun* requester, const AnalysisKey& key);

    /// Get the one fact that the analysis `analysis` computes about the declaration of
    /// `binding`, as `requireFact` gives the fact with the key of the two.
    ///
    /// `analysis` must not be `Satisfaction`, which has a fact for each requirement.
    ///
    AnalysisResult requireFact(
        AnalysisRun* requester,
        Analysis analysis,
        const DeclBinding* binding);

    /// Report `diagnostic`, a diagnostic struct, as a diagnostic of the run of
    /// `context`.
    ///
    template<typename D>
    void diagnose(const CheckContext& context, const D& diagnostic)
    {
        context.run->contentsOfCurrentUniverse->diagnostics.add(diagnostic);
    }

    /// Report that the compiler does not support `construct` yet, at `range`.
    /// `construct` is a noun phrase with an article.
    ///
    void diagnoseNotSupportedYet(
        const CheckContext& context,
        const String& construct,
        SourceRange range);

    //
    // The analysis `Signature`, in `slang-remastered-signatures.cpp`
    //

    /// Compute the fact of `run`, which must be a run of the analysis `Signature`.
    ///
    AnalysisResult computeSignature(AnalysisRun& run);

    //
    // Conformances and witnesses, in `slang-remastered-conformances.cpp`
    //

    /// Compute the fact of `run`, which must be a run of the analysis `ExtendedType`.
    ///
    AnalysisResult computeExtendedType(AnalysisRun& run);
    const DeclBinding* findDeclaredParamThatExtendedTypeDoesNotDetermine(
        const CheckContext& context,
        const DeclBinding* extension,
        const Value* extendedType);

    /// Compute the fact of `run`, which must be a run of the analysis
    /// `ConformanceTarget`.
    ///
    AnalysisResult computeConformanceTarget(AnalysisRun& run);

    /// Check the term of the base that `conformance` stands for, and get the interface
    /// that the base names. `conformance` is the binding that collection created for a
    /// base of a nominal type declaration or of an extension.
    ///
    /// The result is the error value for a base that names no interface. The function
    /// reports such a base, unless a diagnostic has already reported a mistake in the
    /// term. For a base of an enum that names the tag type of the enum, the report is
    /// about the tag type.
    ///
    ValueRef<Interface> checkAndGetInterfaceOfBase(
        const CheckContext& context,
        const DeclBinding* conformance);

    /// Check that the declaration of `base` may state `interfaceOfBase` as a base.
    /// `base` is the binding of a base of a nominal type declaration, of an extension
    /// or of an interface, and `interfaceOfBase` is the interface that the base names.
    ///
    /// An interface that states the attribute `[sealed]` is a base only of a
    /// declaration of its own module. A type conforms to each base of an interface to
    /// which it conforms, so the rule holds for a base of an interface as it does for a
    /// conformance: an interface of another module with a sealed base would let any
    /// type conform to the sealed interface.
    ///
    /// Returns false, after a report, for a base that the rule does not allow.
    ///
    bool checkBaseAgainstSealedInterface(
        const CheckContext& context,
        const DeclBinding* base,
        ValueRef<Interface> interfaceOfBase);
    void reportBaseOfEnumThatNamesNoInterface(
        const CheckContext& context,
        const DeclBinding* conformance,
        const Value* base);

    /// Compute the fact of `run`, which must be a run of the analysis `Satisfaction`.
    ///
    AnalysisResult computeSatisfaction(AnalysisRun& run);
    const Value* requireSatisfaction(
        const CheckContext& context,
        const Value* witnessOfConformance,
        const DeclBinding* requirement);
    void reportMemberThatDoesNotMatchRequirement(
        const CheckContext& context,
        const DeclBinding* member,
        UnownedStringSlice nameOfRequirement);
    void reportConformanceWithoutAvailableMemberForRequirement(
        const CheckContext& context,
        const ConformanceOfNominalType& conformance,
        UnownedStringSlice nameOfRequirement);
    const Value* getRequiredPropositionOfConformanceRequirement(
        const CheckContext& context,
        const ConformanceOfNominalType& conformance,
        const DeclBinding* requirement);
    bool doesConformanceLackWitnessForRequirement(
        const CheckContext& context,
        const ConformanceOfNominalType& conformance,
        const DeclBinding* requirement);
    bool doesEarlierConformanceRequirementLackWitness(
        const CheckContext& context,
        const ConformanceOfNominalType& conformance,
        const DeclBinding* requirement);
    const Value* computeSatisfactionOfConformanceRequirement(
        const CheckContext& context,
        const ConformanceOfNominalType& conformance,
        const DeclBinding* requirement);
    const Value* computeSatisfactionOfAssociatedType(
        const CheckContext& context,
        const ConformanceOfNominalType& conformance,
        const DeclBinding* requirement);
    const Value* computeSatisfactionOfFunctionRequirement(
        const CheckContext& context,
        const ConformanceOfNominalType& conformance,
        const DeclBinding* requirement);
    const Value* getRequiredTypeOfFunctionRequirement(
        const CheckContext& context,
        const ConformanceOfNominalType& conformance,
        const DeclBinding* requirement);
    bool doesMemberSatisfyFunctionRequirement(
        const CheckContext& context,
        const DeclBinding* member,
        const ConformanceOfNominalType& conformance,
        const DeclBinding* requirement);
    const DeclBinding* findMemberThatSatisfiesFunctionRequirement(
        const CheckContext& context,
        const ConformanceOfNominalType& conformance,
        const DeclBinding* requirement);
    const Value* findTypeThatExtensionOfScopeExtends(const CheckContext& context);
    void appendAvailableMembersWithName(
        const CheckContext& context,
        UnownedStringSlice name,
        List<const DeclBinding*>& outMembers);
    const DeclBinding* findAvailableNonGenericTypeDeclaration(
        const CheckContext& context,
        UnownedStringSlice name);
    const Value* getReferenceToAvailableMember(
        const CheckContext& context,
        const DeclBinding* member);
    const Value* getTypeOfAvailableMember(const CheckContext& context, const DeclBinding* member);
    bool doesEarlierRequirementOfNameLackMember(
        const CheckContext& context,
        const ConformanceOfNominalType& conformance,
        const DeclBinding* requirement);
    void appendEarlierConformancesOfSameBase(
        const CheckContext& context,
        const ConformanceOfNominalType& conformance,
        List<ConformanceOfNominalType>& outConformances);
    bool doesEarlierConformanceHaveRequirementThatCheckerDoesNotJudge(
        const CheckContext& context,
        const ConformanceOfNominalType& conformance);
    bool doesMemberSatisfyAnyFunctionRequirement(
        const CheckContext& context,
        const DeclBinding* member,
        const ConformanceOfNominalType& conformance,
        ConstArrayView<const DeclBinding*> requirements);
    void reportFunctionRequirementWithoutMember(
        const CheckContext& context,
        const ConformanceOfNominalType& conformance,
        const DeclBinding* requirement);

    /// Get the proposition that a witness for the witness parameter of `binding`
    /// proves. For the witness parameter of a constraint that a type parameter states
    /// after its name, the proposition is that the type parameter conforms to the
    /// interface that the constraint names. For the witness parameter of a `where`
    /// clause, it is that the type which the subject of the clause names conforms to
    /// the interface that the clause names. For the self witness parameter of an
    /// interface, it is that the conforming type of the interface conforms to the
    /// interface.
    ///
    /// The scope of `context` must be the scope from which the names of the constraint
    /// are looked up, which is the parameter scope that holds `binding`.
    ///
    /// Returns the error value, after a report, when the constraint names no
    /// interface, and when the subject of a `where` clause names no type or is a
    /// subject that the checker does not support yet: one that does not start at the
    /// name of a generic type parameter, or at `This` inside an interface, or that
    /// names neither a generic type parameter nor an associated type. Returns the
    /// error value without a report
    /// when a diagnostic has already reported a term of the constraint. The
    /// proposition of a self witness parameter is never the error value.
    ///
    const Value* getPropositionOfWitnessParam(
        const CheckContext& context,
        const DeclBinding* binding);
    const Value* getPropositionOfWhereClause(
        const CheckContext& context,
        const DeclBinding* binding);
    bool doesSubjectOfWhereClauseStartAtTypeParameter(
        const CheckContext& context,
        const DeclBinding* witnessParam);
    bool doesCheckerReadWhereClauseAboutType(
        const CheckContext& context,
        const DeclBinding* witnessParam,
        const Value* conformingType);

    /// Could a `where` clause whose subject the checker does not read be about the type
    /// `type`, for code that looks up its names from the scope of `context`?
    ///
    /// The checker reads a clause whose subject starts at the name of a generic type
    /// parameter, or at the name `This` inside an interface. The proposition of a
    /// clause with any other subject is the error value, which a diagnostic reports,
    /// and the declarations alone do not show which type the clause is about. Such a
    /// clause of a generic declaration around that scope could therefore state that any
    /// type which its code can name conforms to an interface.
    ///
    bool couldUnreadWhereClauseBeAboutType(const CheckContext& context, const Value* type);

    /// Get the proposition that the conformance requirement of `binding` states. For
    /// a base of an interface, it is that the conforming type of the interface
    /// conforms to the interface that the base names. For a base of an associated
    /// type, it is that the associated type, through the self witness of the
    /// interface, conforms to the interface that the base names.
    ///
    /// The scope of `context` must be the scope from which the names of the base are
    /// looked up: the scope around the members of the interface for a base of the
    /// interface, and the member scope of the interface for a base of an associated
    /// type.
    ///
    /// Returns the error value, after a report, when the base names no interface, and
    /// when a base of an interface names a sealed interface of another module. Returns
    /// the error value without a report when a diagnostic has already reported the term
    /// of the base.
    ///
    const Value* getPropositionOfConformanceRequirement(
        const CheckContext& context,
        const DeclBinding* binding);

    /// Does the interface with the leaf content `startInterface` reach the interface
    /// with the leaf content `targetInterface` through bases: is the target the
    /// start itself, an interface of a base of the start, an interface of a base of
    /// such an interface, and so on?
    ///
    /// The function reads the fact of `Signature` about each base on the way, and
    /// computes one that the tables do not hold yet. It does not follow a base whose
    /// fact is being computed, or one whose fact is the error value.
    ///
    bool doesInterfaceReachInterfaceThroughBases(
        const CheckContext& context,
        const DeclContent* startInterface,
        const DeclContent* targetInterface);
    bool couldWhereClauseBeAboutType(
        const CheckContext& context,
        const DeclBinding* witnessParam,
        const Value* type);

    /// Find the interface that the term `term` names, as the declarations alone show
    /// it: the leaf content of the one declaration that the lookup from `scope` finds
    /// for the name of `term`, when `term` is a name, with or without generic
    /// arguments, and that declaration is an interface. `tree` is the syntax tree that
    /// holds `term`.
    ///
    /// Returns null when the declarations alone do not show which interface `term`
    /// names, as for a member access, and for a name that finds a type alias.
    ///
    const DeclContent* findInterfaceThatDeclarationsShowForTerm(
        const CheckContext& context,
        const SyntaxTree& tree,
        const Scope* scope,
        const CSTTerm* term);

    /// Append to `outInterfaces` the leaf content of the interface that the term `term`
    /// names, and of each interface that it reaches through bases, as the declarations
    /// alone show them. `tree` is the syntax tree that holds `term`, and `scope` is the
    /// scope from which the names of `term` are looked up.
    ///
    /// Returns false when the declarations alone do not show one of those interfaces,
    /// and `outInterfaces` then holds only some of them.
    ///
    bool tryAppendInterfacesThatDeclarationsShowForTerm(
        const CheckContext& context,
        const SyntaxTree& tree,
        const Scope* scope,
        const CSTTerm* term,
        List<const DeclContent*>& outInterfaces);

    /// Do the declarations alone show that the `where` clause of the witness parameter
    /// `witnessParam` cannot give the search `search` what it looks for?
    ///
    bool canSearchLeaveOutWhereClause(
        const CheckContext& context,
        const DeclBinding* witnessParam,
        const WitnessSearch& search);
    void appendWitnessParamsOfWhereClausesOfScope(
        const CheckContext& context,
        const Scope* parameterScope,
        const Value* type,
        Index depthOfType,
        const WitnessSearch& search,
        List<const Value*>& outWitnesses);
    void appendAbstractWitnessesOfType(
        const CheckContext& context,
        const Value* type,
        const WitnessSearch& search,
        List<const Value*>& outWitnesses);
    void addWitnessUnlessPropositionIsProved(
        const CheckContext& context,
        GatheredWitnesses& gathered,
        const Value* witness);
    void addWitnessesOfBasesOfInterfaces(
        const CheckContext& context,
        GatheredWitnesses& gathered,
        Index indexOfFirstWitnessToWalk);

    /// Get the proposition of the witness `witness`, or null when the proposition is
    /// not known: when it is being computed, when `getPropositionOfWitness` is
    /// stating it by a substitution, and when it is the error value.
    ///
    const Value* findKnownPropositionOfWitness(const CheckContext& context, const Value* witness);

    /// Get the first witness of the proposition that the abstract witness `witness`
    /// proves, as the comment "One Witness for One Proposition" in
    /// `slang-remastered-conformances.cpp` defines it, for code that looks up its
    /// names from the scope of `context`. Returns `witness` itself when it is that
    /// first witness, and when its proposition is not known.
    ///
    const Value* findFirstWitnessOfSameProposition(
        const CheckContext& context,
        const Value* witness);

    /// Find the witness that a substitution uses in place of the reference to
    /// `requirement`, a conformance requirement, through the abstract witness
    /// `witness`: the first witness of the proposition that the reference proves.
    ///
    const Value* findWitnessInPlaceOfConformanceRequirement(
        const CheckContext& context,
        const Value* witness,
        const DeclBinding* requirement);
    void appendWitnessesOfType(
        const CheckContext& context,
        const Value* type,
        const WitnessSearch& search,
        List<const Value*>& outWitnesses,
        bool& outIsBlockedByError);
    void appendStatedWitnessesOfNominalType(
        const CheckContext& context,
        const Value* type,
        List<const Value*>& outWitnesses,
        bool& outIsBlockedByError);
    void appendWitnessesThatExtensionStatesForType(
        const CheckContext& context,
        const DeclBinding* extension,
        const Value* type,
        List<const Value*>& outWitnesses,
        bool& outIsBlockedByError);
    const Value* findReferenceToGenericExtensionThatAppliesToType(
        const CheckContext& context,
        const DeclBinding* extension,
        const Value* extendedType,
        const Value* type,
        bool& outIsBlockedByError);
    AnswerOfExtensionApplication answerExtensionApplication(
        const CheckContext& context,
        const ExtensionApplication& application,
        const Value* extendedType,
        ConstArrayView<const Value*> declaredArguments);
    AnswerOfExtensionApplication decideExtensionApplicationInProgress(
        const CheckContext& context,
        const ExtensionApplication& application,
        const Value* extendedType,
        ConstArrayView<const Value*> declaredArguments);
    bool hasReportedExtensionApplication(
        const CheckContext& context,
        const ExtensionApplication& application) const;
    bool hasReportedTooManyExtensionApplications(const CheckContext& context) const;
    Index findIndexOfExtensionApplicationInProgress(const ExtensionApplication& application) const;
    void recordThatAnswersInProgressDependOnFirstApplications(Index requiredCount);
    void keepNoAnswerOfExtensionApplicationInProgress();
    void reportFactThatNeedsExtensionApplicationInProgress(
        const CheckContext& context,
        Index indexOfApplication);

    /// The largest number of extension applications that can be in progress at one
    /// time, each of which needs the one after it.
    ///
    static const Index kMaxCountOfExtensionApplicationsInProgress = 64;

    /// The largest number of extension applications that can begin while one extension
    /// application is in progress, that one included.
    ///
    static const Index kMaxCountOfExtensionApplicationsOfOutermostOne = 4096;

    Index appendStatedAndImpliedWitnessesOfNominalType(
        const CheckContext& context,
        const Value* type,
        List<const Value*>& outWitnesses,
        bool& outIsBlockedByError);
    const Value* findFirstWitnessOfNominalTypeInPlaceOf(
        const CheckContext& context,
        const Value* witness);
    const Value* getWitnessFromInsideStatingDeclaration(
        const CheckContext& context,
        const Value* witness);
    bool isPropositionOfWitnessBeingComputed(const Value* witness);

    /// Is the proposition of the witness `witness` not known yet: is the analysis that
    /// computes it running, or, for a witness that is reached through another witness,
    /// is `getPropositionOfWitness` substituting its proposition now?
    ///
    bool isPropositionOfWitnessNotKnownYet(const Value* witness);

    /// Find the members with the name `name` that the type `type` has through a
    /// witness that it conforms to an interface: the requirements of that interface
    /// with the name.
    ///
    /// A generic type parameter has the witness parameter of the constraint that it
    /// states after its name as a witness. An associated type through an abstract
    /// witness has a witness for each conformance requirement that its declaration
    /// states. Each of the two also has the witness parameter of each `where` clause
    /// about it, among the clauses of the declarations around the scope of `context`.
    /// The conforming type of an interface has the self witness of the interface. Each
    /// of the three kinds of type has, through each of its witnesses, a witness for
    /// each base of the interface of that witness. No other type has a witness here:
    /// the members of a nominal type are the declarations of its member scope.
    ///
    MembersThroughWitness findMembersThroughWitnesses(
        const CheckContext& context,
        const Value* type,
        UnownedStringSlice name);

    /// Find the members with the name `name` that the module or the type
    /// `typeOrModule` has, for the member access at `range`.
    ///
    /// A module and a type have the declarations of their member scope. A generic
    /// type parameter, an associated type and the conforming type of an interface
    /// have the requirements that `findMembersThroughWitnesses` finds instead.
    ///
    /// Returns no member, after a report at `range`, when `typeOrModule` has no
    /// member of the name, and when two of the interfaces that a type conforms to
    /// each require the name, which the checker does not support yet. Returns no
    /// member without a report when a diagnostic has already reported a witness of
    /// the type that could give the member.
    ///
    MembersWithName findMembersWithName(
        const CheckContext& context,
        const Value* typeOrModule,
        UnownedStringSlice name,
        SourceRange range);

    /// Find the witness that the generic type parameter of `type` conforms to the
    /// interface of its constraint: the reference to the witness parameter of the
    /// constraint that the type parameter states after its name.
    ///
    /// Returns null when `type` is no reference to a generic type parameter, and when
    /// the type parameter states no constraint.
    ///
    const Value* findWitnessOfTypeParameter(const CheckContext& context, const Value* type);

    /// Get the proposition that the witness `witness` proves, at the generic arguments
    /// of `witness`. `witness` must be a witness: an abstract witness, a path to a
    /// conformance of a nominal type, or an implied witness.
    ///
    /// Returns the error value when a diagnostic has reported an error in what states
    /// the proposition: the constraint of the witness parameter, the base that states
    /// the conformance requirement, the base that states the conformance, or the
    /// extended type of the extension that states the conformance.
    ///
    const Value* getPropositionOfWitness(const CheckContext& context, const Value* witness);

    /// Get `value` at the generic arguments of the path `path`, as
    /// `ValueTable::substituteArgumentsOfPath` gives it. A reference to a requirement
    /// through a witness parameter that gets a path to a conformance of a nominal type
    /// or an implied witness as its argument becomes what
    /// `getRequirementThroughConformance` gives for the requirement.
    ///
    /// This function and `substituteArgumentsOfWitness` read the facts of the
    /// analysis `Satisfaction` for the caller. A caller that must supply what a
    /// requirement becomes itself calls the functions of the same names of
    /// `ValueTable`, with a requirement reducer of its own.
    ///
    const Value* substituteArgumentsOfPath(
        const CheckContext& context,
        const Value* value,
        const Value* path);

    /// Get what `value`, which is stated in terms of the parameters of an interface, is
    /// for `witness`, a witness of the conformance proposition `proposition`, as
    /// `ValueTable::substituteArgumentsOfWitness` gives it. A reference to a
    /// requirement through a witness that is a path to a conformance of a nominal type
    /// or an implied witness becomes what `getRequirementThroughConformance` gives for
    /// the requirement.
    ///
    const Value* substituteArgumentsOfWitness(
        const CheckContext& context,
        const Value* value,
        const Value* witness,
        const Value* proposition);

    /// Get what the requirement of `requirement` is through `witnessOfConformance`, the
    /// witness of a conformance of a nominal type to the interface of the requirement:
    /// the fact of `Satisfaction` about the conformance and the requirement, at the
    /// generic arguments of the path to a stated conformance of the nominal type.
    /// `witnessOfConformance` is that path, or an implied witness with that path as its
    /// root.
    ///
    /// For a conformance requirement, the result is the first witness of its
    /// proposition at those generic arguments, as the comment "One Witness for One
    /// Proposition" in `slang-remastered-conformances.cpp` defines it. For the
    /// conformance requirement of a base to which the nominal type has no stated
    /// conformance, that is an implied witness: the reference to the requirement
    /// through `witnessOfConformance`, or an earlier implied witness of the nominal
    /// type that proves the same proposition.
    ///
    /// Returns the error value when the fact is the error value, which a diagnostic
    /// has reported. Returns the error value, after one report for the reduction,
    /// when the reduction cannot end because it needs itself, and when it needs a
    /// chain of more than `kMaxCountOfReductionsInProgress` other reductions.
    ///
    const Value* getRequirementThroughConformance(
        const CheckContext& context,
        const Value* witnessOfConformance,
        const DeclBinding* requirement);

    /// The largest number of reductions that can be in progress at one time, each of
    /// which needs the one after it.
    ///
    static const Index kMaxCountOfReductionsInProgress = 64;

    bool beginReduction(const CheckContext& context, const Reduction& reduction);
    bool hasReportedReductionWithoutResult(const CheckContext& context, const Reduction& reduction)
        const;
    void reportReductionThatNeedsItself(const CheckContext& context, Index indexOfReduction);

    /// Find a witness of `proposition`, a conformance proposition whose operands have
    /// no error.
    ///
    /// A nominal type has a witness for each of its stated conformances: the reference
    /// to a conformance that a base of its declaration states, or that a base of an
    /// extension which applies to the type states. It also has one for each base of an
    /// interface that it has a witness for, when none of its stated conformances proves
    /// the same proposition: an implied witness, which is the reference to the
    /// conformance requirement of the base through that witness. A generic type
    /// parameter has one for the interface of the constraint that it states: the
    /// reference to the witness parameter of that constraint. An associated type
    /// through an abstract witness has one for each conformance requirement that its
    /// declaration states: the reference to that requirement through the same witness.
    /// A generic type parameter and an associated type also have one for each `where`
    /// clause about them that a generic declaration around the code states. The
    /// conforming type of an interface has the self witness of the interface. Each of
    /// the last three kinds of type also has a witness for each base of an interface
    /// that it has a witness for: the reference to the conformance requirement of the
    /// base through that witness. The search gives no other type a witness.
    ///
    /// The result is the first witness of the proposition, as the comment "One
    /// Witness for One Proposition" in `slang-remastered-conformances.cpp` defines
    /// it.
    ///
    /// Returns null when the conforming type of the proposition has no witness of it.
    /// Returns the error value when a diagnostic has reported an error that keeps the
    /// function from giving the first witness:
    ///
    /// - The function finds no witness, and a statement that could give the
    ///   conforming type the conformance has an error: the constraint of the generic
    ///   type parameter, a `where` clause that could be about the type, a base of
    ///   the nominal type declaration, of an extension or of the associated type, or a
    ///   base of an interface that the type conforms to.
    /// - The function finds no witness, and it cannot tell whether an extension applies
    ///   to the nominal type: the extended type of the extension has an error, or the
    ///   answer of the extension application is blocked by an error, as
    ///   `answerExtensionApplication` describes.
    /// - The proposition of the constraint or of a base is being computed and asks
    ///   for this witness: the function finds no other witness, or it finds an
    ///   implied witness of a nominal type that stands after those through that base in
    ///   the order of the witnesses. The function then reports that the proposition
    ///   which is being computed depends on itself.
    /// - The function finds no witness, and a `where` clause whose subject the
    ///   checker does not read could be about the conforming type, as
    ///   `couldUnreadWhereClauseBeAboutType` says.
    ///
    const Value* findWitness(const CheckContext& context, const Value* proposition);
    const Value* findWitnessDisregardingUnreadWhereClauses(
        const CheckContext& context,
        const Value* proposition);
    const char* findUnreadStatementOfConformance(
        const CheckContext& context,
        const Value* proposition);

    /// Get the reference to what the generic declaration of the path `generic` wraps,
    /// at the generic arguments `declaredArguments`: one for each declared parameter
    /// of the declaration, in the order of its generic parameters clause. The generic
    /// argument of a type parameter must be a type without an error, and that of a
    /// value parameter must be a compile-time value of the type of the parameter. The
    /// declaration must have no pack parameter.
    ///
    /// The reference states the witness of each constraint of the declaration as a
    /// generic argument after those of the declared parameters, and the result says
    /// whether the checker has found each of those witnesses.
    ///
    /// For the reference to the declaration from inside it, at its own declared
    /// parameters, the result is the self reference of the declaration, which states
    /// each witness parameter as its own argument. Where only some of the declared
    /// parameters are their own arguments, a constraint that mentions no other declared
    /// parameter has its witness parameter as its witness.
    ///
    /// The function does not report a constraint that does not hold. A computation that
    /// it needs can have no result, which that computation reports: a fact can depend
    /// on itself, and the answer of an extension application can be blocked by an
    /// error, as `answerExtensionApplication` describes. The result is then of the kind
    /// `BlockedByError`.
    ///
    SpecializationOfGeneric specializeGenericAtArguments(
        const CheckContext& context,
        DeclRef<GenericDeclContent> generic,
        ConstArrayView<const Value*> declaredArguments);
    bool areArgumentsOwnDeclaredParamsOfGeneric(
        const CheckContext& context,
        const Value* generic,
        ConstArrayView<const Value*> declaredArguments);
    SpecializationOfGeneric specializeGenericAtOwnDeclaredParams(
        const CheckContext& context,
        const DeclBinding* bindingOfGeneric);

    /// Report, at `range`, that `unmetConstraint` does not hold: that a type does not
    /// conform to the interface that a constraint of a generic declaration requires
    /// of it. The type is a type argument, for the constraint that a type parameter
    /// states after its name, or the type that the subject of a `where` clause names
    /// at the generic arguments.
    ///
    void reportUnmetConstraint(
        const CheckContext& context,
        const UnmetConstraint& unmetConstraint,
        SourceRange range);

    /// Report, at `range`, a term that names a member of an interface through the
    /// interface, as `I.make` does. A member of an interface is a requirement, and
    /// what a term that names a requirement denotes depends on the type that conforms
    /// to the interface, which such a term does not state.
    ///
    void reportMemberOfInterfaceWithoutWitness(const CheckContext& context, SourceRange range);

    /// Report, at `range`, a term that names, through a witness, a requirement that
    /// the checker does not judge, as `T.make` does for a generic function `make` of
    /// the interface that `T` conforms to.
    ///
    void reportRequirementThatCheckerDoesNotJudge(const CheckContext& context, SourceRange range);

    /// Report, at `range`, a name inside an interface that finds a function that the
    /// interface, or a base of the interface, requires. What the name denotes depends
    /// on the type that conforms to the interface, and the checker reaches a
    /// requirement through a witness of the conforming type only for the name of an
    /// associated type.
    ///
    void reportFunctionOfInterfaceNamedInsideInterface(
        const CheckContext& context,
        SourceRange range);

    //
    // Terms, in `slang-remastered-term-checking.cpp`
    //

    /// Find the type that `name` denotes as the name `This`, for a term that looks up
    /// its names from the scope of `context`.
    ///
    /// The name `This` denotes the type that the code of the innermost struct, enum,
    /// interface or extension around the term works on, as that code sees it: the type
    /// of the instances of a struct or of an enum, at the generic parameters of a
    /// generic declaration, the conforming type of an interface, and the extended type
    /// of an extension. A declaration lies around a term that stands in its body. The
    /// terms of its generic parameters clause, of its bases clause and of its `where`
    /// clauses, and the term of the extended type of an extension, stand before the
    /// body, and the declaration gives the name no meaning there. No declaration
    /// declares that meaning, so a lookup does not find it. A declaration with the name
    /// `This` that stands inside the struct, enum, interface or extension is what the
    /// name means in its place, and the lookup finds that declaration.
    ///
    /// Returns null when `name` is not `This`, and when the lookup decides what the
    /// name means: no struct, enum, interface or extension lies around the term, or a
    /// declaration inside the innermost one has the name. Returns the error value for a
    /// term inside an extension whose extended type a diagnostic has reported.
    ///
    const Value* findTypeThatNameThisDenotes(const CheckContext& context, UnownedStringSlice name);

    /// Find the requirements with the name `name` that the bases of an interface
    /// give a term inside that interface whose names are looked up from the scope of
    /// `context`: the members with the name that the conforming type of the
    /// innermost interface around the term has through its witnesses.
    ///
    /// A declaration of an interface names a requirement of a base by its name
    /// alone, and that requirement is nearer to the term than a declaration around
    /// the interface. The result is of the kind `None` when the term does not stand
    /// in the body of an interface, and when the body of the innermost interface
    /// around it, or a scope between that body and the term, holds a declaration
    /// with the name, which is then what the name means.
    ///
    MembersThroughWitness findRequirementsOfBasesWithName(
        const CheckContext& context,
        UnownedStringSlice name);

    /// Get the value that the name `name` at `range` denotes as a requirement of a base
    /// of an interface, as `findRequirementsOfBasesWithName` finds it: the reference to
    /// the requirement through the witness that gives it.
    ///
    /// Returns null when the name finds no such requirement, so that the lookup
    /// decides what the name means. Returns the error value when a diagnostic has
    /// reported the witness that could give the requirement, and, after a report,
    /// when the name finds several requirements or one that the checker does not
    /// judge.
    ///
    const Value* findRequirementOfBaseThatNameDenotes(
        const CheckContext& context,
        UnownedStringSlice name,
        SourceRange range);

    /// Look up `name` from `scope`, as code whose names are looked up from that scope
    /// names a declaration.
    ///
    /// The code of an extension names a member of the extended type by its name alone,
    /// as the code of the type itself does. When `scope` lies in the body of an
    /// extension, the lookup therefore also reaches the members of the type that the
    /// innermost such extension extends, as `lookUpNameInsideExtension` describes. It
    /// reaches no such member when a diagnostic has reported the extended type.
    ///
    LookupFromCode lookUpNameFromCode(
        const CheckContext& context,
        const Scope* scope,
        UnownedStringSlice name);

    /// Check `term` against `expectedClassifier`: the type that is expected of a proper
    /// value, or the kind that is expected of a type or of an interface.
    ///
    /// Returns the checked term, whose classifier is `expectedClassifier`. Returns an
    /// error term when `term` does not check against the classifier, in which case the
    /// function has reported why, unless a diagnostic has already reported a mistake in
    /// the term or in the classifier.
    ///
    BodyNode* checkTerm(
        const CheckContext& context,
        const CSTTerm* term,
        const Value* expectedClassifier);

    /// Check `term` where the language expects no one classifier of it. The one such
    /// position is a base of an enum, which names an interface or a tag type.
    ///
    /// Returns the checked term, whatever its classifier is, with a place read. A tuple
    /// is the tuple type of its elements there, because the position expects no proper
    /// value. Returns an error term for a name of functions, which only a call can
    /// finish, and reports it as a term that is no type.
    ///
    BodyNode* checkTermOfAnyClassifier(const CheckContext& context, const CSTTerm* term);

    /// Get the value of `checkedTerm`, which must be known at the rate `expectedRate`
    /// or earlier.
    ///
    /// Returns the error value, after a report, when the value is known only later,
    /// when the term divides by a constant that is zero, and when the checker cannot
    /// evaluate the term yet. Returns the error value without a report when
    /// `checkedTerm` is an `ErrorExpr` or holds one, which a diagnostic has reported.
    ///
    /// The function reports what `evaluateExpr` finds, and is the way to the value of a
    /// term for every position that reports a term without a value.
    ///
    const Value* getValueOfTerm(
        const CheckContext& context,
        const BodyNode* checkedTerm,
        Rate expectedRate);

    /// Check `term` as a term that denotes a proper type, and get that type.
    ///
    /// Returns the error value when `term` denotes none, in which case the function has
    /// reported why, unless a diagnostic has already reported a mistake in the term.
    ///
    ValueRef<ProperType> checkAndGetValueOfProperTypeTerm(
        const CheckContext& context,
        const CSTTerm* term);

    /// Check `term` as a term that denotes an interface, and get the path to that
    /// interface.
    ///
    /// Returns the error value when `term` denotes none, in which case the function has
    /// reported why, unless a diagnostic has already reported the term.
    ///
    ValueRef<Interface> checkAndGetValueOfInterfaceTerm(
        const CheckContext& context,
        const CSTTerm* term);

    /// Get the classifier of `value`: the value, one level above, that says what
    /// `value` is an instance of.
    ///
    /// `value` must be a value that a term can denote. Two sorts of value are none:
    ///
    /// - A witness, whose classifier is its proposition, which
    ///   `getPropositionOfWitness` gives
    /// - A `FuncTypeParam`, which is a part of a function type and has no classifier
    ///
    /// The error value has no classifier either, and stands in for a value of any. The
    /// function gives the error value for it, which stands in for that classifier.
    ///
    const Value* getClassifierOfValue(const CheckContext& context, const Value* value);

    /// Report that `checkedTerm`, whose classifier has no error, has no implicit
    /// conversion to `expectedClassifier`, which has no error either.
    ///
    /// The report says what the term denotes where a kind is expected, and where a type
    /// is expected of a term that is no proper value. It states the two types for a
    /// proper value of another type.
    ///
    void reportTermWithoutImplicitConversion(
        const CheckContext& context,
        const BodyNode* checkedTerm,
        const Value* expectedClassifier);

    /// Report that a term which `whatWeGot` describes stands at `range`, where
    /// `expectedKind` is expected: the kind of interfaces or the kind of proper types.
    ///
    void reportTermWhereKindIsExpected(
        const CheckContext& context,
        const String& whatWeGot,
        const Value* expectedKind,
        SourceRange range);

    /// Append to `builder` what `checkedTerm`, which is no error term, denotes, for a
    /// report that something else was expected. The text is `an expression` for a
    /// proper value, and what `appendDescriptionOfValue` gives for a term that denotes
    /// a type, an interface, a module or a generic declaration.
    ///
    void appendDescriptionOfCheckedTerm(
        const CheckContext& context,
        StringBuilder& builder,
        const BodyNode* checkedTerm);

    /// Append to `builder` what `term`, which is no error term, denotes, for a report
    /// that something else was expected. The text is what
    /// `appendDescriptionOfCheckedTerm` gives for a checked term, the name of the
    /// functions of an overload set, `a tuple` for a tuple, and `an expression` for a
    /// literal and for a pending call.
    ///
    void appendDescriptionOfTerm(
        const CheckContext& context,
        StringBuilder& builder,
        const PreparedTerm& term);

    /// Get the reference to the declaration of `binding` that a name denotes when the
    /// name finds the declaration by lookup, from the scopes around the name.
    ///
    /// A member of a declaration is reached through the self reference of that
    /// declaration, so a member `x` of `struct Box<T>` is `Box<T>.x`. The reference
    /// gives the declaration of `binding` itself no generic arguments: the reference
    /// to `struct Box<T>` is `Box`.
    ///
    /// The result is in normal form: a reference to a type alias is the type that the
    /// alias names, which is the error value, without a report here, for an alias
    /// whose type has an error. The reference to any other declaration is a path.
    ///
    const Value* getReferenceFromInside(const CheckContext& context, const DeclBinding* binding);

    /// Get the self reference of the declaration of `binding`: the reference to what
    /// the declaration declares, with each generic parameter of the declaration as its
    /// own generic argument.
    ///
    /// For `struct Box<T>`, it is `Box<T>`, where `getReferenceFromInside` gives `Box`.
    /// For a declaration that is not generic, it is what `getReferenceFromInside`
    /// gives. The self reference of a type declaration is the type of the instances
    /// that a member of the declaration works on.
    ///
    /// The result is in normal form, as the result of `getReferenceFromInside` is: the
    /// self reference of `typealias Two<T> = (T, T)` is the type `(T, T)`.
    ///
    const Value* getSelfReference(const CheckContext& context, const DeclBinding* binding);

    /// Get the reference to the declaration of `member` as a term reaches it through
    /// `container`. `container` is the reference to the module or to the type that
    /// holds the member, or, for a member that is a requirement of an interface, an
    /// abstract witness whose proposition names that interface.
    ///
    /// The result is in normal form, as the result of `getReferenceFromInside` is. For
    /// a requirement that the term reaches through a witness, it is the
    /// `DynamicMemberRef` of the witness and the requirement.
    ///
    const Value* getReferenceToMember(
        const CheckContext& context,
        const Value* container,
        const DeclBinding* member);

    /// Get the type of the declaration that the path `reference` reaches, at the
    /// generic arguments of the path: the fact of `Signature` about the declaration,
    /// with each generic parameter replaced by the argument that the path gives it.
    ///
    /// For a function, the result is its function type, for a variable or an enum
    /// case, its type, and for a type alias, the type that the alias names. For a
    /// witness parameter or a conformance requirement, the result is no type: it is
    /// the proposition that a witness for the parameter, or a witness that satisfies
    /// the requirement, proves.
    ///
    /// A reference to a requirement through a witness, a `DynamicMemberRef`, takes its
    /// arguments from the proposition of the witness, and not from the path. The
    /// result is the fact of `Signature` about the requirement, with the conforming
    /// type and each generic parameter of the interface replaced by what the
    /// proposition states for it, and with the self witness parameter of the
    /// interface replaced by the witness of the reference. The last replacement is
    /// what makes the associated type `A` in the type of a requirement the type `T.A`
    /// for a witness about `T`. The proposition of the witness must not be the error
    /// value.
    ///
    const Value* getTypeOfReference(const CheckContext& context, const Value* reference);

    //
    // Preparing a term, in `slang-remastered-term-preparation.cpp`, and settling and
    // checking a prepared term, in `slang-remastered-term-checking.cpp`
    //

    /// Prepare `term`: find out what it denotes, as far as that can be told without
    /// knowing its expected classifier.
    ///
    PreparedTerm prepareTerm(const CheckContext& context, const CSTTerm* term);

    /// Check `prepared` against `expectedClassifier`, as `checkTerm` does for the term
    /// that it prepares.
    ///
    /// Each kind of prepared term has a rule of its own for how it checks against a
    /// classifier, and the function gives the term to the rule of its kind:
    /// `coerceCheckedTerm`, `checkLiteral`, `checkTuple`, `checkPendingCall` or
    /// `checkOverloadSet`.
    ///
    BodyNode* checkPreparedTerm(
        const CheckContext& context,
        const PreparedTerm& prepared,
        const Value* expectedClassifier);

    /// Check `prepared` against `expectedClassifier` in a universe of its own, for code
    /// that has to know whether the term checks before it can say what the code means.
    ///
    /// Returns the checked term, and commits the universe, when the check reports
    /// nothing. Returns null when the check reports a diagnostic, and gives the caller
    /// what the check has reported in `outReports`, to commit or to drop. The check of
    /// a term with an error reports nothing, because a diagnostic has reported the
    /// error, so such a term gives its error term.
    ///
    BodyNode* tryCheckPreparedTerm(
        const CheckContext& context,
        const PreparedTerm& prepared,
        const Value* expectedClassifier,
        UniverseContents& outReports);

    /// Check `prepared` against `expectedClassifier` in a universe of its own, as the
    /// function above does, and drop what a check that reports a diagnostic has
    /// reported.
    ///
    BodyNode* tryCheckPreparedTerm(
        const CheckContext& context,
        const PreparedTerm& prepared,
        const Value* expectedClassifier);

    /// Settle `prepared`, of which no classifier is expected: decide by the defaults of
    /// the term what an expected classifier would have decided.
    ///
    /// Returns the checked term. A term that preparing has settled is its own checked
    /// term, so a place stays a place. A literal is the constant of its default type, a
    /// tuple is a tuple of proper values, and a pending call calls the candidate whose
    /// parameters have the default types of its arguments. The function reports a name
    /// of functions, as a function that is used as a value, and a pending call that its
    /// defaults do not decide, and returns an error term for either.
    ///
    BodyNode* settleTerm(const CheckContext& context, const PreparedTerm& prepared);

    /// Settle `prepared` as a term that must be a proper value, of whatever type it
    /// has.
    ///
    /// Returns the expression that computes the value, with a place read. Returns an
    /// error term, after a report, for a term that settles as a type, an interface, a
    /// module or a generic declaration.
    ///
    BodyNode* settleTermAsProperValue(const CheckContext& context, const PreparedTerm& prepared);

    /// Settle `prepared` as a term that must be a proper value, for a caller that
    /// chooses by the type of the value what the source text around the term means, as
    /// the type of the subject of a `switch` statement says which constants a case can
    /// state.
    ///
    /// A parameter group stands where its element does, so such a caller chooses by the
    /// type of the element. Returns what `settleTermAsProperValue` returns for a term
    /// that settles as no parameter group, and otherwise the value of the element of
    /// the group, or of the first element inside it that is no parameter group.
    ///
    BodyNode* settleTermAsProperValueInsideParameterGroups(
        const CheckContext& context,
        const PreparedTerm& prepared);

    /// Settle `prepared` in a universe of its own, as
    /// `settleTermAsProperValueInsideParameterGroups` settles a term, for code that
    /// takes the term only as a value of an integer type.
    ///
    /// Returns the checked term, and commits the universe, when settling reports no
    /// error and gives a value of an integer type. Returns null for any other term, and
    /// drops what settling has reported.
    ///
    BodyNode* trySettleTermAsValueOfIntegerType(
        const CheckContext& context,
        const PreparedTerm& prepared);

    /// Coerce `checkedTerm` to `expectedClassifier`: find the implicit conversion from
    /// the classifier of the term to `expectedClassifier`, and apply it to the value of
    /// the term. This is the subsumption rule of the checker, for a checked term that
    /// the code uses as a value. An argument that a parameter takes as a place has a
    /// rule of its own, in `checkTypeOfArgument`, which applies no conversion that
    /// computes a new value.
    ///
    /// Returns the converted value, whose classifier is `expectedClassifier`. A place
    /// is read first, because a conversion works on a value. Returns an error term when
    /// there is no such conversion, after a report unless one of the two classifiers
    /// has an error, which a diagnostic has reported.
    ///
    BodyNode* coerceCheckedTerm(
        const CheckContext& context,
        BodyNode* checkedTerm,
        const Value* expectedClassifier);

    /// Find the implicit conversion from a value whose classifier is `classifier` to a
    /// value whose classifier is `expectedClassifier`.
    ///
    /// The front end has two implicit conversions: the identity, and the conversion
    /// from a parameter group to its element, or to an element inside that element when
    /// it is a parameter group in turn. The value table gives one value for one
    /// classifier, so two classifiers are the same when the two pointers are.
    ///
    /// Returns the conversion. Its kind is `None` when the language has no conversion
    /// between the two classifiers, which is a mistake for the caller to report, and
    /// `BlockedByError` when one of the two classifiers has an error, which a
    /// diagnostic has reported.
    ///
    ImplicitConversion findImplicitConversion(
        const Value* classifier,
        const Value* expectedClassifier);

    /// Apply `conversion`, which must be one that exists, to `value`: a checked term
    /// that denotes no place, and whose classifier the conversion converts from.
    ///
    /// Returns the checked term of the converted value.
    ///
    BodyNode* applyImplicitConversion(const ImplicitConversion& conversion, BodyNode* value);

    /// Is `type` a parameter group type: a type of the core type `ConstantBuffer` or of
    /// the core type `ParameterBlock`?
    ///
    /// The test gives no typed reference to a parameter group type. A category of typed
    /// references tests a value by the value alone, as `slang-remastered-value-refs.h`
    /// describes, and a type is of a core type only for the core module of one compile.
    /// A member that requires a parameter group type therefore asserts this test.
    ///
    bool isParameterGroupType(const Value* type);

    /// Is `checkedTerm` a parameter group: a proper value whose type is a parameter
    /// group type?
    ///
    bool isParameterGroup(const BodyNode* checkedTerm);

    /// Get the type of the value that a value of the type `type` stands for, where a
    /// parameter group stands where its element does: `type` itself when it is no
    /// parameter group type, and otherwise the first type that is no parameter group
    /// type among its element type, the element type of that type, and so on.
    ///
    const Value* getTypeInsideParameterGroupTypes(const Value* type);

    /// Create the expression for the element of `parameterGroup`, which must be a
    /// checked term that denotes no place, and whose classifier is a parameter group
    /// type.
    ///
    /// Returns the place of the element, which allows reading alone.
    ///
    BodyNode* createElementOfParameterGroup(BodyNode* parameterGroup);

    /// Create the expression for the element that is reached by going into
    /// `parameterGroupCount` parameter groups from `parameterGroup`: the element of
    /// `parameterGroup` for the count one, the element of that element for the count
    /// two, and so on. `parameterGroup` must be a checked term that denotes no place,
    /// and each element that the function goes into must be a parameter group.
    ///
    /// Returns the place of the element, which allows reading alone.
    ///
    BodyNode* createElementOfNestedParameterGroups(
        BodyNode* parameterGroup,
        Index parameterGroupCount);

    /// Get the types of the values that a value of the type `type` can stand for, where
    /// a parameter group stands where its element does: `type` itself, then its element
    /// type when it is a parameter group type, then the element type of that type when
    /// it is one in turn, and so on. The last type of the list is no parameter group
    /// type, and it is the type that `getTypeInsideParameterGroupTypes` gives.
    ///
    List<const Value*> getTypeAndTypesInsideParameterGroupTypes(const Value* type);

    /// Get the place of the first element inside `term`, a checked term, that is no
    /// parameter group: the element of `term` when `term` is a parameter group, the
    /// element of that element when it is a parameter group in turn, and so on.
    ///
    /// Returns `term` itself when it is no parameter group, as an error term is none.
    ///
    BodyNode* getTermInsideParameterGroups(BodyNode* term);

    /// Get the checked term that gives the value of `checkedTerm` where a value is
    /// used: a read of the place for a term that denotes a place, and the term itself
    /// for any other term.
    ///
    BodyNode* readIfPlace(BodyNode* checkedTerm);

    /// Check `literal`, a term of the kind `Literal`, against `expectedClassifier`.
    ///
    /// Returns the checked term of the literal, as `checkPreparedTerm` does.
    ///
    BodyNode* checkLiteral(
        const CheckContext& context,
        const PreparedTerm& literal,
        const Value* expectedClassifier);

    /// Check `tuple`, a term of the kind `Tuple`, against `expectedClassifier`.
    ///
    /// Returns the checked term of the tuple, as `checkPreparedTerm` does.
    ///
    BodyNode* checkTuple(
        const CheckContext& context,
        const PreparedTerm& tuple,
        const Value* expectedClassifier);

    /// Check `tuple`, a term of the kind `Tuple`, as the tuple type of its elements: a
    /// proper type is expected of each element, and the term denotes the tuple type of
    /// those types.
    ///
    /// Returns the checked term, whose classifier is the kind of proper types. Returns
    /// an error term when an element denotes no proper type, which the check of that
    /// element has reported.
    ///
    BodyNode* checkTupleAsTupleType(const CheckContext& context, const PreparedTerm& tuple);

    /// Check `overloadSet`, a term of the kind `OverloadSet`, against
    /// `expectedClassifier`.
    ///
    /// Only a call chooses among the functions that a name finds, so a name of
    /// functions that is no callee checks against no classifier. The function reports
    /// the term, unless the expected classifier has an error, which a diagnostic has
    /// reported, and returns an error term.
    ///
    BodyNode* checkOverloadSet(
        const CheckContext& context,
        const PreparedTerm& overloadSet,
        const Value* expectedClassifier);

    /// Get the container whose members a member term names when its settled base is
    /// `base`, which is no error term: the type of a base that is a proper value, and
    /// otherwise what the base denotes itself, which is a module, a type, an interface
    /// or a generic declaration.
    ///
    const Value* getContainerOfMembersOfBase(const CheckContext& context, const BodyNode* base);

    /// Is `checkedTerm`, which is no error term, a proper value whose type is of the
    /// core type `coreType`?
    ///
    bool isProperValueOfCoreType(const BodyNode* checkedTerm, CoreType coreType);

    /// Check `prepared` as a term that is expected to give a value of the type `Bool`
    /// of the core module, as a condition is.
    ///
    /// Returns the expression that computes the value, or an error term, as
    /// `checkPreparedTerm` does.
    ///
    BodyNode* checkTermAsBool(const CheckContext& context, const PreparedTerm& prepared);

    /// Create a body node of the class `nodeClass` that came from the syntax node
    /// `syntaxNode`.
    ///
    BodyNode* createNode(BodyNodeClass nodeClass, const CSTNode* syntaxNode);

    /// Make `children` the nodes beneath `node`.
    ///
    void setChildren(BodyNode* node, const List<const BodyNode*>& children);

    /// Make `child` the one node beneath `node`.
    ///
    void setChild(BodyNode* node, const BodyNode* child);

    /// Create the expression that stands for a term with an error.
    ///
    BodyNode* createErrorExpr(const CSTNode* syntaxNode);

    /// Create the expression that denotes the constant `value` of the type `Bool`.
    ///
    BodyNode* createBoolConstant(const CSTNode* syntaxNode, bool value);

    /// Get the type that the scalar core type `coreType` is, such as `Bool`. `coreType`
    /// must be a scalar core type: the reference to a generic struct without generic
    /// arguments is no type.
    ///
    const Value* getCoreType(CoreType coreType);

    /// Get the reference to the generic struct `Array` of the core module, without
    /// generic arguments. An array type is that struct at an element type and an
    /// element count, and `getArrayTypeAt` gives it.
    ///
    DeclRef<GenericDeclContent> getArrayStruct();

    /// Get the reference to the struct of the core module that `coreType` names,
    /// without generic arguments.
    ///
    const Value* getCoreDeclaration(CoreType coreType);

    /// Is the type `type` of the core type `coreType`?
    ///
    bool isTypeOfCoreType(const Value* type, CoreType coreType);

    /// Find the scalar core type that the type `type` is.
    ///
    /// Returns true, and sets `outCoreType`, when `type` is a scalar type of the core
    /// module. Otherwise returns false and leaves `outCoreType` as it is.
    ///
    bool tryGetScalarCoreTypeOfType(const Value* type, CoreType& outCoreType);

    /// Is the type `type` an integer type of the core module, signed or unsigned?
    ///
    bool isIntegerType(const Value* type);

    /// Get the vector type with the element type `elementType` and `elementCount`
    /// elements: the struct `Vector` of the core module at those generic arguments.
    /// `elementType` must be a proper type without an error, and `elementCount` must
    /// not be negative.
    ///
    const Value* getVectorTypeAt(
        const CheckContext& context,
        const Value* elementType,
        Index elementCount);

    /// Create an object of the type `T` with its defaults, in the arena of the compile
    /// scope.
    ///
    template<typename T>
    T* createInArena()
    {
        MemoryArena& arena = m_compileScope.arena;
        return new (arena.allocateAligned(sizeof(T), alignof(T))) T();
    }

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
    /// Compute the fact of `run` with the function of its analysis.
    ///
    AnalysisResult runAnalysis(AnalysisRun& run);

    /// Keep, for the runs that follow, the records of the diagnostics that
    /// `contentsOfOutermostUniverse` holds, which is the outermost universe of a run
    /// that has ended.
    ///
    void keepRecordsOfReportsOfEndedRun(UniverseContents& contentsOfOutermostUniverse);
    void reportCycle(AnalysisRun* requester, const AnalysisKey& key);
    void checkDeclarationsOfScope(const Scope* scope);
    void checkDeclaration(const DeclBinding* binding);

    const Value* getTypeOfVariable(const CheckContext& context, const DeclBinding* binding);
    const Value* getFuncTypeOfCallable(const CheckContext& context, const DeclContent* content);
    const Value* getTypeOfEnumCase(const CheckContext& context, const DeclBinding* binding);
    const Value* getTypeOfGenericValueParam(
        const CheckContext& context,
        const DeclBinding* binding);
    const Value* getTypeOfInstancesThatMemberWorksOn(
        const CheckContext& context,
        const DeclBinding* binding);
    ValueRef<ProperType> checkOptionalTypeTerm(const CheckContext& context, const CSTTerm* term);

    /// Get the reference to what `generic` wraps at the generic arguments
    /// `ioArguments`, in normal form. `range` is the range of the term that names the
    /// generic declaration and states the arguments.
    ///
    /// Returns the error value, after a report, in the following cases:
    ///
    /// - The checker does not take the arguments for the declaration.
    /// - A declared parameter of the declaration does not accept its argument, or
    ///   the checker does not support the argument yet.
    /// - A constraint of the declaration does not hold for the arguments.
    /// - The checker cannot tell whether a constraint holds, because a statement of
    ///   conformance that it does not read yet could say that it does.
    ///
    /// Returns the error value without a report when a diagnostic has reported what
    /// keeps the function from building the reference:
    ///
    /// - An argument has an error.
    /// - The classifier of a declared parameter of the declaration has an error.
    /// - An error keeps the checker from telling whether a constraint holds.
    ///
    const Value* specializeGenericAtPreparedArguments(
        const CheckContext& context,
        DeclRef<GenericDeclContent> generic,
        List<PreparedGenericArgument>& ioArguments,
        SourceRange range);

    /// Prepare each generic argument of `clause`, and add the prepared arguments to
    /// `outArguments`, in their order.
    ///
    /// The term of a generic argument does not say what the argument is for: a name can
    /// denote a type or a value. The function therefore prepares each argument as it
    /// prepares any other term, and `judgeGenericArgument` judges the prepared term
    /// against the classifier of the declared parameter that takes it, once for each
    /// declaration that could take the arguments.
    ///
    void prepareGenericArguments(
        const CheckContext& context,
        const CSTGenericArgumentsClause* clause,
        List<PreparedGenericArgument>& outArguments);

    /// Get the classifier of `parameter`, a type parameter or a value parameter of a
    /// generic declaration, as the comment before `PreparedGenericArgument` defines it.
    ///
    /// Returns the error value for a value parameter whose type a diagnostic has
    /// reported.
    ///
    const Value* getClassifierOfDeclaredParam(
        const CheckContext& context,
        const DeclBinding* parameter);

    /// Judge whether `parameter`, a type parameter or a value parameter, accepts
    /// `ioArgument`, a prepared generic argument, and find the value of the argument
    /// when it does.
    ///
    /// The function checks the argument against the classifier of the parameter in a
    /// universe, through `tryCheckGenericArgument`. The judgment is of the kind
    /// `DoesNotCheck` for an argument whose check reports a diagnostic, and of the kind
    /// `BlockedByError` when the checked term has an error that a diagnostic has
    /// reported.
    ///
    /// The function reports nothing: not that the parameter does not accept the
    /// argument, and not that the argument has no value, because another declaration
    /// with the same name can take the argument. `reportGenericArgumentWithoutValue`
    /// reports a judgment.
    ///
    JudgmentOfGenericArgument judgeGenericArgument(
        const CheckContext& context,
        const DeclBinding* parameter,
        PreparedGenericArgument& ioArgument);

    /// Check `ioArgument` against `classifier` in a universe, as `tryCheckPreparedTerm`
    /// checks its term, unless `ioArgument` holds the result of an earlier check
    /// against the same classifier. The function adds the result of a check that it
    /// makes to `ioArgument`, with what the check has reported when the argument does
    /// not check.
    ///
    /// Returns the checked term, or null when the argument does not check against
    /// `classifier`.
    ///
    BodyNode* tryCheckGenericArgument(
        const CheckContext& context,
        PreparedGenericArgument& ioArgument,
        const Value* classifier);

    /// Evaluate `expr`, a checked term, for a position that requires its value at the
    /// rate `rate` or earlier.
    ///
    /// The value of an expression is one of the following:
    ///
    /// - What a `ValueExpr` holds, when that is no reference to a variable: a constant,
    ///   a type, an interface, a module, or a reference to a function, to an enum case
    ///   or to a generic parameter, which stands for what it names.
    /// - The value of the initial value of a constant that a `let` with the rate
    ///   `Compile` declares, at the generic arguments of the reference to the constant.
    /// - For a call of a function of the core module that states a known operation,
    ///   what `ValueTable::getCallValue` gives for the values of its arguments: a
    ///   constant when each of them is one and the operation gives a value for them,
    ///   and a stuck call otherwise.
    ///
    /// An expression that is not known at the rate, as `isExprKnownAtRate` tells, has
    /// no value by that rate, and the result says so. A call that divides by a constant
    /// that is zero has no value, and the result says so. A stuck call that comes to
    /// divide by zero only when a substitution gives it its divisor stays a stuck call,
    /// and the passes over the IR report it. The checker evaluates no other expression
    /// yet, and the result then names what it does not handle. An expression that is an
    /// `ErrorExpr` or holds one, or whose classifier has an error, is blocked by that
    /// error.
    ///
    /// The function reports nothing. `getValueOfTerm` reports what it finds, and
    /// `judgeGenericArgument` turns what it finds into a judgment.
    ///
    EvaluationOfExpr evaluateExpr(const CheckContext& context, const BodyNode* expr, Rate rate);

    /// Evaluate `expr`, as `evaluateExpr` does for an expression that is known at the
    /// rate, as a part of one evaluation. `ioEvaluationsOfInitialValues` holds what
    /// that evaluation has found so far for the initial values of compile-time
    /// constants.
    ///
    EvaluationOfExpr evaluatePartOfExpr(
        const CheckContext& context,
        const BodyNode* expr,
        EvaluationsOfInitialValues& ioEvaluationsOfInitialValues);
    EvaluationOfExpr evaluateValueExpr(
        const CheckContext& context,
        const BodyNode* expr,
        EvaluationsOfInitialValues& ioEvaluationsOfInitialValues);
    EvaluationOfExpr evaluateCallExpr(
        const CheckContext& context,
        const BodyNode* expr,
        EvaluationsOfInitialValues& ioEvaluationsOfInitialValues);

    /// Get the binding of the core module.
    ///
    const DeclBinding* getBindingOfCoreModule();

    /// Is the declaration of `binding` a declaration of the core module?
    ///
    bool isDeclarationOfCoreModule(const DeclBinding* binding);

    /// Is the value of the checked term `expr` known at the rate `rate` or earlier:
    /// does no part of the term read something that is known only later?
    ///
    /// A constant such as `1`, a type, an enum case, a generic parameter, and a
    /// variable that a `let` with the rate `Compile` declares outside a function body
    /// are known at the rate `Compile`. A reference to a generic parameter is known
    /// there as a value that stands for the argument of the parameter, as the
    /// documentation of `Rate` describes. A variable that a `let` with the rate `Link`
    /// declares outside a function body is known at the rate `Link`. Every other
    /// variable is known later, and so is the instance of a function. The result of a
    /// call counts as known when its arguments and its instance are, and the default
    /// value of a parameter is the argument of a call that leaves that argument out. An
    /// expression with an error, which a diagnostic has reported, rules nothing out and
    /// counts as known.
    ///
    bool isExprKnownAtRate(const CheckContext& context, const BodyNode* expr, Rate rate);

    /// Report why `ioArgument` has no value as a generic argument of `parameter`: why
    /// the parameter does not accept it, that it divides by zero, or that the checker
    /// does not support it yet. `judgment` is what `judgeGenericArgument` gives for the
    /// two, and must not be of the kind `HasValue`.
    ///
    /// The function reports nothing for a judgment of the kind `BlockedByError`,
    /// because a diagnostic has then reported what keeps the checker from telling. For
    /// a judgment of the kind `DoesNotCheck`, it commits what the check of the argument
    /// has reported, which `ioArgument` holds, and it must not be called a second time
    /// for `ioArgument` and a parameter with the same classifier.
    ///
    void reportGenericArgumentWithoutValue(
        const CheckContext& context,
        const DeclBinding* parameter,
        PreparedGenericArgument& ioArgument,
        const JudgmentOfGenericArgument& judgment);

    /// Judge each of `ioArguments`, the prepared generic arguments of a term, against
    /// the declared parameter of `generic` at its position. `generic` must be a generic
    /// declaration that declares a parameter for each of the arguments and that has no
    /// pack parameter. The function reports what `judgeGenericArgument` reports.
    ///
    JudgmentOfGenericArguments judgeGenericArguments(
        const CheckContext& context,
        const DeclBinding* generic,
        List<PreparedGenericArgument>& ioArguments);

    /// Report the first argument of `ioArguments` that `judgment` gives as one without
    /// a value, as `reportGenericArgumentWithoutValue` reports it. `judgment` is what
    /// `judgeGenericArguments` found for `generic` and `ioArguments`, and must name
    /// such an argument.
    ///
    void reportFirstGenericArgumentWithoutValue(
        const CheckContext& context,
        const DeclBinding* generic,
        List<PreparedGenericArgument>& ioArguments,
        const JudgmentOfGenericArguments& judgment);

    /// Get the array type that the subscript term `term` denotes when its base is
    /// `base`, which wraps a checked term that is neither an error term nor a proper
    /// value: the struct `Array` of the core module at the generic arguments that
    /// `base` and the term between the brackets state, in that order.
    ///
    /// Returns the error value, after a report, when the term does not state exactly
    /// one term between its brackets. Returns the error value as well when
    /// `specializeGenericAtPreparedArguments` gives it for the two generic arguments,
    /// with or without a report of its own, as the documentation of that function
    /// describes.
    ///
    const Value* getArrayTypeOfSubscriptTerm(
        const CheckContext& context,
        const CSTSubscriptTerm* term,
        const PreparedTerm& base);

    /// Get the array type whose element type the term `elementType` states and whose
    /// element count the term `elementCount` states: the struct `Array` of the core
    /// module at the two terms as its generic arguments. `range` is the range of the
    /// term that states the array type.
    ///
    /// Returns the error value when `specializeGenericAtPreparedArguments` gives it for
    /// the two generic arguments, with or without a report of its own, as the
    /// documentation of that function describes.
    ///
    const Value* getArrayTypeAtPreparedArguments(
        const CheckContext& context,
        const PreparedTerm& elementType,
        const PreparedTerm& elementCount,
        SourceRange range);

    /// Get the type of the arrays of `elementCount` elements of the type
    /// `elementType`. `elementType` must be a proper type without an error, and
    /// `elementCount` a value that the value parameter of `Array` accepts.
    ///
    const Value* getArrayTypeAt(
        const CheckContext& context,
        const Value* elementType,
        const Value* elementCount);

    /// Is `type` an array type: a type of the core type `Array`?
    ///
    bool isArrayType(const Value* type);

    /// Is `type` a structured buffer type: a type of the core type `StructuredBuffer`
    /// or of the core type `RWStructuredBuffer`?
    ///
    bool isStructuredBufferType(const Value* type);

    /// Does a value of the type `type` have elements that a subscript term names
    /// without a declaration of a subscript: is the type an array type, a vector type
    /// or a buffer type?
    ///
    bool doesTypeHaveBuiltInSubscript(const Value* type);

    /// Does the language allow `type` as the tag type of an enum?
    ///
    bool doesLanguageAllowTagType(const Value* type);

    /// Check that the checker takes generic arguments for the declaration of `generic`,
    /// which must be a generic declaration, and report at `range`, as not supported, a
    /// declaration that `getObstacleToGenericArgumentsFor` gives an obstacle for.
    ///
    /// Returns whether the checker takes generic arguments for the declaration.
    ///
    bool checkThatCheckerTakesGenericArgumentsFor(
        const CheckContext& context,
        const DeclBinding* generic,
        SourceRange range);

    /// Check that the checker takes `argumentCount` generic arguments as all the
    /// generic arguments of the declaration of `generic`, which must be a generic
    /// declaration: arguments that do not leave the declaration partially specialized.
    /// The function reports at `range` what keeps the checker from taking them.
    ///
    /// The function tests the count first, and reports a count that the declaration
    /// does not take whatever else holds. It then reports what
    /// `checkThatCheckerTakesGenericArgumentsFor` reports, and then arguments that
    /// leave a parameter to its default value.
    ///
    /// Returns whether the checker takes the arguments.
    ///
    bool checkFitOfGenericArguments(
        const CheckContext& context,
        const DeclBinding* generic,
        Index argumentCount,
        SourceRange range);

    /// Report, at `range`, that the declaration of `generic`, which must be a generic
    /// declaration, does not take `argumentCount` generic arguments.
    ///
    void reportWrongCountOfGenericArguments(
        const CheckContext& context,
        const DeclBinding* generic,
        Index argumentCount,
        SourceRange range);
    const Value* checkAndGetValueOfFunctionTypeTerm(
        const CheckContext& context,
        const CSTFunctionTypeTerm* term);
    ValueRef<ProperType> checkParameterTypeTerm(
        const CheckContext& context,
        const CSTTerm* term,
        PassingMode& outPassingMode);
    const Value* normalizeReference(const CheckContext& context, const Value* path);

    /// Make the prepared term for `term` that wraps an error term, whose mistake a
    /// diagnostic has reported.
    ///
    PreparedTerm makeErrorTerm(const CSTTerm* term);

    /// Make the prepared term of the kind `Checked` for `term`, whose checked term is
    /// `expr`.
    ///
    PreparedTerm makeCheckedTerm(const CSTTerm* term, BodyNode* expr);

    /// Create, for the syntax node `syntaxNode`, the checked term that denotes `value`
    /// itself: a type, an interface, a module, a generic declaration, a constant, or a
    /// reference to an enum case or to a generic value parameter. It is a `ValueExpr`
    /// that holds `value`, with the classifier of `value`.
    ///
    /// `value` must be a value that a term can denote, as `getClassifierOfValue`
    /// requires, and must not be the error value.
    ///
    BodyNode* createValueExpr(
        const CheckContext& context,
        const CSTNode* syntaxNode,
        const Value* value);

    /// Make the prepared term for `term`, which denotes `value` itself, as
    /// `createValueExpr` describes.
    ///
    PreparedTerm makeTermThatDenotesValue(
        const CheckContext& context,
        const CSTTerm* term,
        const Value* value);

    /// Make the prepared term of the kind `OverloadSet` for `term`, which names the
    /// functions of `functions` by the name `name`. `container` is the reference
    /// through which the term reaches the functions, as `getReferenceToMember` takes
    /// it, and is null when the name of the term found them. `instance` is the instance
    /// that the term gives a call of one of the functions, and gives no instance when
    /// the term gives none.
    ///
    PreparedTerm makeOverloadSetTerm(
        const CheckContext& context,
        const CSTTerm* term,
        UnownedStringSlice name,
        ConstArrayView<const DeclBinding*> functions,
        const Value* container,
        const InstanceOfCall& instance);

    /// Get the reference to the declaration of `binding` through `container`, as
    /// `getReferenceToMember` gives it for that container. `container` is null when a
    /// name found the declaration by lookup, and the result is then what
    /// `getReferenceFromInside` gives.
    ///
    const Value* getReferenceThroughContainerOrFromInside(
        const CheckContext& context,
        const DeclBinding* binding,
        const Value* container);
    PreparedTerm prepareFieldOfInstance(
        const CheckContext& context,
        const CSTTerm* term,
        const DeclBinding* field,
        BodyNode* instance);
    PreparedTerm prepareNameTerm(const CheckContext& context, const CSTNameTerm* term);
    PreparedTerm prepareNameWithoutGenericArguments(
        const CheckContext& context,
        const CSTNameTerm* term);
    PreparedTerm prepareNameThatDenotesDeclarations(
        const CheckContext& context,
        const CSTNameTerm* term,
        const LookupFromCode& lookup);
    PreparedTerm applyGenericArguments(
        const CheckContext& context,
        const CSTTerm* term,
        const PreparedTerm& prepared,
        const CSTGenericArgumentsClause* clause);
    PreparedTerm specializeOverloadSet(
        const CheckContext& context,
        const CSTTerm* term,
        const PreparedTerm& overloadSet,
        const CSTGenericArgumentsClause* clause);
    PreparedTerm prepareReferenceToBinding(
        const CheckContext& context,
        const CSTTerm* term,
        const DeclBinding* binding,
        const Value* container);
    PreparedTerm prepareVariable(
        const CheckContext& context,
        const CSTTerm* term,
        const DeclBinding* binding,
        const Value* container);
    PreparedTerm prepareKeywordTerm(const CheckContext& context, const CSTKeywordTerm* term);
    PreparedTerm prepareLiteralTerm(const CheckContext& context, const CSTLiteralTerm* term);
    PreparedTerm prepareTupleTerm(const CheckContext& context, const CSTTupleTerm* term);
    BodyNode* settleBaseOfSubscript(const CheckContext& context, const CSTTerm* base);
    BodyNode* checkIndexOfSubscript(const CheckContext& context, const CSTTerm* index);
    PreparedTerm prepareElementsOfVectorByName(
        const CheckContext& context,
        const CSTMemberTerm* term,
        BodyNode* vector);
    PreparedTerm prepareRequirementNamedInsideInterface(
        const CheckContext& context,
        const CSTTerm* term,
        const Value* requirement);
    BodyNode* settleTupleAsProperValue(const CheckContext& context, const PreparedTerm& tuple);
    BodyNode* checkTupleAgainstTupleType(
        const CheckContext& context,
        const PreparedTerm& tuple,
        const Value* tupleType);
    PreparedTerm prepareMemberTerm(const CheckContext& context, const CSTMemberTerm* term);
    PreparedTerm prepareMemberWithoutGenericArguments(
        const CheckContext& context,
        const CSTMemberTerm* term);
    PreparedTerm prepareSubscriptTerm(const CheckContext& context, const CSTSubscriptTerm* term);
    PreparedTerm prepareSubscriptTermWithBase(
        const CheckContext& context,
        const CSTSubscriptTerm* term,
        BodyNode* base);
    PreparedTerm prepareCallTerm(
        const CheckContext& context,
        const CSTCallTerm* term,
        const CSTTryTerm* tryTerm);
    PreparedTerm prepareCalleeOfCall(
        const CheckContext& context,
        const CSTTerm* callee,
        Index argumentCount);

    /// Prepare the call `term`, whose callee denotes `type`, as an explicit coercion,
    /// when it is one. `arguments` and `tryTerm` are as `prepareCallTerm` has them.
    ///
    /// A call of a type with one argument that checks against the type is an *explicit
    /// coercion*: it is that argument, as a value of the type. The call `Double(0.1)`
    /// is the literal `0.1` as a `Double`, and `Int(x)` is the value of `x` when `x`
    /// holds an `Int`. Any other call of a type creates a value, as `prepareCallTerm`
    /// describes.
    ///
    /// Returns true, with the prepared term of the call in `outTerm`, for an explicit
    /// coercion. Returns false without a report for any other call.
    ///
    bool tryPrepareCallAsExplicitCoercion(
        const CheckContext& context,
        const CSTCallTerm* term,
        const Value* type,
        const List<PreparedTerm>& arguments,
        const CSTTryTerm* tryTerm,
        PreparedTerm& outTerm);
    PreparedTerm prepareCallOfArrayType(
        const CheckContext& context,
        const CSTCallTerm* term,
        const Value* arrayType,
        const List<PreparedTerm>& arguments,
        const CSTTryTerm* tryTerm);
    const Value* findVectorTypeOfArgumentOfVectorCall(
        const CheckContext& context,
        const PreparedTerm& argument,
        const Value* elementType);
    PreparedTerm prepareCallOfVectorType(
        const CheckContext& context,
        const CSTCallTerm* term,
        const Value* vectorType,
        const List<PreparedTerm>& arguments,
        const CSTTryTerm* tryTerm);
    PreparedTerm makeCheckedTermOfCreationAndReportTry(
        const CheckContext& context,
        const CSTCallTerm* term,
        BodyNode* expr,
        const CSTTryTerm* tryTerm);
    PreparedTerm prepareTryTerm(const CheckContext& context, const CSTTryTerm* term);

    /// Check that a thrown error of the type `typeOfThrownError` has somewhere to go
    /// from the code that `context` checks, which must be code of a body or of an
    /// initial value. `origin` says what gives rise to the thrown error, and `range`
    /// is the range to report.
    ///
    /// The thrown error has somewhere to go in two cases:
    ///
    /// - A `catch` clause takes it. The clause belongs to a `do`-`catch` statement
    ///   whose `do` statement holds the code, and which stands inside the innermost
    ///   deferred statement around the code when there is one.
    /// - The code is part of no deferred statement, and the error type of the callable
    ///   that holds the code is `typeOfThrownError`.
    ///
    /// Returns whether the thrown error has somewhere to go, and reports why it has
    /// not. Returns true without a report where a type that has an error, which a
    /// diagnostic has reported, keeps the checker from telling: `typeOfThrownError`,
    /// or the error type of the callable when the thrown error would go to its caller.
    ///
    bool checkDestinationOfThrownError(
        const CheckContext& context,
        const Value* typeOfThrownError,
        OriginOfThrownError origin,
        SourceRange range);
    PreparedTerm prepareConditionalTerm(
        const CheckContext& context,
        const CSTConditionalTerm* term);
    PreparedTerm prepareLogicalOperatorTerm(
        const CheckContext& context,
        const CSTTerm* term,
        InfixOperatorGroup operatorGroup,
        const PreparedTerm& firstOperand,
        const PreparedTerm& secondOperand);
    BodyNode* createConditional(
        const CSTTerm* term,
        const Value* type,
        const BodyNode* condition,
        const BodyNode* valueWhenTrue,
        const BodyNode* valueWhenFalse);
    PreparedTerm prepareOperatorApplication(
        const CheckContext& context,
        const CSTTerm* term,
        const CSTTryTerm* tryTerm);
    bool isPostfixOperatorTermAfterType(const CSTTerm* term, const PreparedTerm& operand);
    PreparedTerm prepareOperatorTerm(
        const CheckContext& context,
        const CSTTerm* term,
        TokenIndex operatorToken,
        const CSTTerm* firstOperand,
        const CSTTerm* secondOperand,
        const CSTTryTerm* tryTerm);
    BodyNode* createThisExpr(const CheckContext& context, const CSTTerm* term);
    BodyNode* createReadOfPlace(const CSTNode* syntaxNode, BodyNode* place);
    InstanceOfCall getInstanceOfBodyForCall(const CheckContext& context, const CSTTerm* term);
    PreparedTerm resolveCall(
        const CheckContext& context,
        const CSTTerm* term,
        UnownedStringSlice name,
        const List<CandidateOfCall>& candidates,
        const List<PreparedTerm>& arguments,
        const InstanceOfCall& instance,
        const CSTTryTerm* tryTerm);

    /// Judge whether `candidate`, a candidate of the call `term`, is applicable to
    /// `arguments`, the arguments of the call.
    ///
    /// The function judges the candidate by checking the call as a call of the
    /// candidate alone, in a universe of its own, and the candidate is applicable when
    /// that check reports nothing. A judgment of the kind `NotApplicable` holds what
    /// the check has reported, which the caller can commit. The function itself reports
    /// only an error that keeps it from telling whether the candidate is applicable.
    ///
    /// `expectedResultType` is the type that is expected of the call, or null when none
    /// is known. It can decide a generic argument of the candidate, as
    /// `inferGenericArguments` describes, and it decides nothing else: a candidate can
    /// be applicable when its result has another type.
    ///
    JudgmentOfCandidate judgeCandidate(
        const CheckContext& context,
        const CSTTerm* term,
        const CandidateOfCall& candidate,
        const List<PreparedTerm>& arguments,
        const Value* expectedResultType);

    /// Judge `candidate` as `judgeCandidate` does, by checking the call `term` as a
    /// call of the candidate alone. `universe` must be the current universe of the run:
    /// the function reports through `context`, which reports in the current universe,
    /// and it asks `universe` whether a step has reported an error.
    ///
    /// The judgment that the function returns holds no reports: the caller takes them
    /// from the universe.
    ///
    JudgmentOfCandidate judgeCandidateInUniverse(
        const CheckContext& context,
        const CSTTerm* term,
        const CandidateOfCall& candidate,
        const List<PreparedTerm>& arguments,
        const Value* expectedResultType,
        const Universe& universe);

    /// Make the prepared term of the call `term`, whose applicable candidates the
    /// checker has narrowed down to `candidatesLeft`, which holds at least one
    /// candidate. The other parameters are those of `resolveCall`.
    ///
    /// Returns one of the following:
    ///
    /// - The built call, when one candidate is left whose callee the type that is
    ///   expected of the call cannot change
    /// - An error term without a report, when the call would wait for its expected type
    ///   and one of its arguments has an error, which a diagnostic has reported
    /// - An error term, after a report, when one candidate is left and the call of it
    ///   has a mistake that no expected type can correct
    /// - A pending call that holds `candidatesLeft`, otherwise
    ///
    PreparedTerm makeTermOfCallWithCandidatesLeft(
        const CheckContext& context,
        const CSTTerm* term,
        UnownedStringSlice name,
        const List<ApplicableCandidate>& candidatesLeft,
        const List<PreparedTerm>& arguments,
        const InstanceOfCall& instance,
        const CSTTryTerm* tryTerm);

    /// Find the callee that a call with the arguments `arguments` calls when no type is
    /// expected of it, among the callees of `candidates`, the candidates that the call
    /// has left, of which there is at least one.
    ///
    /// Returns null when the defaults choose none of several candidates.
    ///
    const Value* findCalleeWithoutExpectedType(
        const CheckContext& context,
        const List<ApplicableCandidate>& candidates,
        const List<PreparedTerm>& arguments);

    /// Get the callee of `candidate`, a candidate of the pending call `pending`, when
    /// `expectedClassifier` is expected of the call.
    ///
    /// The callee of a candidate whose generic arguments do not depend on the default
    /// types of the arguments of the call is the same whatever is expected of the call.
    /// The function judges any other candidate again, with the expected type, which can
    /// give the candidate other generic arguments.
    ///
    /// The function sets `outIsBlockedByError`, and returns the callee that the
    /// defaults give the candidate, when it cannot tell whether the candidate is
    /// applicable with the expected type: because of an error that a diagnostic has
    /// reported, or because of something that the checker does not support yet, which
    /// the function reports. Otherwise it leaves `outIsBlockedByError` as it is.
    ///
    const Value* getCalleeOfCandidateAtExpectedClassifier(
        const CheckContext& context,
        const PreparedTerm& pending,
        const ApplicableCandidate& candidate,
        const Value* expectedClassifier,
        bool& outIsBlockedByError);

    /// Check that the call `term`, which has `argumentCount` arguments, passes a number
    /// of arguments that `function`, the function of a candidate of the call, takes.
    ///
    /// Returns false, after a report, for a call that passes more arguments than the
    /// function declares parameters, and for one that leaves out an argument that a
    /// call of the function cannot leave out.
    ///
    bool checkArgumentCountOfCall(
        const CheckContext& context,
        const CSTTerm* term,
        const DeclBinding* function,
        Index argumentCount);
    SpecializationOfGeneric specializeCandidateAsCalleeTermNamesIt(
        const CheckContext& context,
        const CandidateOfCall& candidate);
    JudgmentOfCandidate judgeCandidateAtParameterTypesOf(
        const CheckContext& context,
        const CSTTerm* term,
        const CandidateOfCall& candidate,
        const CandidateOfCall& other,
        Index parameterCount);
    bool isBetterCandidate(
        const CheckContext& context,
        const CSTTerm* term,
        const CandidateOfCall& first,
        const CandidateOfCall& second,
        Index argumentCount,
        ObstacleToComparison& ioObstacle);
    void appendBestCandidates(
        const CheckContext& context,
        const CSTTerm* term,
        const List<ApplicableCandidate>& applicableCandidates,
        Index argumentCount,
        List<ApplicableCandidate>& outBestCandidates,
        ObstacleToComparison& outObstacle);
    PreparedTerm buildCall(
        const CheckContext& context,
        const CSTTerm* term,
        const Value* callee,
        const List<PreparedTerm>& arguments,
        const InstanceOfCall& instance,
        const CSTTryTerm* tryTerm);
    BodyNode* passInstanceOfCall(
        const CheckContext& context,
        const CSTTerm* term,
        const DeclBinding* function,
        const InstanceOfCall& instance);
    PreparedTerm checkTryOfCall(
        const CheckContext& context,
        const CSTTerm* term,
        BodyNode* call,
        const DeclBinding* function,
        const CSTTryTerm* tryTerm);

    /// Settle `pending`, a term of the kind `PendingCall`, of which no type is
    /// expected: the call calls its `calleeWithoutExpectedType`.
    ///
    /// Returns the checked term of the call, or an error term, after a report that the
    /// call is ambiguous, when the call has no such callee.
    ///
    BodyNode* settlePendingCall(const CheckContext& context, const PreparedTerm& pending);

    /// Settle `pending` as `settlePendingCall` does, without regard to what the run has
    /// kept.
    ///
    BodyNode* settlePendingCallAnew(const CheckContext& context, const PreparedTerm& pending);

    /// Find the checked term that the run of `context` has kept for the check of
    /// `pending`, a term of the kind `PendingCall`, against `expectedClassifier`, or
    /// for the call as `settleTerm` settles it when `expectedClassifier` is null.
    ///
    /// Returns null when the run has kept none.
    ///
    BodyNode* findKeptCheckOfPendingCall(
        const CheckContext& context,
        const PreparedTerm& pending,
        const Value* expectedClassifier);

    /// Keep `checkedTerm` as what the check of `pending`, a term of the kind
    /// `PendingCall`, against `expectedClassifier` gives, for the rest of the run of
    /// `context`. `expectedClassifier` is null for the call as `settleTerm` settles it.
    /// The check must have reported nothing.
    ///
    void keepCheckOfPendingCall(
        const CheckContext& context,
        const PreparedTerm& pending,
        const Value* expectedClassifier,
        BodyNode* checkedTerm);

    /// Build the call of `pending`, a term of the kind `PendingCall`, with the callee
    /// `callee`, which is the callee of one of the candidates that the call has left.
    ///
    /// Returns the checked term of the call.
    ///
    BodyNode* buildCallOfPendingCall(
        const CheckContext& context,
        const PreparedTerm& pending,
        const Value* callee);

    /// Report that `pending`, a term of the kind `PendingCall`, is ambiguous among
    /// `callees`, the callees of the candidates that nothing chooses among.
    ///
    void reportAmbiguousPendingCall(
        const CheckContext& context,
        const PreparedTerm& pending,
        const List<const Value*>& callees);

    /// Check `pending`, a term of the kind `PendingCall`, against `expectedClassifier`:
    /// the expected classifier chooses among the candidates that the call has left, and
    /// decides the generic arguments of a candidate that the arguments of the call
    /// leave to their default types.
    ///
    /// Returns the checked term of the call, as `checkPreparedTerm` does.
    ///
    BodyNode* checkPendingCall(
        const CheckContext& context,
        const PreparedTerm& pending,
        const Value* expectedClassifier);

    /// Check `pending` against `expectedClassifier` as `checkPendingCall` does, without
    /// regard to what the run has kept.
    ///
    BodyNode* checkPendingCallAnew(
        const CheckContext& context,
        const PreparedTerm& pending,
        const Value* expectedClassifier);

    /// Pass `argument`, an argument of a call, to `param`, the parameter of the callee
    /// that takes it.
    ///
    /// The parameter takes an argument that has a type that it takes, as
    /// `checkTypeOfArgument` checks, and a parameter that takes a place takes only a
    /// place that allows what its passing mode needs, as `checkPlaceOfArgument` checks.
    ///
    /// Returns the expression that the call passes to the parameter, or an error term,
    /// after a report, for an argument that the parameter does not take. The function
    /// reports nothing about an error that a diagnostic has reported: an argument that
    /// is an error term, and a type with an error.
    ///
    BodyNode* passArgument(
        const CheckContext& context,
        const PreparedTerm& argument,
        const ParamOfCallee& param);

    /// Check that `argument`, an argument of a call, has a type that `param`, the
    /// parameter of the callee that takes it, takes.
    ///
    /// A parameter that takes a value takes the argument as `checkPreparedTerm` checks
    /// it against the type of the parameter. A parameter that takes a place takes the
    /// argument as `settleTerm` settles it, when it then has exactly the type of the
    /// parameter. For an argument that settles as a parameter group, such a parameter
    /// takes the element inside the group that has exactly that type. The function does
    /// not check that an argument for such a parameter denotes a place.
    ///
    /// Returns the checked term that the parameter takes, which is the argument or the
    /// place of that element. Returns an error term, after a report, for an argument
    /// without such a type. The function reports nothing about an error that a
    /// diagnostic has reported. For a parameter that takes a place and whose type has
    /// such an error, it returns the argument as `settleTerm` settles it.
    ///
    BodyNode* checkTypeOfArgument(
        const CheckContext& context,
        const PreparedTerm& argument,
        const ParamOfCallee& param);

    /// Check that `argumentOfType`, which `checkTypeOfArgument` gave for an argument of
    /// `param`, a parameter that takes a place, denotes a place that allows what the
    /// passing mode of the parameter needs.
    ///
    /// Returns `argumentOfType`, or an error term, after a report, for a term that
    /// denotes no such place. The function returns an error term as it is.
    ///
    BodyNode* checkPlaceOfArgument(
        const CheckContext& context,
        BodyNode* argumentOfType,
        const ParamOfCallee& param);

    /// Can `argument` be passed to `param`, a parameter of a callee?
    ///
    /// The function answers by passing the argument in a universe that it discards, so
    /// it reports nothing. It answers `true` where `passArgument` reports nothing.
    ///
    bool canPass(
        const CheckContext& context,
        const PreparedTerm& argument,
        const ParamOfCallee& param);

    /// Infer the generic arguments that `arguments`, the arguments of a call, give
    /// the declared parameters of `candidate`, the reference to a generic function
    /// without its generic arguments. The function must declare a parameter for each
    /// argument. `statedArguments` holds the generic arguments that the callee term of
    /// the call states for the first declared parameters of the function, in their
    /// order: each must be one that its parameter accepts, and the inference gives
    /// those parameters no other generic argument.
    ///
    /// When the result is `Inferred`, the function adds to `outDeclaredArguments` one
    /// generic argument for each declared parameter of the function, in the order of
    /// the parameters: the stated ones, and then the inferred ones. It leaves the list
    /// as it is otherwise. The generic argument of a type parameter is a type without
    /// an error, and that of a value parameter is a compile-time value of the type of
    /// the parameter. The function is not yet applicable at those generic arguments: a
    /// constraint of the function can fail to hold for them, and an argument can still
    /// be one that its parameter does not take, as it can for a function that is not
    /// generic. The caller tests both.
    ///
    /// A declared parameter takes its generic argument from the first of the following
    /// that gives it one:
    ///
    /// - The callee term of the call
    /// - The types of the arguments of the call that have a type of their own
    /// - `expectedResultType`, the type that is expected of the call, or null when none
    ///   is. The inference matches the declared result type of the function with it.
    ///   The expected type gives generic arguments only when the result type can be
    ///   that type, and each argument that waits for a type can have the type that its
    ///   parameter then has.
    /// - The default types of the arguments that wait for a type
    ///
    /// The function sets `outHasArgumentFromDefaultTypes` to whether the last of those
    /// gives a declared parameter its generic argument, when the result is `Inferred`.
    ///
    /// The function reports nothing.
    ///
    OutcomeOfInference inferGenericArguments(
        const CheckContext& context,
        const Value* candidate,
        ConstArrayView<const Value*> statedArguments,
        const List<PreparedTerm>& arguments,
        const Value* expectedResultType,
        List<const Value*>& outDeclaredArguments,
        bool& outHasArgumentFromDefaultTypes);

    /// Match the type `type` with `extendedType`, the fact of `ExtendedType` about the
    /// generic extension of `extension`, in which the declared parameters of the
    /// extension stand for generic arguments that are not known. Neither type may have
    /// an error.
    ///
    /// Returns whether the two agree. When they do, the function adds to
    /// `outDeclaredArguments` one entry for each declared parameter of the extension,
    /// in the order of the parameters: what stands in the place of the parameter in
    /// `type`, or null for a parameter that `extendedType` does not determine. When
    /// they do not, it leaves the list as it is.
    ///
    /// The match says nothing about the witnesses that `extendedType` holds: the
    /// extension applies to `type` at the generic arguments of the list only when its
    /// constraints hold for them, and when `extendedType` at those arguments and at the
    /// witnesses of those constraints is `type`. The caller tests both.
    ///
    bool matchTypeWithExtendedTypeOfGenericExtension(
        const CheckContext& context,
        const DeclBinding* extension,
        const Value* extendedType,
        const Value* type,
        List<const Value*>& outDeclaredArguments);
    void appendPartsOfArgument(
        const PreparedTerm& argument,
        const Value* declaredType,
        PassingMode passingMode,
        UnownedStringSlice nameOfParam,
        List<PartOfArgument>& outParts);

    /// Can each part that waits for a type have the type that the match of the expected
    /// result type gives the declared parameter that takes it?
    ///
    /// `parts` are parts of the arguments of a call. Each of the other lists holds one
    /// entry for each declared parameter of the function that the call calls:
    /// `waitingPartsOfDeclaredParameters` holds the indices into `parts` of the parts
    /// that wait for a type and that the declared parameter takes, and
    /// `genericArgumentsBeforeMatch` and `genericArgumentsAfterMatch` hold the generic
    /// argument that the declared parameter had before that match and has after it, or
    /// null. The function asks about each declared parameter to which the match has
    /// given a generic argument.
    ///
    bool canWaitingPartsHaveTypesFromMatch(
        const CheckContext& context,
        const List<PartOfArgument>& parts,
        const List<List<Index>>& waitingPartsOfDeclaredParameters,
        const List<const Value*>& genericArgumentsBeforeMatch,
        const List<const Value*>& genericArgumentsAfterMatch);
    const Value* findDefaultTypeThatPartsShare(
        const CheckContext& context,
        const List<PartOfArgument>& parts,
        const List<Index>& indicesOfParts,
        bool& outHasMetError);
    bool canEachPartHaveType(
        const CheckContext& context,
        const List<PartOfArgument>& parts,
        const List<Index>& indicesOfParts,
        const Value* type);

    /// Find the default type of `prepared`: the type that the term has when no type is
    /// expected of it, which is the type of the term as `settleTerm` settles it. The
    /// function settles the term in a universe, and discards the universe of a term
    /// whose settling reports, so it reports nothing.
    ///
    /// Returns null for a term that has no default type:
    ///
    /// - A term whose settling reports a diagnostic, such as an overload set, a pending
    ///   call that its defaults do not decide, and a tuple with such an element
    /// - A term that settles as no proper value: a type, an interface, a module or a
    ///   generic declaration
    ///
    /// Returns the error value for an error term. The default type of any other term
    /// with an error, which a diagnostic has reported, has an error.
    ///
    const Value* findDefaultType(const CheckContext& context, const PreparedTerm& prepared);
    const Value* findCandidateOfDefaultTypes(
        const CheckContext& context,
        const List<const Value*>& candidates,
        const List<PreparedTerm>& arguments);

    /// Does `prepared` have an error that a diagnostic has reported: is it a checked
    /// term whose classifier has an error, as an error term is, or a tuple with an
    /// element that has an error?
    ///
    bool doesTermHaveError(const PreparedTerm& prepared) const;

    /// Does any term of `terms` have an error, as `doesTermHaveError` tells?
    ///
    bool doesAnyTermHaveError(const List<PreparedTerm>& terms) const;
    bool canLiteralHaveType(const PreparedTerm& literal, const Value* type);
    BodyNode* createExprOfLiteral(
        const CheckContext& context,
        const PreparedTerm& literal,
        const Value* type);
    const Value* getFloatingPointConstantOfLiteral(
        const CheckContext& context,
        const CSTLiteralTerm* term,
        double number,
        CoreType coreType);
    void appendDefaultTypeOrDescriptionOfTerm(
        const CheckContext& context,
        StringBuilder& builder,
        const PreparedTerm& term);
    void appendTypesOfArguments(
        const CheckContext& context,
        StringBuilder& builder,
        const List<PreparedTerm>& arguments);

    BodyNode* checkStatement(const CheckContext& context, const CSTStatement* statement);
    BodyNode* checkStatementAndExtendScope(CheckContext& context, const CSTStatement* statement);
    BodyNode* checkBlock(const CheckContext& context, const CSTBlockStatement* block);
    BodyNode* checkBinding(
        CheckContext& context,
        const CSTBinding* binding,
        const CSTNode* syntaxNode);
    BodyNode* checkAssignment(
        const CheckContext& context,
        const CSTAssignment* assignment,
        const CSTNode* syntaxNode);
    bool canStatementDropValueOf(const BodyNode* expr);
    BodyNode* checkExpressionAsStatement(
        const CheckContext& context,
        const CSTTerm* term,
        const CSTNode* syntaxNode);
    BodyNode* checkIf(const CheckContext& context, const CSTIfStatement* statement);
    BodyNode* checkWhile(const CheckContext& context, const CSTWhileStatement* statement);
    BodyNode* checkDoWhile(const CheckContext& context, const CSTDoWhileStatement* statement);
    BodyNode* checkFor(const CheckContext& context, const CSTCStyleForStatement* statement);
    BodyNode* checkForIn(const CheckContext& context, const CSTForInStatement* statement);
    const Value* getElementTypeOfSequence(const CheckContext& context, const BodyNode* sequence);
    BodyNode* checkForInitializer(CheckContext& context, const CSTForInitializer* initializer);
    BodyNode* checkForAction(const CheckContext& context, const CSTForAction* action);
    BodyNode* checkBodyOfLoop(
        const CheckContext& context,
        BodyNode* loop,
        const CSTStatement* body);
    BodyNode* checkStatementsOfBlock(
        const CheckContext& context,
        const CSTList<CSTStatement>& statements,
        const CSTNode* syntaxNode);
    BodyNode* checkSwitch(const CheckContext& context, const CSTSwitchStatement* statement);

    /// Does the language allow the subject of a `switch` statement to have the type
    /// `type`?
    ///
    bool doesLanguageAllowTypeOfSubjectOfSwitch(const Value* type);

    /// Get the type that the cases of the `switch` statement `statement` state
    /// constants of, where `type` is the type of the subject of the statement.
    ///
    /// Returns `type` when the language allows the subject to have it, and when `type`
    /// has an error, which a diagnostic has reported. Returns the error value, after a
    /// report, for any other type.
    ///
    const Value* checkTypeOfSubjectOfSwitch(
        const CheckContext& context,
        const CSTSwitchStatement* statement,
        const Value* type);
    BodyNode* checkSwitchCase(
        const CheckContext& context,
        const CSTSwitchCase* switchCase,
        const Value* typeOfSubject,
        LabelsOfSwitch& labelsSoFar);
    BodyNode* checkValueOfCaseLabel(
        const CheckContext& context,
        const CSTCaseLabel* label,
        const Value* typeOfSubject,
        LabelsOfSwitch& labelsSoFar);
    BodyNode* checkDefer(const CheckContext& context, const CSTDeferStatement* statement);
    BodyNode* checkThrow(
        const CheckContext& context,
        const CSTThrowTerm* term,
        const CSTNode* syntaxNode);
    BodyNode* checkDoCatch(const CheckContext& context, const CSTDoCatchStatement* statement);
    const Value* checkParametersOfCatchClause(
        const CheckContext& context,
        const CSTCatchClause* clause);
    BodyNode* checkCatchClause(
        const CheckContext& context,
        const CSTCatchClause* clause,
        const Value* typeOfThrownErrors);
    BodyNode* checkReturn(const CheckContext& context, const CSTReturnStatement* statement);
    BodyNode* checkLabeledStatement(CheckContext& context, const CSTLabeledStatement* statement);
    BodyNode* checkJump(const CheckContext& context, const CSTStatement* statement);
    BodyNode* checkCondition(const CheckContext& context, const CSTConditionClause* clause);
    const DeclBinding* createLocalVariable(
        CheckContext& context,
        const CSTNode* syntaxNode,
        TokenIndex nameToken,
        const Value* type,
        AccessSet accesses);

    /// Create the statement that stands for a statement with an error.
    ///
    BodyNode* createErrorStmt(const CSTNode* syntaxNode);

    CompileScope& m_compileScope;
    ValueTable& m_values;
    DiagnosticSink* m_sink;

    /// The binding of the module that the checker checks.
    ///
    const DeclBinding* m_moduleBinding = nullptr;

    //
    // The members below hold something that a run has computed and that is no fact.
    // Most of them are there so that a request further down the chain of requests can
    // tell that a computation is in progress. The section on the runs of the analyses
    // in `checker.md` names them as the exceptions to its rules about what a run stores
    // and reads.
    //

    /// The reductions that are in progress, each of which needs the one after it.
    ///
    List<Reduction> m_reductionsInProgress;

    /// The reductions that a run which has ended has reported as reductions without a
    /// result. A run that has not ended holds the ones that it has reported in the
    /// universes of those reports.
    ///
    List<Reduction> m_reductionsWithoutResult;

    /// The extension applications that are in progress, each of which needs the one
    /// after it.
    ///
    List<ExtensionApplicationInProgress> m_extensionApplicationsInProgress;

    /// The extension applications that a run which has ended has reported as ones that
    /// the checker cannot decide. A run that has not ended holds the ones that it has
    /// reported in the universes of those reports.
    ///
    /// The answer of each reported application is blocked by an error, and so is the
    /// answer of an application of the same extension and the same type for the code of
    /// any other scope. An application whose constraint has an error is not among them:
    /// the diagnostic is about the constraint, and the checker finds from the
    /// constraint each time that the answer is blocked.
    ///
    List<ExtensionApplication> m_reportedExtensionApplications;

    /// The number of extension applications that have begun since the outermost of the
    /// applications in progress began, that one included.
    ///
    Index m_countOfExtensionApplicationsOfOutermostOne = 0;

    /// Has a run which has ended reported that more than
    /// `kMaxCountOfExtensionApplicationsOfOutermostOne` extension applications began
    /// while one was in progress? The answer of every extension application is blocked
    /// by an error from then on. A run that has not ended holds such a report of its
    /// own in the universe of the report.
    ///
    bool m_hasReportedTooManyExtensionApplications = false;

    /// The answers of the extension applications that have ended while an extension
    /// application is in progress, but for the answers that no longer hold and those
    /// that the checker does not keep, as the comment "The Conformances That Extensions
    /// State" describes. The list is empty while no extension application is in
    /// progress.
    ///
    List<AnswerOfExtensionApplication> m_answersOfExtensionApplications;

    /// The conforming type of each `where` clause whose proposition is being
    /// computed and whose subject has been evaluated, in the order in which the
    /// computations began.
    ///
    List<ConformingTypeOfWhereClause> m_conformingTypesOfWhereClausesInProgress;

    /// The witnesses whose proposition `getPropositionOfWitness` is stating by a
    /// substitution, innermost last.
    ///
    List<const Value*> m_witnessesWhosePropositionIsBeingSubstituted;

    /// The witnesses of nominal types for which
    /// `findFirstWitnessOfNominalTypeInPlaceOf` is looking for the first witness of the
    /// same proposition, innermost last.
    ///
    List<const Value*> m_witnessesWhoseFirstWitnessIsBeingFound;
};

/// The requirement reducer of a checker, which reads what a requirement is through a
/// conformance from the facts of the analysis `Satisfaction`.
///
class RequirementReducerOfChecker final : public RequirementReducer
{
public:
    /// Create a reducer that asks `checker` for facts on behalf of the run of
    /// `context`. Both must outlive the reducer.
    ///
    RequirementReducerOfChecker(Checker& checker, const CheckContext& context)
        : m_checker(checker), m_context(context)
    {
    }

    const Value* getRequirementThroughConformance(
        const Value* witnessOfConformance,
        const DeclBinding* requirement) override
    {
        return m_checker.getRequirementThroughConformance(
            m_context,
            witnessOfConformance,
            requirement);
    }

    const Value* findWitnessInPlaceOfConformanceRequirement(
        const Value* witness,
        const DeclBinding* requirement) override
    {
        return m_checker.findWitnessInPlaceOfConformanceRequirement(
            m_context,
            witness,
            requirement);
    }

private:
    Checker& m_checker;
    const CheckContext& m_context;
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

/// Take the passing mode off `term`, the type term of a parameter: set `outPassingMode`
/// to the mode that the term states before the type, or to `in` when it states none,
/// and return the term of the type alone.
///
const CSTTerm* takePassingModeOffTerm(
    const SyntaxTree& tree,
    const CSTTerm* term,
    PassingMode& outPassingMode);

/// Get the function signature of `declaration`, which must be the node of a function,
/// of an entry point, of a constructor or of a subscript.
///
/// The result is never null: a declaration of each of these classes holds its
/// signature.
///
const CSTFunctionSignature* getSignatureOfDeclaration(const CSTNode* declaration);

/// Get the first `throws` clause among `effects`, or null when there is none.
///
/// The grammar allows several effect clauses, and nothing reports a second `throws`
/// clause yet.
///
const CSTThrowsClause* findThrowsClause(const CSTList<CSTEffectClause>& effects);

/// Append to `builder` a phrase that names the declaration of `binding` in a message
/// for a person: the description of its content class, and its name when it has one,
/// as in `field 'x'`.
///
void appendDescriptionOfDeclaration(StringBuilder& builder, const DeclBinding* binding);

/// Append to `builder` a phrase that names the fact with the key `key` in a message for
/// a person, such as `the type of field 'x'`.
///
void appendDescriptionOfFact(StringBuilder& builder, const AnalysisKey& key);

/// Append to `builder` a phrase that names the reduction `reduction` in a message for
/// a person, such as `what satisfies associated type 'A' for a conformance of 'P<S>'`.
///
void appendDescriptionOfReduction(StringBuilder& builder, const Reduction& reduction);

/// Append to `builder` a phrase that says what `value` is in a message for a person,
/// such as `function 'f'`.
///
void appendDescriptionOfValue(StringBuilder& builder, const Value* value);

/// Get the member scope in which a member of what `value` refers to is looked up, or
/// null when `value` refers to nothing that has such a scope.
///
const Scope* getMemberScopeOfContainer(const Value* value);

/// Get the scope that holds the requirements of the interface of `proposition`, which
/// are the members that a term reaches through a witness of the proposition.
///
const Scope* getScopeOfRequirementsOfProposition(ValueRef<ConformanceProposition> proposition);

/// Is `type` the type of the values of an enum?
///
bool isEnumType(const Value* type);

/// Find the tuple type that gives `tuple`, a prepared term of the kind `Tuple`, a type
/// for each of its elements: `classifier`, when it is a tuple type with as many
/// elements as the tuple has. Returns a null reference for any other classifier.
///
ValueRef<TupleType> findTupleTypeThatGivesTupleItsElementTypes(
    const Value* classifier,
    const PreparedTerm& tuple);

/// Get the scope from which the names in the signature of the declaration of `binding`
/// are looked up, and the names in its initial value when the declaration is a
/// variable.
///
const Scope* getScopeOfSignature(const DeclBinding* binding);

/// Find the declaration that gives the name `name` its meaning as the name `This`,
/// for a term whose names are looked up from `scope`: the content of the innermost
/// struct, enum, interface or extension whose member scope lies around the term.
///
/// Returns null when `name` is not `This`, when no such declaration lies around the
/// term, and when a declaration with the name `This` stands in that member scope or
/// in a scope between it and the term, which is then what the name means.
///
const DeclContent* findDeclarationThatGivesNameThisItsMeaning(
    const Scope* scope,
    UnownedStringSlice name);

/// Does `path`, a path to a declaration, state generic arguments: for the declaration
/// itself, or for a declaration that the path goes through?
///
bool doesPathStateGenericArguments(const Value* path);

//
// A variable is declared by a node of one of three classes: a variable declaration, a
// program parameter declaration, or a parameter declaration. Each of the two functions
// below requires a node of one of them.
//

/// Get the type ascription of the variable `declaration`, or null when the declaration
/// states no type.
///
/// A parameter declaration always holds a type ascription, which is a missing node
/// when the source text lacks it.
///
const CSTTypeAscriptionClause* getTypeAscriptionOfVariable(const CSTNode* declaration);

/// Get the term of the initial value of the variable `declaration`, or of the default
/// value of the parameter `declaration`, or null when the declaration has none.
///
const CSTTerm* getInitialValueOfVariable(const CSTNode* declaration);

} // namespace SlangRemastered
