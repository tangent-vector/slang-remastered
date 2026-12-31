// slang-remastered-decl-dump.cpp
#include "slang-remastered/front-end/hir/slang-remastered-decl-dump.h"

//
// This file implements the dump of the declarations of a module. The dump is one walk
// over a binding, the scopes of its content, and the bindings of those scopes, which
// writes each part as the walk reaches it.
//

namespace SlangRemastered
{

namespace
{

/// The walk that writes the dump of one binding.
///
class DeclDumper
{
public:
    DeclDumper(const DeclDumpOptions& options, StringBuilder& builder)
        : m_options(options), m_builder(builder)
    {
    }

    /// Write the dump of `binding`, which is `depth` scopes beneath the binding that the
    /// dump began with.
    ///
    void dumpBinding(const DeclBinding* binding, Index depth)
    {
        m_builder << "(";
        dumpContent(binding->content, binding->name, depth);
        m_builder << ")";
    }

private:
    /// Write the dump of `content`, without the parentheses around it.
    ///
    /// `name` is the name of the binding of `content` when `content` is the content of
    /// that binding, and it is empty for the content that a generic content wraps.
    /// `depth` is the depth of the binding of `content`.
    ///
    void dumpContent(const DeclContent* content, UnownedStringSlice name, Index depth)
    {
        m_builder << getDeclContentClassInfo(content->contentClass).name;
        if (name.getLength() != 0)
            m_builder << " name:" << name;
        dumpFacts(content);
        dumpScope("parameters", content->parameterScope, depth);
        dumpScope("members", content->memberScope, depth);

        // The name of a generic declaration stands with its generic content, so the
        // content that it wraps is written without one.
        //
        if (content->innerContent)
        {
            m_builder << " inner:(";
            dumpContent(content->innerContent, UnownedStringSlice(), depth);
            m_builder << ")";
        }
    }

    /// Write the facts about the declaration of `content` that the analysis tables of
    /// the options hold.
    ///
    void dumpFacts(const DeclContent* content)
    {
        if (!m_options.analyses)
            return;

        // The schema gives an analysis to the class of the leaf content of a
        // declaration, so the facts of a generic declaration stand with the content that
        // its generic content wraps.
        //
        for (Index i = 0; i < Index(Analysis::Count); i++)
        {
            const Analysis analysis = Analysis(i);
            if (!doesContentClassHaveAnalysis(content->contentClass, analysis))
                continue;

            // An analysis with several facts about a declaration, as `Satisfaction`
            // has one for each requirement, gets one mark for each fact, in the order
            // in which `appendKeysOfFacts` gives their keys.
            //
            List<AnalysisKey> keys;
            appendKeysOfFacts(*m_options.analyses, analysis, content->binding, keys);
            for (const AnalysisKey& key : keys)
                dumpFact(key);
        }
    }

    /// Write the fact with the key `key`, when the analysis tables of the options hold
    /// it.
    ///
    void dumpFact(const AnalysisKey& key)
    {
        const AnalysisResult* result = m_options.analyses->findResult(key);
        if (!result)
            return;

        // A fact is a value, a body node, or nothing, and a fact that is nothing leaves
        // no mark. Both have spaces and parentheses of their own, so braces mark where
        // a fact begins and ends.
        //
        if (!result->value && !result->node)
            return;
        m_builder << " " << getNameOfAnalysis(key.analysis) << ":{";
        if (result->value)
            appendValue(m_builder, result->value);
        else
            appendBodyNode(m_builder, result->node);
        m_builder << "}";
    }

    /// Write the part of the dump of a content for its scope `scope`, with the label
    /// `label`. `scope` is null when the content has no such scope, and `depth` is the
    /// depth of the binding of the content.
    ///
    void dumpScope(const char* label, const Scope* scope, Index depth)
    {
        // A scope without bindings leaves no mark, as a scope that the content lacks
        // does: the class of the content says which scopes it has.
        //
        if (!scope || scope->bindings.getCount() == 0)
            return;

        m_builder << " " << label << ":[";
        bool isFirstBinding = true;
        for (const DeclBinding* binding : scope->bindings)
        {
            // Each binding begins a line when the dump breaks lines, and follows a
            // space otherwise.
            //
            if (m_options.shouldBreakLines)
            {
                m_builder << "\n";
                for (Index i = 0; i <= depth; i++)
                    m_builder << "  ";
            }
            else if (!isFirstBinding)
            {
                m_builder << " ";
            }
            isFirstBinding = false;
            dumpBinding(binding, depth + 1);
        }
        m_builder << "]";
    }

    const DeclDumpOptions& m_options;
    StringBuilder& m_builder;
};

} // namespace

void dumpDeclBinding(
    const DeclBinding* binding,
    const DeclDumpOptions& options,
    StringBuilder& builder)
{
    DeclDumper dumper(options, builder);
    dumper.dumpBinding(binding, 0);
}

} // namespace SlangRemastered
