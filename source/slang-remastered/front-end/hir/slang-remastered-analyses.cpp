// slang-remastered-analyses.cpp
#include "slang-remastered/front-end/hir/slang-remastered-analyses.h"

namespace SlangRemastered
{

namespace
{

/// The size of each block of memory that the arena of a compile scope takes from the
/// heap. A declaration or a value is far smaller than a block.
///
const size_t kCompileScopeArenaBlockSize = 64 * 1024;

} // namespace

HashCode64 AnalysisKey::getHashCode() const
{
    return combineHash(HashCode64(analysis), HashCode64(uintptr_t(binding)));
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
    SLANG_ASSERT(getStateOfEntry(key) == AnalysisEntryState::Absent);

    Entry entry;
    entry.state = AnalysisEntryState::Running;
    m_entries.add(key, entry);
}

void AnalysisTables::completeEntry(const AnalysisKey& key, const AnalysisResult& result)
{
    SLANG_ASSERT(result.value);
    Entry* entry = m_entries.tryGetValue(key);
    SLANG_ASSERT(entry && entry->state == AnalysisEntryState::Running);

    entry->state = AnalysisEntryState::Complete;
    entry->result = result;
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

            AnalysisKey key;
            key.analysis = analysis;
            key.binding = binding;
            const AnalysisResult* result = m_analyses.findResult(key);
            if (!result)
                return fail(key, "has no complete entry");
            if (!verifyResult(key, leafContent, *result))
                return false;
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
        SLANG_ASSERT(key.analysis == Analysis::Signature);
        switch (leafContent->contentClass)
        {
        case DeclContentClass::Func:
        case DeclContentClass::EntryPoint:
        case DeclContentClass::Constructor:
            return verifyFuncTypeOfCallable(key, leafContent, result.value);

        default:
            if (!isValueOfLevel(result.value, 1))
                return fail(key, "is not a type");
            return true;
        }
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

        const ConstArrayView<const Value*> params = getParamsOfFuncType(funcType);
        const ConstArrayView<const DeclBinding*> parameters = leafContent->parameterScope->bindings;
        if (params.getCount() != parameters.getCount())
            return fail(key, "has another number of parameters than the declaration");

        for (Index i = 0; i < params.getCount(); i++)
        {
            AnalysisKey parameterKey;
            parameterKey.analysis = Analysis::Signature;
            parameterKey.binding = parameters[i];
            const AnalysisResult* parameterResult = m_analyses.findResult(parameterKey);
            if (!parameterResult || parameterResult->value != getTypeOfFuncTypeParam(params[i]))
                return fail(key, "has a parameter whose type is not the type of the parameter");
        }
        return true;
    }

    /// Describe the problem `problem` with the fact that has the key `key`, and return
    /// `false`.
    ///
    bool fail(const AnalysisKey& key, const char* problem)
    {
        m_outProblem << "the fact of " << getNameOfAnalysis(key.analysis) << " about the "
                     << getDeclContentClassInfo(getLeafContent(key.binding)->contentClass).name;
        if (key.binding->name.getLength() != 0)
            m_outProblem << " with the name `" << key.binding->name << "`";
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

CompileScope::CompileScope()
    : arena(kCompileScopeArenaBlockSize), values(arena)
{
}

} // namespace SlangRemastered
