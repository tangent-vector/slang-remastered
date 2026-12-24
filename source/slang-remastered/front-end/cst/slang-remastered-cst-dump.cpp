// slang-remastered-cst-dump.cpp
#include "slang-remastered/front-end/cst/slang-remastered-cst-dump.h"

#include "slang-remastered/front-end/cst/slang-remastered-cst-classes.h"

//
// This file implements `dumpCSTNode`. The dump handles a node of any class in one way:
// it writes the name of the class, and then visits the fields of the node with
// `visitFields`, which passes each field to the function of `NodeDumper` for the kind of
// the field. A class that a change adds to the schema is therefore dumped without a
// change to this file.
//

namespace SlangRemastered
{

namespace
{

/// The state of one dump of a node, and of the nodes beneath it, to a string builder.
///
class NodeDumper : public CSTFieldVisitor
{
public:
    NodeDumper(const TokenList& tokenList, const CSTDumpOptions& options, StringBuilder& builder)
        : m_tokenList(tokenList), m_options(options), m_builder(builder)
    {
    }

    /// Write the dump of `node`.
    ///
    void dumpNode(const CSTNode* node)
    {
        m_builder.appendChar('(');
        m_builder.append(getCSTClassInfo(node->nodeClass).name);

        // The fields of a missing node are all empty, so we write the one word in their
        // place.
        //
        if (node->hasFlag(CSTNodeFlag::IsMissing))
        {
            m_builder.append(" missing)");
            return;
        }

        // The fields of the node are one level deeper than the node itself.
        //
        ++m_depth;
        visitFields(node, *this);
        --m_depth;
        m_builder.appendChar(')');
    }

    void visitToken(const CSTFieldInfo& field, TokenIndex token) override
    {
        // A token that the node lacks shows only when the field requires it.
        //
        if (token == kNoToken)
        {
            if (field.isOptional)
                return;
            beginField(field);
            m_builder.append("<missing>");
            return;
        }

        if (field.hasOneSpelling && !m_options.shouldShowEveryToken)
            return;
        beginField(field);
        appendSpelling(token);
    }

    void visitChild(const CSTFieldInfo& field, const CSTNode* child) override
    {
        if (child == nullptr)
            return;
        beginField(field);
        dumpNode(child);
    }

    void visitList(const CSTFieldInfo& field, CSTList<CSTNode> children) override
    {
        if (children.getCount() == 0)
            return;
        beginField(field);
        m_builder.appendChar('[');
        ++m_depth;
        for (Index index = 0; index < children.getCount(); ++index)
        {
            beginListItem(index);
            dumpNode(children[index]);
        }
        --m_depth;
        m_builder.appendChar(']');
    }

    void visitSeparatedList(const CSTFieldInfo& field, CSTSeparatedList<CSTNode> children) override
    {
        if (children.getCount() == 0)
            return;
        beginField(field);
        m_builder.appendChar('[');
        ++m_depth;
        for (Index index = 0; index < children.getCount(); ++index)
        {
            beginListItem(index);
            dumpNode(children[index]);

            // A separator stands after its node, on the line of the node.
            //
            const TokenIndex separator = children.getSeparator(index);
            if (separator == kNoToken || !m_options.shouldShowEveryToken)
                continue;
            m_builder.appendChar(' ');
            appendSpelling(separator);
        }
        --m_depth;
        m_builder.appendChar(']');
    }

    void visitSeparatedTokens(const CSTFieldInfo& field, CSTSeparatedTokens tokens) override
    {
        if (tokens.getCount() == 0)
            return;
        beginField(field);
        for (Index index = 0; index < tokens.getCount(); ++index)
        {
            const TokenIndex separator = tokens.getSeparatorBefore(index);
            if (separator != kNoToken)
                appendSpelling(separator);

            const TokenIndex item = tokens.getItem(index);
            if (item == kNoToken)
                m_builder.append("<missing>");
            else
                appendSpelling(item);
        }
    }

private:
    /// Write what stands before the value of the field `field`: the space or the line
    /// break that separates the field from what the dump holds so far, and then the
    /// name of the field and a colon.
    ///
    void beginField(const CSTFieldInfo& field)
    {
        appendSeparation();
        m_builder.append(field.name);
        m_builder.appendChar(':');
    }

    /// Write what stands before the item at `index` of a list: nothing before the first
    /// item of a list on one line, and otherwise what separates the item from what the
    /// dump holds so far.
    ///
    void beginListItem(Index index)
    {
        if (index == 0 && !m_options.shouldBreakLines)
            return;
        appendSeparation();
    }

    /// Write a space, or a line break and the indentation of the current depth.
    ///
    void appendSeparation()
    {
        if (!m_options.shouldBreakLines)
        {
            m_builder.appendChar(' ');
            return;
        }
        m_builder.appendChar('\n');
        for (Index level = 0; level < m_depth; ++level)
            m_builder.append("  ");
    }

    /// Write the spelling of the token at `token`.
    ///
    void appendSpelling(TokenIndex token)
    {
        m_builder.append(m_tokenList.tokens[token].getSpelling());
    }

    const TokenList& m_tokenList;
    const CSTDumpOptions& m_options;
    StringBuilder& m_builder;

    /// The number of levels by which the next field or list item is indented.
    ///
    Index m_depth = 0;
};

} // namespace

void dumpCSTNode(
    const CSTNode* node,
    const TokenList& tokenList,
    const CSTDumpOptions& options,
    StringBuilder& builder)
{
    NodeDumper dumper(tokenList, options, builder);
    dumper.dumpNode(node);
}

} // namespace SlangRemastered
