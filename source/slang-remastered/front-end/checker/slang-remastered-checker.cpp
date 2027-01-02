// slang-remastered-checker.cpp
#include "slang-remastered/front-end/checker/slang-remastered-checker-internal.h"

//
// # Running the Analyses
//
// This file implements the part of the checker that decides when each analysis runs.
// The section "How the analyses run" of `checker.md` describes the approach: a fact is
// computed when something first asks for it, a fact that depends on itself is reported,
// and the code of an analysis keeps to four rules that let another way of ordering the
// runs replace this one. The file has three parts:
//
// - `requireFact` gets a fact, and runs its analysis first when the analysis tables do
//   not hold the fact yet.
// - `reportCycle` reports a fact that depends on itself.
// - `checkDeclarationsOfModule` asks for every fact of every declaration of a module.
//

namespace SlangRemastered
{

DiagnosticBuffer::~DiagnosticBuffer()
{
    clear();
}

void DiagnosticBuffer::flushTo(DiagnosticSink* sink)
{
    for (const Entry& entry : m_entries)
        entry.report(entry.diagnostic, sink);
    clear();
}

DiagnosticBuffer::DiagnosticBuffer(DiagnosticBuffer&& other)
{
    takeAllFrom(other);
}

DiagnosticBuffer& DiagnosticBuffer::operator=(DiagnosticBuffer&& other)
{
    clear();
    takeAllFrom(other);
    return *this;
}

void DiagnosticBuffer::takeAllFrom(DiagnosticBuffer& other)
{
    for (const Entry& entry : other.m_entries)
        m_entries.add(entry);
    other.m_entries.clear();
}

void DiagnosticBuffer::clear()
{
    for (const Entry& entry : m_entries)
        entry.destroy(entry.diagnostic);
    m_entries.clear();
}

bool DiagnosticBuffer::holdsError() const
{
    for (const Entry& entry : m_entries)
    {
        if (entry.severity >= Severity::Error)
            return true;
    }
    return false;
}

void UniverseContents::takeAllFrom(UniverseContents& other)
{
    diagnostics.takeAllFrom(other.diagnostics);
    keysOfReportedCycles.addRange(other.keysOfReportedCycles);
    other.keysOfReportedCycles.clear();
    reportedReductionsWithoutResult.addRange(other.reportedReductionsWithoutResult);
    other.reportedReductionsWithoutResult.clear();
    reportedExtensionApplications.addRange(other.reportedExtensionApplications);
    other.reportedExtensionApplications.clear();

    // The report of too many extension applications holds once either universe holds
    // it.
    //
    if (other.hasReportedTooManyExtensionApplications)
        hasReportedTooManyExtensionApplications = true;
    other.hasReportedTooManyExtensionApplications = false;
}

Universe::Universe(const CheckContext& context)
    : m_run(*context.run)
{
    m_contents.outer = m_run.contentsOfCurrentUniverse;
    m_run.contentsOfCurrentUniverse = &m_contents;
}

Universe::~Universe()
{
    if (!m_hasRunLeft)
        leave();
}

bool Universe::hasReportedError() const
{
    return m_contents.diagnostics.holdsError();
}

bool Universe::hasReported() const
{
    return m_contents.diagnostics.getCount() != 0;
}

bool Universe::isCurrent() const
{
    return m_run.contentsOfCurrentUniverse == &m_contents;
}

void Universe::leave()
{
    SLANG_ASSERT(!m_hasRunLeft);
    SLANG_ASSERT(m_run.contentsOfCurrentUniverse == &m_contents);
    m_run.contentsOfCurrentUniverse = m_contents.outer;
    m_contents.outer = nullptr;
    m_hasRunLeft = true;
}

void Universe::commit()
{
    leave();
    m_run.contentsOfCurrentUniverse->takeAllFrom(m_contents);
}

UniverseContents Universe::leaveAndTakeContents()
{
    leave();
    return _Move(m_contents);
}

void commitContentsOfUniverse(const CheckContext& context, UniverseContents& contents)
{
    context.run->contentsOfCurrentUniverse->takeAllFrom(contents);
}

/// Has `run` reported that the fact with the key `key` depends on itself, in its
/// current universe or in a universe around that one?
///
static bool hasRunReportedCycle(const AnalysisRun& run, const AnalysisKey& key)
{
    for (const UniverseContents* universe = run.contentsOfCurrentUniverse; universe;
         universe = universe->outer)
    {
        if (universe->keysOfReportedCycles.contains(key))
            return true;
    }
    return false;
}

Checker::Checker(CompileScope& compileScope, DiagnosticSink* sink)
    : m_compileScope(compileScope), m_values(compileScope.values), m_sink(sink)
{
}

void Checker::diagnoseNotSupportedYet(
    const CheckContext& context,
    const String& construct,
    SourceRange range)
{
    diagnose(context, Diagnostics::NotSupportedYet{.construct = construct, .location = range});
}

// ## Requests
//

AnalysisResult Checker::requireFact(
    AnalysisRun* requester,
    Analysis analysis,
    const DeclBinding* binding)
{
    SLANG_ASSERT(analysis != Analysis::Satisfaction);
    AnalysisKey key;
    key.analysis = analysis;
    key.binding = binding;
    return requireFact(requester, key);
}

AnalysisResult Checker::requireFact(AnalysisRun* requester, const AnalysisKey& key)
{
    AnalysisTables& tables = m_compileScope.analyses;
    switch (tables.getStateOfEntry(key))
    {
    case AnalysisEntryState::Complete:
        return *tables.findResult(key);

    // The analysis of the fact is one of the runs that lead to this request, so it
    // cannot give a result. The error value stands for the fact in whatever the
    // requester builds from it.
    //
    case AnalysisEntryState::Running:
        {
            reportCycle(requester, key);
            AnalysisResult result;
            result.value = m_values.getErrorValue();
            return result;
        }

    case AnalysisEntryState::Absent:
        break;
    }

    // The run of the analysis is a local variable, because the run ends before this
    // call returns. The runs that have begun and not ended are therefore the local
    // variables of the calls of `requireFact` that are in progress, and `requester`
    // links each of them to the one that asked for it.
    //
    AnalysisRun run;
    run.key = key;
    run.requester = requester;

    tables.beginEntry(key);
    const AnalysisResult result = runAnalysis(run);
    tables.completeEntry(key, result);
    SLANG_ASSERT(run.contentsOfCurrentUniverse == &run.contentsOfOutermostUniverse);

    // What the outermost universe of the run holds stands from here on: the sink takes
    // its diagnostics, and the checker takes the records of them, for the runs that
    // follow.
    //
    run.contentsOfOutermostUniverse.diagnostics.flushTo(m_sink);
    keepRecordsOfReportsOfEndedRun(run.contentsOfOutermostUniverse);
    return result;
}

void Checker::keepRecordsOfReportsOfEndedRun(UniverseContents& contentsOfOutermostUniverse)
{
    m_reductionsWithoutResult.addRange(contentsOfOutermostUniverse.reportedReductionsWithoutResult);
    m_reportedExtensionApplications.addRange(
        contentsOfOutermostUniverse.reportedExtensionApplications);

    // The report of too many extension applications stands once any run has made it.
    //
    if (contentsOfOutermostUniverse.hasReportedTooManyExtensionApplications)
        m_hasReportedTooManyExtensionApplications = true;
}

AnalysisResult Checker::runAnalysis(AnalysisRun& run)
{
    switch (run.key.analysis)
    {
    case Analysis::Signature:
        return computeSignature(run);

    case Analysis::Initializer:
        return computeInitializer(run);

    case Analysis::Body:
        return computeBody(run);

    case Analysis::ExtendedType:
        return computeExtendedType(run);

    case Analysis::ConformanceTarget:
        return computeConformanceTarget(run);

    case Analysis::Satisfaction:
        return computeSatisfaction(run);

    case Analysis::Count:
        break;
    }
    SLANG_UNREACHABLE("an analysis key names no analysis");
}

/// Report that the fact with the key `key` depends on itself, unless the checker has
/// already reported the same cycle.
///
/// `requester` is the run that asked for the fact while the analysis of the fact was
/// running.
///
void Checker::reportCycle(AnalysisRun* requester, const AnalysisKey& key)
{
    // A cycle is the chain of runs from the run of the fact to the requester. A run
    // can ask for one fact several times, and each request closes the same chain, so
    // we report the cycle for the first of them only. Another run that asks for the
    // fact closes another chain, which is another cycle.
    //
    SLANG_ASSERT(requester);
    if (hasRunReportedCycle(*requester, key))
        return;
    requester->contentsOfCurrentUniverse->keysOfReportedCycles.add(key);

    // The run of the fact is `requester` or one of the runs that lead to it: an
    // analysis runs only inside the call of `requireFact` that began it, and that call
    // has not returned.
    //
    List<AnalysisRun*> runsOfCycle;
    AnalysisRun* runOfFact = requester;
    SLANG_ASSERT(runOfFact);
    while (!(runOfFact->key == key))
    {
        runsOfCycle.add(runOfFact);
        runOfFact = runOfFact->requester;
        SLANG_ASSERT(runOfFact);
    }
    runsOfCycle.add(runOfFact);

    StringBuilder fact;
    appendDescriptionOfFact(fact, key);
    Diagnostics::CyclicDependency diagnostic{
        .fact = fact.produceString(),
        .decl = getRangeToReport(key.binding)};

    // When the run of the fact asked for the fact itself, the cycle has one run, and
    // the message of the diagnostic already says everything about it.
    //
    const Index runCount = runsOfCycle.getCount();
    if (runCount == 1)
    {
        requester->contentsOfCurrentUniverse->diagnostics.add(diagnostic);
        return;
    }

    // The notes walk the cycle in the order of the requests: from the fact itself to
    // the run that asked for it again. `runsOfCycle` holds the runs in the reverse of
    // that order.
    //
    for (Index i = runCount - 1; i >= 0; i--)
    {
        const AnalysisKey& dependentKey = runsOfCycle[i]->key;
        const AnalysisKey& neededKey = i > 0 ? runsOfCycle[i - 1]->key : key;

        StringBuilder dependentFact;
        appendDescriptionOfFact(dependentFact, dependentKey);
        StringBuilder neededFact;
        appendDescriptionOfFact(neededFact, neededKey);
        diagnostic.dependencies.add(Diagnostics::CyclicDependency::Dependency{
            .dependentFact = dependentFact.produceString(),
            .neededFact = neededFact.produceString(),
            .dependent = getRangeToReport(dependentKey.binding)});
    }
    requester->contentsOfCurrentUniverse->diagnostics.add(diagnostic);
}

void appendDescriptionOfDeclaration(StringBuilder& builder, const DeclBinding* binding)
{
    builder << getDeclContentClassInfo(getLeafContent(binding)->contentClass).description;
    if (binding->name.getLength() != 0)
        builder << " '" << binding->name << "'";
}

/// Append to `builder` a phrase that names what satisfies the requirement of
/// `requirement`, without the conformance that it satisfies the requirement for, as in
/// `what satisfies associated type 'A'`.
///
static void appendDescriptionOfSatisfier(StringBuilder& builder, const DeclBinding* requirement)
{
    builder << "what satisfies ";
    if (requirement->content->contentClass == DeclContentClass::ConformanceRequirement)
    {
        builder << "a base of ";
        appendDescriptionOfDeclaration(
            builder,
            getDeclarationThatStatesConformanceRequirement(requirement));
        return;
    }
    appendDescriptionOfDeclaration(builder, requirement);
}

/// Append to `builder` a phrase that names the stating declaration of the conformance
/// of `conformance`: the kind and the name of a nominal type declaration, as in `struct
/// 'S'`, and `an extension` for an extension, which has no name.
///
static void appendDescriptionOfDeclarationThatStatesConformance(
    StringBuilder& builder,
    const DeclBinding* conformance)
{
    const DeclBinding* declaration = conformance->scope->owner->binding;
    if (getLeafContent(declaration)->contentClass == DeclContentClass::Extension)
    {
        builder << "an extension";
        return;
    }
    appendDescriptionOfDeclaration(builder, declaration);
}

void appendDescriptionOfReduction(StringBuilder& builder, const Reduction& reduction)
{
    appendDescriptionOfSatisfier(builder, reduction.requirement);

    // A reduction is about a conformance at generic arguments. For a stated conformance
    // of a nominal type, the path to the conformance goes through the nominal type at
    // those arguments, and the phrase names that type, where the phrase for the fact of
    // `Satisfaction` names the stating declaration of the conformance. The path to a
    // conformance that an extension states goes through the extension, which has no
    // name. The extended type of the extension could stand for it, but that type is a
    // fact in the tables of the checker, and this function has the reduction alone,
    // which holds values and bindings.
    //
    const Value* pathToStatedConformance =
        getPathToStatedConformance(reduction.witnessOfConformance);
    const DeclBinding* statedConformance = getBindingOfPath(pathToStatedConformance);
    if (statedConformance->scope->owner->contentClass == DeclContentClass::Extension)
    {
        builder << " for a conformance that an extension states";
        return;
    }
    builder << " for a conformance of '";
    appendValue(builder, getBaseOfPath(pathToStatedConformance));
    builder << "'";
}

/// Is the fact of `key` the type that a type alias names: the fact of `Signature` about
/// a type alias?
///
static bool isFactTypeOfTypeAlias(const AnalysisKey& key)
{
    if (key.analysis != Analysis::Signature)
        return false;
    return getLeafContent(key.binding)->contentClass == DeclContentClass::TypeAlias;
}

void appendDescriptionOfFact(StringBuilder& builder, const AnalysisKey& key)
{
    const DeclContentClass contentClass = getLeafContent(key.binding)->contentClass;
    const bool isTypeOfTypeAlias = isFactTypeOfTypeAlias(key);

    // The phrase for the fact of `Signature` follows what the schema says that the
    // analysis computes: the proposition of a witness parameter or of a conformance
    // requirement, the type that a type alias names, the element type of a subscript,
    // the signature of a callable, and the type of any other declaration.
    //
    switch (key.analysis)
    {
    case Analysis::Signature:
        // A witness parameter has no name, so the phrase for the fact about one names
        // the declaration that gives rise to it. The self witness parameter of an
        // interface is named by the interface: "the conformance of a type to interface
        // 'I'". The witness parameter of a constraint is named by what states the
        // constraint: a `where` clause of a declaration, as in "the constraint of a
        // `where` clause of function 'f'", or a type parameter, as in "the constraint
        // of generic type parameter 'T'".
        //
        if (contentClass == DeclContentClass::WitnessParam)
        {
            if (isSelfWitnessParam(key.binding))
            {
                builder << "the conformance of a type to ";
                appendDescriptionOfDeclaration(builder, key.binding->scope->owner->binding);
                return;
            }
            if (isWitnessParamOfWhereClause(key.binding))
            {
                builder << "the constraint of a `where` clause of ";
                appendDescriptionOfDeclaration(builder, key.binding->scope->owner->binding);
                return;
            }
            builder << "the constraint of ";
            appendDescriptionOfDeclaration(builder, getTypeParamOfWitnessParam(key.binding));
            return;
        }

        // A conformance requirement has no name either, so the phrase names the
        // declaration whose base states it, an interface or an associated type:
        // "what a base of interface 'I' states", or "what a base of associated type
        // 'A' states".
        //
        if (contentClass == DeclContentClass::ConformanceRequirement)
        {
            builder << "what a base of ";
            appendDescriptionOfDeclaration(
                builder,
                getDeclarationThatStatesConformanceRequirement(key.binding));
            builder << " states";
            return;
        }

        // Among the declarations that have a fact of `Signature`, a callable is one
        // with a parameter scope. A subscript has a parameter scope as well, which is
        // why the test for a subscript comes first. An interface has one too, for its
        // conforming type and its self witness parameter, and has no fact of
        // `Signature`.
        //
        if (isTypeOfTypeAlias)
            builder << "the type that ";
        else if (contentClass == DeclContentClass::Subscript)
            builder << "the element type of ";
        else if (getDeclContentClassInfo(contentClass).hasParameterScope)
            builder << "the signature of ";
        else
            builder << "the type of ";
        break;

    case Analysis::Initializer:
        builder << "the initial value of ";
        break;

    case Analysis::Body:
        builder << "the body of ";
        break;

    // An extension has no name, and the only other way to identify one in a phrase is
    // by its extended type, which is what this fact computes. The phrase for the fact
    // therefore names no declaration.
    //
    case Analysis::ExtendedType:
        builder << "the type that an extension extends";
        return;

    // A conformance has no name, so the phrase for a fact about one names the stating
    // declaration of the conformance. The fact of `ConformanceTarget` is the
    // proposition that a base of that declaration states: "what a base of struct 'S'
    // states", or "what a base of an extension states".
    //
    case Analysis::ConformanceTarget:
        builder << "what a base of ";
        appendDescriptionOfDeclarationThatStatesConformance(builder, key.binding);
        builder << " states";
        return;

    // A cycle can hold the fact of `Satisfaction` about an associated type. The type
    // alias that satisfies the associated type can name the associated type itself,
    // as the conformance that is being checked gives it, and the fact then asks for
    // itself. A cycle can hold the fact about a conformance requirement of that
    // associated type in the same way. A conformance requirement has no name, so the
    // phrase for the fact about one names the declaration whose base states it, an
    // interface or an associated type, as in "what satisfies a base of associated
    // type 'A' for a conformance of struct 'S'".
    //
    case Analysis::Satisfaction:
        appendDescriptionOfSatisfier(builder, key.requirement);
        builder << " for a conformance of ";
        appendDescriptionOfDeclarationThatStatesConformance(builder, key.binding);
        return;

    case Analysis::Count:
        SLANG_UNREACHABLE("an analysis key names no analysis");
    }

    appendDescriptionOfDeclaration(builder, key.binding);

    // The phrase for a type alias ends after the declaration: "the type that type alias
    // 'A' names".
    //
    if (isTypeOfTypeAlias)
        builder << " names";
}

// ## Checking a Module
//

void Checker::checkDeclarationsOfModule(const DeclBinding* moduleBinding)
{
    m_moduleBinding = moduleBinding;
    checkDeclaration(moduleBinding);
}

/// Ask for every fact about the declaration of `binding`, and then about each
/// declaration beneath it.
///
void Checker::checkDeclaration(const DeclBinding* binding)
{
    const DeclContentClass leafClass = getLeafContent(binding)->contentClass;
    for (Index i = 0; i < Index(Analysis::Count); i++)
    {
        const Analysis analysis = Analysis(i);
        if (!doesContentClassHaveAnalysis(leafClass, analysis))
            continue;

        // The keys of the facts of an analysis can follow from a fact of an earlier
        // analysis about the declaration, which is complete by now: the requirements
        // that the facts of `Satisfaction` are about are those of the interface in
        // the fact of `ConformanceTarget`. They can also follow from a fact of the
        // analysis itself: a fact of `Satisfaction` can introduce an implied witness,
        // and further facts are then about the requirements of its interface. We
        // therefore ask for the keys again until the facts that we asked for add no
        // key. A request for a fact that is complete costs one lookup.
        //
        static_assert(Index(Analysis::ConformanceTarget) < Index(Analysis::Satisfaction));
        Index countOfKeysWithFacts = 0;
        for (;;)
        {
            List<AnalysisKey> keys;
            appendKeysOfFacts(m_compileScope.analyses, analysis, binding, keys);
            if (keys.getCount() == countOfKeysWithFacts)
                break;
            for (const AnalysisKey& key : keys)
                requireFact(nullptr, key);
            countOfKeysWithFacts = keys.getCount();
        }
    }

    // The declarations beneath a declaration are the bindings of the scopes that its
    // contents hold: the generic parameters of a generic content, and the parameters
    // and the members of the leaf content.
    //
    for (const DeclContent* content = binding->content; content; content = content->innerContent)
    {
        checkDeclarationsOfScope(content->parameterScope);
        checkDeclarationsOfScope(content->memberScope);
    }
}

/// Ask for every fact about each declaration of `scope`, which is null when a content
/// holds no scope of the kind that the caller passes.
///
void Checker::checkDeclarationsOfScope(const Scope* scope)
{
    if (!scope)
        return;
    for (const DeclBinding* binding : scope->bindings)
        checkDeclaration(binding);
}

void checkDeclarations(
    CompileScope& compileScope,
    const DeclBinding* moduleBinding,
    DiagnosticSink* sink)
{
    Checker checker(compileScope, sink);
    checker.checkDeclarationsOfModule(moduleBinding);
}

} // namespace SlangRemastered
