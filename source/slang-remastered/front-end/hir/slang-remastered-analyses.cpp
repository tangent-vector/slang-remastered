// slang-remastered-analyses.cpp
#include "slang-remastered/front-end/hir/slang-remastered-analyses.h"

//
// This file holds three separate things:
//
// - `AnalysisTables`, a dictionary from a key to the state of its entry
// - `appendKeysOfFacts`, which says which facts an analysis computes about a
//   declaration
// - The verifier behind `verifyAnalyses`, which walks the declarations beneath a
//   binding and tests, for each analysis that the schema gives the class of a
//   declaration and each key that `appendKeysOfFacts` gives, that the tables hold a
//   fact of the right form
//

namespace SlangRemastered
{

HashCode64 AnalysisKey::getHashCode() const
{
    const HashCode64 hashOfDeclaration =
        combineHash(HashCode64(analysis), HashCode64(uintptr_t(binding)));
    const HashCode64 hashOfRequirement =
        combineHash(hashOfDeclaration, HashCode64(uintptr_t(requirement)));
    return combineHash(hashOfRequirement, HashCode64(uintptr_t(impliedWitness)));
}

/// Does the analysis `analysis` compute a value, and never a body node or nothing?
///
static bool doesAnalysisComputeValue(Analysis analysis)
{
    switch (analysis)
    {
    case Analysis::Signature:
    case Analysis::ExtendedType:
    case Analysis::ConformanceTarget:
    case Analysis::Satisfaction:
        return true;

    case Analysis::Initializer:
    case Analysis::Body:
        return false;

    case Analysis::Count:
        break;
    }
    SLANG_UNREACHABLE("an analysis key names no analysis");
}

AnalysisEntryState AnalysisTables::getStateOfEntry(const AnalysisKey& key) const
{
    const Entry* entry = m_entries.tryGetValue(key);
    if (!entry)
        return AnalysisEntryState::Absent;
    return entry->state;
}

const AnalysisResult* AnalysisTables::findResult(const AnalysisKey& key) const
{
    const Entry* entry = m_entries.tryGetValue(key);
    if (!entry || entry->state != AnalysisEntryState::Complete)
        return nullptr;
    return &entry->result;
}

void AnalysisTables::beginEntry(const AnalysisKey& key)
{
    SLANG_ASSERT(key.binding);
    SLANG_ASSERT(
        doesContentClassHaveAnalysis(getLeafContent(key.binding)->contentClass, key.analysis));
    SLANG_ASSERT((key.requirement != nullptr) == (key.analysis == Analysis::Satisfaction));
    SLANG_ASSERT(!key.impliedWitness || key.analysis == Analysis::Satisfaction);
    SLANG_ASSERT(getStateOfEntry(key) == AnalysisEntryState::Absent);

    Entry entry;
    entry.state = AnalysisEntryState::Running;
    m_entries.add(key, entry);
}

void AnalysisTables::completeEntry(const AnalysisKey& key, const AnalysisResult& result)
{
    SLANG_ASSERT(!doesAnalysisComputeValue(key.analysis) || result.value);
    Entry* entry = m_entries.tryGetValue(key);
    SLANG_ASSERT(entry && entry->state == AnalysisEntryState::Running);

    entry->state = AnalysisEntryState::Complete;
    entry->result = result;
}

ConformanceKey getConformanceKeyOfWitness(const Value* witness)
{
    ConformanceKey key;
    key.statedConformance = getBindingOfPath(getPathToStatedConformance(witness));
    if (isImpliedWitness(witness))
        key.impliedWitness = witness;
    return key;
}

AnalysisKey getKeyOfSatisfaction(const ConformanceKey& conformance, const DeclBinding* requirement)
{
    AnalysisKey key;
    key.analysis = Analysis::Satisfaction;
    key.binding = conformance.statedConformance;
    key.requirement = requirement;
    key.impliedWitness = conformance.impliedWitness;
    return key;
}

void appendKeysOfFactsAboutConformance(
    const AnalysisTables& analyses,
    const ConformanceKey& conformance,
    List<AnalysisKey>& outKeys)
{
    // The facts of `Satisfaction` about a conformance are about the requirements of the
    // interface of its proposition, and only a fact says which interface that is: the
    // fact of `ConformanceTarget` about a stated conformance of the nominal type, and
    // the fact of `Signature` about the conformance requirement of the base for an
    // implied witness. Both facts name the interface in a conformance proposition. A
    // base that names no interface has no requirement to satisfy.
    //
    AnalysisKey keyOfProposition;
    keyOfProposition.analysis = Analysis::ConformanceTarget;
    keyOfProposition.binding = conformance.statedConformance;
    if (const Value* impliedWitness = conformance.impliedWitness)
    {
        SLANG_ASSERT(isImpliedWitness(impliedWitness));
        SLANG_ASSERT(
            getBindingOfPath(getPathToStatedConformance(impliedWitness)) ==
            conformance.statedConformance);
        keyOfProposition.analysis = Analysis::Signature;
        keyOfProposition.binding = getBindingOfPath(impliedWitness);
    }
    const AnalysisResult* proposition = analyses.findResult(keyOfProposition);
    if (!proposition)
        return;
    if (!isValueOfClass(proposition->value, ValueClass::ConformanceProposition))
        return;
    const DeclContent* interfaceContent =
        getContentOfPath(getInterfaceOfConformanceProposition(proposition->value));

    for (const DeclBinding* requirement : getRequirementsOfInterface(interfaceContent))
        outKeys.add(getKeyOfSatisfaction(conformance, requirement));
}

const Value* findImpliedWitnessThatFactIntroduces(
    const AnalysisTables& analyses,
    const AnalysisKey& key)
{
    if (key.analysis != Analysis::Satisfaction)
        return nullptr;
    const AnalysisResult* result = analyses.findResult(key);
    if (!result)
        return nullptr;

    // Only the fact about the conformance requirement of a base of an interface can be
    // an implied witness. It can also be another witness that the nominal type conforms
    // to the base: a path to a stated conformance of the nominal type, or an implied
    // witness that the fact with another key introduces.
    //
    const Value* satisfier = result->value;
    if (!isImpliedWitness(satisfier) || getBindingOfPath(satisfier) != key.requirement)
        return nullptr;

    // The witness that the satisfier goes through must be the witness of the key. For
    // an implied conformance, the key holds that witness. For a stated conformance of
    // the nominal type, it is the path to the conformance through the self reference of
    // the stating declaration, which `checker.md` defines: the reference with each
    // declared parameter and each witness parameter as its own generic argument. The
    // checker computes a fact about a conformance inside the stating declaration, for a
    // generic extension as for a generic nominal type declaration, so each path to that
    // conformance in the fact goes through that self reference. The binding of such a
    // path therefore identifies the path.
    //
    const Value* witnessOfSatisfier = getBaseOfPath(satisfier);
    if (key.impliedWitness)
        return witnessOfSatisfier == key.impliedWitness ? satisfier : nullptr;
    return getBindingOfPath(witnessOfSatisfier) == key.binding ? satisfier : nullptr;
}

/// Append to `outKeys` the keys that `appendKeysOfFactsAboutConformance` gives for
/// the conformance `conformance`, and directly after a key whose fact introduces an
/// implied witness, the keys that this function appends for the implied conformance
/// of that witness.
///
static void appendKeysOfFactsAboutConformanceAndThoseThatItImplies(
    const AnalysisTables& analyses,
    const ConformanceKey& conformance,
    List<AnalysisKey>& outKeys)
{
    // The walk ends, because each implied witness that a fact introduces is a longer
    // chain of references than the witness of its key, and no chain of bases goes
    // around a cycle of interfaces: the fact of `Signature` about a base that closes
    // such a cycle is the error value.
    //
    List<AnalysisKey> keysOfConformance;
    appendKeysOfFactsAboutConformance(analyses, conformance, keysOfConformance);
    for (const AnalysisKey& key : keysOfConformance)
    {
        outKeys.add(key);
        const Value* introducedWitness = findImpliedWitnessThatFactIntroduces(analyses, key);
        if (!introducedWitness)
            continue;
        ConformanceKey impliedConformance;
        impliedConformance.statedConformance = conformance.statedConformance;
        impliedConformance.impliedWitness = introducedWitness;
        appendKeysOfFactsAboutConformanceAndThoseThatItImplies(
            analyses,
            impliedConformance,
            outKeys);
    }
}

void appendKeysOfFacts(
    const AnalysisTables& analyses,
    Analysis analysis,
    const DeclBinding* binding,
    List<AnalysisKey>& outKeys)
{
    if (analysis == Analysis::Satisfaction)
    {
        ConformanceKey statedConformance;
        statedConformance.statedConformance = binding;
        appendKeysOfFactsAboutConformanceAndThoseThatItImplies(
            analyses,
            statedConformance,
            outKeys);
        return;
    }
    AnalysisKey key;
    key.analysis = analysis;
    key.binding = binding;
    outKeys.add(key);
}

namespace
{

/// The walk that verifies the facts about the declarations of one module.
///
class AnalysisVerifier
{
public:
    AnalysisVerifier(const AnalysisTables& analyses, StringBuilder& outProblem)
        : m_analyses(analyses), m_outProblem(outProblem)
    {
    }

    /// Verify the facts about the declaration of `binding`, and then about each
    /// declaration beneath it.
    ///
    bool verifyBinding(const DeclBinding* binding)
    {
        const DeclContent* leafContent = getLeafContent(binding);
        for (Index i = 0; i < Index(Analysis::Count); i++)
        {
            const Analysis analysis = Analysis(i);
            if (!doesContentClassHaveAnalysis(leafContent->contentClass, analysis))
                continue;

            // The keys of the facts of `Satisfaction` follow from other facts, and
            // `appendKeysOfFacts` appends no key that follows from a fact which the
            // tables lack. No such gap goes unnoticed:
            //
            // - The first keys follow from the fact of `ConformanceTarget`, which
            //   the loop has verified by then, because `ConformanceTarget` stands
            //   before `Satisfaction` among the analyses.
            // - The keys of an implied conformance follow from the fact of
            //   `Satisfaction` that introduces its implied witness. The key of that
            //   fact is among the keys whether or not the tables hold the fact, so
            //   the loop below reports its absence.
            // - Those keys also follow from the fact of `Signature` about the
            //   conformance requirement of the implied witness. The checker computes
            //   the fact that introduces the witness from that fact, so the tables
            //   hold it whenever they hold the other.
            //
            static_assert(Index(Analysis::ConformanceTarget) < Index(Analysis::Satisfaction));
            List<AnalysisKey> keys;
            appendKeysOfFacts(m_analyses, analysis, binding, keys);
            for (const AnalysisKey& key : keys)
            {
                const AnalysisResult* result = m_analyses.findResult(key);
                if (!result)
                    return fail(key, "has no complete entry");
                if (!verifyResult(key, leafContent, *result))
                    return false;
            }
        }

        // The declarations beneath a declaration are the bindings of the scopes that its
        // contents hold.
        //
        for (const DeclContent* content = binding->content; content;
             content = content->innerContent)
        {
            if (!verifyScope(content->parameterScope) || !verifyScope(content->memberScope))
                return false;
        }
        return true;
    }

private:
    /// Verify the facts about each declaration of `scope`, which is null when a content
    /// holds no scope of the kind that the caller passes.
    ///
    bool verifyScope(const Scope* scope)
    {
        if (!scope)
            return true;
        for (const DeclBinding* binding : scope->bindings)
        {
            if (!verifyBinding(binding))
                return false;
        }
        return true;
    }

    /// Verify `result`, the fact with the key `key`, whose declaration has the leaf
    /// content `leafContent`.
    ///
    bool verifyResult(
        const AnalysisKey& key,
        const DeclContent* leafContent,
        const AnalysisResult& result)
    {
        switch (key.analysis)
        {
        case Analysis::Signature:
            return verifySignature(key, leafContent, result.value);

        case Analysis::Initializer:
            return verifyBodyNodeOfClass(key, result.node, BodyNodeClass::Expr);

        case Analysis::Body:
            return verifyBodyNodeOfClass(key, result.node, BodyNodeClass::BlockStmt);

        case Analysis::ExtendedType:
            return verifyExtendedType(key, result.value);

        case Analysis::ConformanceTarget:
            return verifyConformanceProposition(key, result.value);

        case Analysis::Satisfaction:
            return verifySatisfaction(key, result.value);

        case Analysis::Count:
            break;
        }
        SLANG_UNREACHABLE("an analysis key names no analysis");
    }

    /// Verify `signature`, the fact of `Signature` about the declaration with the leaf
    /// content `leafContent`.
    ///
    bool verifySignature(
        const AnalysisKey& key,
        const DeclContent* leafContent,
        const Value* signature)
    {
        if (!signature)
            return fail(key, "is no value");
        switch (leafContent->contentClass)
        {
        case DeclContentClass::Func:
        case DeclContentClass::EntryPoint:
        case DeclContentClass::Constructor:
            return verifyFuncTypeOfCallable(key, leafContent, signature);

        // The fact about a witness parameter is the proposition that its constraint
        // states, and the fact about a conformance requirement is the proposition
        // that its base states, about the conforming type of the interface or about
        // an associated type.
        //
        case DeclContentClass::WitnessParam:
        case DeclContentClass::ConformanceRequirement:
            return verifyConformanceProposition(key, signature);

        // A proposition has the level of a type, and is the type of no declaration.
        //
        default:
            if (!isValueOfLevel(signature, 1))
                return fail(key, "is not a type");
            if (isValueOfClass(signature, ValueClass::ConformanceProposition))
                return fail(key, "is a proposition, and not a type");
            return true;
        }
    }

    /// Verify `extendedType`, the fact of `ExtendedType` about an extension.
    ///
    bool verifyExtendedType(const AnalysisKey& key, const Value* extendedType)
    {
        if (!extendedType)
            return fail(key, "is no value");

        // The error value stands for an extended type that the checker has reported.
        //
        if (isValueOfClass(extendedType, ValueClass::ErrorValue))
            return true;
        if (!isNominalType(extendedType))
            return fail(key, "is no nominal type");
        return true;
    }

    /// Verify `proposition`, a fact that is a conformance proposition or the error
    /// value: the fact of `ConformanceTarget` about a conformance, or the fact of
    /// `Signature` about a witness parameter or about a conformance requirement.
    ///
    bool verifyConformanceProposition(const AnalysisKey& key, const Value* proposition)
    {
        if (!proposition)
            return fail(key, "is no value");

        // The error value stands for a proposition whose base or constraint the
        // checker has reported.
        //
        if (isValueOfClass(proposition, ValueClass::ErrorValue))
            return true;
        if (!isValueOfClass(proposition, ValueClass::ConformanceProposition))
            return fail(key, "is no conformance proposition");
        return true;
    }

    /// Verify `satisfier`, the fact of `Satisfaction` about a conformance and a
    /// requirement.
    ///
    bool verifySatisfaction(const AnalysisKey& key, const Value* satisfier)
    {
        if (!satisfier)
            return fail(key, "is no value");

        // The fact is the error value when the type provides nothing for the
        // requirement, or when the checker cannot judge whether it does.
        //
        if (isValueOfClass(satisfier, ValueClass::ErrorValue))
            return true;

        // What satisfies a conformance requirement is a witness.
        //
        const DeclContentClass requirementClass = getLeafContent(key.requirement)->contentClass;
        if (requirementClass == DeclContentClass::ConformanceRequirement)
        {
            if (!isWitness(satisfier))
                return fail(key, "is no witness");
            return true;
        }

        // What satisfies an associated type is a type, which a type alias of the
        // nominal type can name, so it need not be a reference to a declaration. A
        // proposition has the level of a type, and is no type.
        //
        if (requirementClass == DeclContentClass::AssociatedType)
        {
            if (!isValueOfLevel(satisfier, 1))
                return fail(key, "is not a type");
            if (isValueOfClass(satisfier, ValueClass::ConformanceProposition))
                return fail(key, "is a proposition, and not a type");
            return true;
        }

        // What satisfies any other requirement is a member of the type.
        //
        if (!isValueOfClass(satisfier, ValueClass::Path))
            return fail(key, "is no reference to a declaration");
        return true;
    }

    /// Verify `node`, a fact that is a body node of the class `nodeClass` or nothing.
    ///
    bool verifyBodyNodeOfClass(
        const AnalysisKey& key,
        const BodyNode* node,
        BodyNodeClass nodeClass)
    {
        // A declaration without an initial value or without a body has no body node.
        //
        if (!node)
            return true;
        if (!isNodeOfClass(node, nodeClass))
            return fail(key, "is a body node of the wrong class");
        if (!verifyBodyNode(node, m_outProblem))
        {
            m_outProblem << ", in ";
            appendDescriptionOfFact(key);
            return false;
        }
        return true;
    }

    /// Verify that `funcType` is the function type of the callable with the leaf content
    /// `leafContent`.
    ///
    bool verifyFuncTypeOfCallable(
        const AnalysisKey& key,
        const DeclContent* leafContent,
        const Value* funcType)
    {
        if (!isValueOfClass(funcType, ValueClass::FuncType))
            return fail(key, "is not a function type");

        // A function that is called on an instance takes the instance as its first
        // parameter, and the declaration has no parameter for it. The declaration
        // states whether the function changes the instance, which decides the passing
        // mode of that parameter.
        //
        ConstArrayView<const Value*> paramsOfFuncType = getParamsOfFuncType(funcType);
        if (getInstanceSourceOfCallable(key.binding) == InstanceSource::Receiver)
        {
            if (paramsOfFuncType.getCount() == 0)
                return fail(key, "has no parameter for the instance");
            const PassingMode modeOfInstance = getPassingModeOfInstanceOfFunction(key.binding);
            if (getPassingModeOfFuncTypeParam(paramsOfFuncType[0]) != modeOfInstance)
                return fail(
                    key,
                    "takes the instance with another passing mode than its declaration states");
            paramsOfFuncType = paramsOfFuncType.tail(1);
        }

        const ConstArrayView<const DeclBinding*> paramBindings =
            leafContent->parameterScope->bindings;
        if (paramsOfFuncType.getCount() != paramBindings.getCount())
            return fail(key, "has another number of parameters than the declaration");

        for (Index i = 0; i < paramsOfFuncType.getCount(); i++)
        {
            AnalysisKey parameterKey;
            parameterKey.analysis = Analysis::Signature;
            parameterKey.binding = paramBindings[i];
            const AnalysisResult* parameterResult = m_analyses.findResult(parameterKey);
            const Value* typeOfParam = getTypeOfFuncTypeParam(paramsOfFuncType[i]);
            if (!parameterResult || parameterResult->value != typeOfParam)
                return fail(key, "has a parameter whose type is not the type of the parameter");
        }
        return true;
    }

    /// Append to the problem a phrase that names the fact that has the key `key`.
    ///
    void appendDescriptionOfFact(const AnalysisKey& key)
    {
        m_outProblem << "the fact of " << getNameOfAnalysis(key.analysis) << " about the "
                     << getDeclContentClassInfo(getLeafContent(key.binding)->contentClass).name;
        if (key.binding->name.getLength() != 0)
            m_outProblem << " with the name `" << key.binding->name << "`";
        if (key.requirement)
            m_outProblem << " and the requirement `" << key.requirement->name << "`";
        if (key.impliedWitness)
            m_outProblem << " of the interface of an implied witness";
    }

    /// Describe the problem `problem` with the fact that has the key `key`, and return
    /// `false`.
    ///
    bool fail(const AnalysisKey& key, const char* problem)
    {
        appendDescriptionOfFact(key);
        m_outProblem << " " << problem;
        return false;
    }

    const AnalysisTables& m_analyses;
    StringBuilder& m_outProblem;
};

} // namespace

bool verifyAnalyses(
    const DeclBinding* moduleBinding,
    const AnalysisTables& analyses,
    StringBuilder& outProblem)
{
    AnalysisVerifier verifier(analyses, outProblem);
    return verifier.verifyBinding(moduleBinding);
}

} // namespace SlangRemastered
