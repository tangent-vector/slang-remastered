// slang-remastered-cst-verifier.cpp
#include "slang-remastered/front-end/cst/slang-remastered-cst-verifier.h"

#include "slang-remastered/front-end/cst/slang-remastered-cst-classes.h"

//
// This file implements `verifySyntaxTree`. The verifier walks the tree once, from the
// root, and visits the fields of each node in their order with `visitFields`. Every
// check is a check of one field against what the schema states about the field, or a
// check of one node against the node above it, so the walk makes each check where it
// meets the field or the node. The walk stops at the first problem.
//
// The check of coverage needs a position in the token list, which the walk carries with
// it: `m_nextToken` is the index of the first token that the walk has not yet accounted
// for. When the walk meets a token, every token from `m_nextToken` up to that token has
// to lie in a skipped range, because no field that the walk visits later can hold a
// token before one that the walk has met.
//

namespace SlangRemastered
{

namespace
{

/// Walks a tree and checks the properties that `verifySyntaxTree` documents.
///
class TreeVerifier : public CSTFieldVisitor
{
public:
    TreeVerifier(const SyntaxTree& tree, StringBuilder& outProblem)
        : m_tree(tree), m_tokens(tree.tokenList->tokens), m_problem(outProblem)
    {
    }

    /// Check the whole tree. Returns `true` when the walk found no problem.
    ///
    bool verifyTree()
    {
        if (!verifySkippedRanges())
            return false;
        verifyNode(m_tree.root, nullptr);
        if (m_hasProblem)
            return false;

        // The walk has met the last token that a field holds. What remains of the token
        // list has to be skipped ranges, and no skipped range may be left over.
        //
        if (!accountForTokensBefore(m_tokens.getCount()))
            return false;
        if (m_nextSkippedRange != m_tree.skippedRanges.getCount())
        {
            m_problem << "a skipped range begins at token " << m_nextToken
                      << ", after the last token of the list";
            return false;
        }
        return true;
    }

    void visitToken(const CSTFieldInfo& field, TokenIndex token) override
    {
        if (m_hasProblem)
            return;
        if (token == kNoToken)
        {
            // A field that requires a token lacks it only where the parser found a
            // syntax error, which the flag of the node records.
            //
            if (!field.isOptional && !m_node->hasFlag(CSTNodeFlag::ContainsError))
                reportProblem(
                    field,
                    "requires a token, and the node does not have the flag ContainsError");
            return;
        }
        verifyHeldToken(field, token);
        if (m_hasProblem)
            return;

        // The token has to be one that the field accepts.
        //
        const Token& heldToken = m_tokens[token];
        if (!field.canHoldTokenOfKind(heldToken.getKind()))
        {
            reportProblem(field, "holds a token of a lexeme kind that it does not accept");
            return;
        }
        const ConstArrayView<const char*> keywords = field.getKeywords();
        if (keywords.getCount() == 0)
            return;
        for (const char* keyword : keywords)
        {
            if (heldToken.getSpelling() == UnownedStringSlice(keyword))
                return;
        }
        reportProblem(field, "holds an identifier that is not one of its keywords");
    }

    void visitChild(const CSTFieldInfo& field, const CSTNode* child) override
    {
        if (m_hasProblem)
            return;
        if (child == nullptr)
        {
            // A field that requires a child always holds one, so that code that reads a
            // tree need not test for null. The one exception is a field of a missing
            // node, all of whose fields are empty.
            //
            if (!field.isOptional && !m_node->hasFlag(CSTNodeFlag::IsMissing))
                reportProblem(
                    field,
                    "requires a child, and the node does not have the flag IsMissing");
            return;
        }
        verifyHeldNode(field, child);
    }

    void visitList(const CSTFieldInfo& field, CSTList<CSTNode> children) override
    {
        for (Index index = 0; index < children.getCount() && !m_hasProblem; ++index)
            verifyHeldNode(field, children[index]);
    }

    void visitSeparatedList(const CSTFieldInfo& field, CSTSeparatedList<CSTNode> children) override
    {
        for (Index index = 0; index < children.getCount() && !m_hasProblem; ++index)
        {
            verifyHeldNode(field, children[index]);
            if (m_hasProblem)
                return;

            // Only the last node of a well-formed list can lack its separator.
            //
            const TokenIndex separator = children.getSeparator(index);
            if (separator == kNoToken)
            {
                const bool isLast = index + 1 == children.getCount();
                if (!isLast && !m_node->hasFlag(CSTNodeFlag::ContainsError))
                    reportProblem(
                        field,
                        "lacks a separator between two nodes, and the node does not have the flag "
                        "ContainsError");
                continue;
            }
            verifySeparator(field, separator);
        }
    }

    void visitSeparatedTokens(const CSTFieldInfo& field, CSTSeparatedTokens tokens) override
    {
        for (Index index = 0; index < tokens.getCount() && !m_hasProblem; ++index)
        {
            // A separator stands before each item but the first. An item or a separator
            // that the source lacks is a syntax error.
            //
            const TokenIndex separator = tokens.getSeparatorBefore(index);
            const TokenIndex item = tokens.getItem(index);
            if (index == 0 && separator != kNoToken)
            {
                reportProblem(field, "has a separator before its first item");
                return;
            }
            const bool lacksSeparator = index > 0 && separator == kNoToken;
            if ((lacksSeparator || item == kNoToken) &&
                !m_node->hasFlag(CSTNodeFlag::ContainsError))
            {
                reportProblem(
                    field,
                    "lacks an item or a separator, and the node does not have the flag "
                    "ContainsError");
                return;
            }

            if (separator != kNoToken)
                verifySeparator(field, separator);
            if (m_hasProblem || item == kNoToken)
                continue;
            verifyHeldToken(field, item);
            if (!m_hasProblem && !field.canHoldTokenOfKind(m_tokens[item].getKind()))
                reportProblem(field, "holds an item of a lexeme kind that it does not accept");
        }
    }

private:
    /// Check the list of skipped ranges by itself: each range holds at least one token
    /// of the list, and begins after the token that follows the range before it.
    ///
    bool verifySkippedRanges()
    {
        TokenIndex firstAllowedToken = 0;
        for (const SkippedTokenRange& range : m_tree.skippedRanges)
        {
            const bool isInOrder = range.firstToken >= firstAllowedToken;
            const bool isNotEmpty = range.lastToken >= range.firstToken;
            const bool isInList = range.lastToken < m_tokens.getCount();
            if (!isInOrder || !isNotEmpty || !isInList)
            {
                m_problem << "the skipped range from token " << range.firstToken << " to token "
                          << range.lastToken
                          << " is empty, is outside the token list, or overlaps or directly "
                             "follows the range before it";
                return false;
            }
            firstAllowedToken = range.lastToken + 2;
        }
        return true;
    }

    /// Check `node`, which a field of `parent` holds, and everything beneath it.
    /// `parent` is null for the root.
    ///
    void verifyNode(const CSTNode* node, const CSTNode* parent)
    {
        // `reportProblem` describes the node whose fields the walk is visiting, so we
        // make `node` that node before the first check of it, and restore the node
        // above it when the checks of `node` are done.
        //
        const CSTNode* const outerNode = m_node;
        m_node = node;
        verifyNodeItself(parent);
        if (!m_hasProblem)
            visitFields(node, *this);
        m_node = outerNode;
    }

    /// Check the node `m_node` against `parent`, without its fields.
    ///
    void verifyNodeItself(const CSTNode* parent)
    {
        const CSTNode* const node = m_node;
        if (getCSTClassInfo(node->nodeClass).isAbstract)
        {
            reportProblem("has an abstract class as its class");
            return;
        }

        // An empty node has a last token that is one less than its first. No node has a
        // last token below that.
        //
        if (node->lastToken < node->firstToken - 1)
        {
            reportProblem("has a last token that is more than one before its first token");
            return;
        }
        if (node->hasFlag(CSTNodeFlag::IsMissing))
        {
            if (!node->hasFlag(CSTNodeFlag::ContainsError) || !node->isEmpty())
            {
                reportProblem(
                    "has the flag IsMissing, and lacks the flag ContainsError or has tokens");
                return;
            }
        }
        if (parent == nullptr)
            return;

        // The tokens of a node lie among the tokens of the node above it. For an empty
        // node the same comparison says that the node stands at a token of that node, or
        // directly after its last.
        //
        if (node->firstToken < parent->firstToken || node->lastToken > parent->lastToken)
        {
            reportProblem("has tokens outside the tokens of the node above it");
            return;
        }
        if (node->hasFlag(CSTNodeFlag::ContainsError) &&
            !parent->hasFlag(CSTNodeFlag::ContainsError))
            reportProblem("has the flag ContainsError, and the node above it does not");
    }

    /// Check a node that the field `field` of `m_node` holds, and everything beneath
    /// that node.
    ///
    void verifyHeldNode(const CSTFieldInfo& field, const CSTNode* heldNode)
    {
        if (heldNode == nullptr)
        {
            reportProblem(field, "holds a null entry in a list");
            return;
        }
        if (m_node->hasFlag(CSTNodeFlag::IsMissing))
        {
            reportProblem(field, "holds a node, and its node has the flag IsMissing");
            return;
        }
        if (!doesClassContain(field.childClass, heldNode->nodeClass))
        {
            reportProblem(
                field,
                "holds a node of a class that the class of the field does not contain");
            return;
        }
        verifyNode(heldNode, m_node);
    }

    /// Check a token that the field `field` of `m_node` holds, apart from its lexeme
    /// kind: the token lies among the tokens of the node, and the walk meets it in order.
    ///
    void verifyHeldToken(const CSTFieldInfo& field, TokenIndex token)
    {
        if (m_node->hasFlag(CSTNodeFlag::IsMissing))
        {
            reportProblem(field, "holds a token, and its node has the flag IsMissing");
            return;
        }
        if (token < m_node->firstToken || token > m_node->lastToken)
        {
            reportProblem(field, "holds a token outside the tokens of its node");
            return;
        }
        if (token < m_nextToken)
        {
            reportProblem(field, "holds a token that stands before a token of an earlier field");
            return;
        }
        if (!accountForTokensBefore(token))
            return;
        m_nextToken = token + 1;
    }

    /// Check a separator that the field `field` of `m_node` holds.
    ///
    void verifySeparator(const CSTFieldInfo& field, TokenIndex separator)
    {
        verifyHeldToken(field, separator);
        if (!m_hasProblem && m_tokens[separator].getKind() != field.separatorKind)
            reportProblem(field, "holds a separator of the wrong lexeme kind");
    }

    /// Check that the tokens from `m_nextToken` up to, but not including, `endToken`
    /// are exactly the tokens of the skipped ranges that the walk has not yet passed
    /// and that begin before `endToken`, and move `m_nextToken` to `endToken`.
    ///
    bool accountForTokensBefore(TokenIndex endToken)
    {
        while (m_nextToken < endToken)
        {
            // The token at `m_nextToken` is held by no field, so the next skipped range
            // has to begin with it, and to end before `endToken`.
            //
            const bool hasRange = m_nextSkippedRange < m_tree.skippedRanges.getCount();
            if (!hasRange || m_tree.skippedRanges[m_nextSkippedRange].firstToken != m_nextToken)
            {
                m_hasProblem = true;
                m_problem << "token " << m_nextToken
                          << " is held by no field and lies in no skipped range";
                return false;
            }
            const SkippedTokenRange range = m_tree.skippedRanges[m_nextSkippedRange];
            if (range.lastToken >= endToken)
            {
                m_hasProblem = true;
                m_problem << "token " << endToken
                          << " is held by a field and lies in a skipped range";
                return false;
            }
            m_nextToken = range.lastToken + 1;
            ++m_nextSkippedRange;
        }
        return true;
    }

    /// Record a problem with the node `m_node`.
    ///
    void reportProblem(const char* description)
    {
        m_hasProblem = true;
        m_problem << "a node of the class " << getCSTClassInfo(m_node->nodeClass).name
                  << ", with the tokens " << m_node->firstToken << " to " << m_node->lastToken
                  << ", " << description;
    }

    /// Record a problem with the field `field` of the node `m_node`.
    ///
    void reportProblem(const CSTFieldInfo& field, const char* description)
    {
        m_hasProblem = true;
        m_problem << "the field " << field.name << " of a node of the class "
                  << getCSTClassInfo(m_node->nodeClass).name << ", with the tokens "
                  << m_node->firstToken << " to " << m_node->lastToken << ", " << description;
    }

    const SyntaxTree& m_tree;
    const List<Token>& m_tokens;
    StringBuilder& m_problem;

    /// Has the walk found a problem? The walk makes no further check once it has.
    ///
    bool m_hasProblem = false;

    /// The index of the first token that the walk has not yet accounted for.
    ///
    TokenIndex m_nextToken = 0;

    /// The index of the first skipped range that the walk has not yet passed.
    ///
    Index m_nextSkippedRange = 0;

    /// The node whose fields the walk is visiting.
    ///
    const CSTNode* m_node = nullptr;
};

} // namespace

bool verifySyntaxTree(const SyntaxTree& tree, StringBuilder& outProblem)
{
    SLANG_RELEASE_ASSERT(tree.tokenList != nullptr);
    SLANG_RELEASE_ASSERT(tree.root != nullptr);
    TreeVerifier verifier(tree, outProblem);
    return verifier.verifyTree();
}

} // namespace SlangRemastered
