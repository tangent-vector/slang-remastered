// slang-remastered-checker.cpp
#include "slang-remastered/front-end/checker/slang-remastered-checker-internal.h"

//
// # Running the Analyses
//
// This file implements the part of the checker that decides when each analysis runs.
//
// A fact about one declaration can need facts about other declarations, and a
// declaration can be used before the place at which the source text writes it, so no
// single order of the declarations lets each analysis find the facts that it needs
// already computed. We therefore compute a fact when something first asks for it:
//
// - `require` is the one way to get a fact. It returns the fact from the analysis
//   tables when the tables hold it, and otherwise runs the analysis at once, stores the
//   result, and returns it.
// - A request for a fact whose analysis is running means that the fact depends on
//   itself, because the runs that have begun and not ended form a chain in which each
//   run asked for the next. `require` reports the chain, and returns the error value.
// - `checkDeclarationsOfModule` asks for every fact of every declaration, so that the
//   tables are complete when it returns, whatever the analyses asked of each other.
//
// The code of the checker keeps to four rules, which let another way of ordering the
// runs replace this one without a change to an analysis:
//
// - An analysis gets a fact through `require`, and in no other way.
// - An analysis stores nothing but its own result, which `require` writes to the tables
//   when the run ends.
// - An analysis reads nothing that another run has computed and not yet stored.
// - A run reports to a buffer of its own, and `require` passes the diagnostics of the
//   buffer on to the sink when the run ends.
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

void DiagnosticBuffer::clear()
{
    for (const Entry& entry : m_entries)
        entry.destroy(entry.diagnostic);
    m_entries.clear();
}

Checker::Checker(CompileScope& compileScope, DiagnosticSink* sink)
    : m_compileScope(compileScope), m_values(compileScope.values), m_sink(sink)
{
}

void Checker::diagnoseNotSupportedYet(
    const CheckContext& context,
    const char* construct,
    SourceRange range)
{
    diagnose(context, Diagnostics::NotSupportedYet{.construct = construct, .location = range});
}

// ## Requests
//

AnalysisResult Checker::require(
    AnalysisRun* requester,
    Analysis analysis,
    const DeclBinding* binding)
{
    AnalysisKey key;
    key.analysis = analysis;
    key.binding = binding;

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
    // variables of the calls of `require` that are in progress, and `requester` links
    // each of them to the one that asked for it.
    //
    AnalysisRun run;
    run.key = key;
    run.requester = requester;

    tables.beginEntry(key);
    const AnalysisResult result = runAnalysis(run);
    tables.completeEntry(key, result);
    run.diagnostics.flushTo(m_sink);
    return result;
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

    case Analysis::Count:
        break;
    }
    SLANG_UNREACHABLE("an analysis key names no analysis");
}

/// Report that the fact with the key `key` depends on itself, unless a diagnostic has
/// already reported it.
///
/// `requester` is the run that asked for the fact while the analysis of the fact was
/// running.
///
void Checker::reportCycle(AnalysisRun* requester, const AnalysisKey& key)
{
    // The run of the fact is `requester` or one of the runs that lead to it: an
    // analysis runs only inside the call of `require` that began it, and that call has
    // not returned.
    //
    List<AnalysisRun*> runsOfCycle;
    AnalysisRun* runOfFact = requester;
    while (runOfFact && !(runOfFact->key == key))
    {
        runsOfCycle.add(runOfFact);
        runOfFact = runOfFact->requester;
    }
    SLANG_ASSERT(runOfFact);
    runsOfCycle.add(runOfFact);

    // Each request for the fact from inside the cycle arrives here. One diagnostic says
    // all that there is to say about the cycle.
    //
    if (runOfFact->hasReportedCycle)
        return;
    runOfFact->hasReportedCycle = true;

    StringBuilder fact;
    appendDescriptionOfFact(fact, key);
    Diagnostics::CyclicDependency diagnostic{
        .fact = fact.produceString(),
        .decl = getRangeToReport(key.binding)};

    // A fact that asked for itself directly has a cycle of one run, and the message of
    // the diagnostic already says everything about it.
    //
    const Index runCount = runsOfCycle.getCount();
    if (runCount == 1)
    {
        requester->diagnostics.add(diagnostic);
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
    requester->diagnostics.add(diagnostic);
}

void appendDescriptionOfFact(StringBuilder& builder, const AnalysisKey& key)
{
    const DeclContentClass contentClass = getLeafContent(key.binding)->contentClass;

    // The fact of `Signature` has a name of its own for each kind of declaration, which
    // follows what the schema says that the analysis computes.
    //
    switch (key.analysis)
    {
    case Analysis::Signature:
        if (contentClass == DeclContentClass::TypeAlias)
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

    case Analysis::Count:
        SLANG_UNREACHABLE("an analysis key names no analysis");
    }

    builder << getDeclContentClassInfo(contentClass).description;
    if (key.binding->name.getLength() != 0)
        builder << " '" << key.binding->name << "'";

    if (key.analysis == Analysis::Signature && contentClass == DeclContentClass::TypeAlias)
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
        if (doesContentClassHaveAnalysis(leafClass, analysis))
            require(nullptr, analysis, binding);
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
