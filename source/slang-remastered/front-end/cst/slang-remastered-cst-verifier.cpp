// slang-remastered-cst-verifier.cpp
#include "slang-remastered/front-end/cst/slang-remastered-cst-verifier.h"

#include "slang-remastered/front-end/cst/slang-remastered-cst-classes.h"

//
// This file implements `verifySyntaxTree`. The verifier walks the tree once, from the
// root, and visits the fields of each node in their order with `visitFields`. It
// checks a field against what the schema states about the field where the walk meets
// the field, and it checks a node, by itself and against the node above it, where the
// walk meets the node. Before the walk it checks the list of skipped ranges by itself.
// The verifier stops at the first problem.
//
// The checks of coverage and of the tokens of a node need a position in the token list,
// which the walk carries with it: `m_nextToken` is the index of the first token that
// the walk has not yet accounted for. The walk accounts for a token in one of two ways.
// It meets the token in a field, or it passes the token as a skipped token, at one of
// three places:
//
// - Before a token that a field holds. No field that the walk visits later can hold a
//   token before one that the walk has met, so every token from `m_nextToken` up to
//   that token has to be skipped.
// - Before the first token of a node that has tokens. The tokens of a node begin with
//   its first token, so the tokens before it are tokens of the node above.
// - After the last field of a node that has tokens. The tokens of a node run to its
//   last token, so the tokens up to that one that no field held have to be skipped.
//
// The second and the third place make the walk check the first and the last token of
// each node against what the node holds: a node whose range is too wide holds a token
// that is neither in a field nor skipped, and a node that overlaps the node before it
// begins before `m_nextToken`.
//

namespace SlangRemastered
{

namespace
{

/// The state of one walk of a tree that checks the properties that `verifySyntaxTree`
/// documents. An object is used for one call of `verifyTree`.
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

        // The root holds every token of the list. The checks of the walk compare the
        // tokens of each other node with the tokens of the node above it, so they keep
        // every token index of the tree inside the list once the root is known to.
        //
        const CSTNode* root = m_tree.root;
        if (root->firstToken != 0 || root->lastToken != m_tokens.getCount() - 1)
        {
            m_problem << "the root has the tokens " << root->firstToken << " to " << root->lastToken
                      << ", and the token list has the tokens 0 to " << m_tokens.getCount() - 1;
            return false;
        }
        verifyNode(root, nullptr);
        if (m_hasProblem)
            return false;

        // The walk has accounted for every token up to the last token of the root,
        // which is the last of the list. Each token of a skipped range was passed as a
        // skipped token, because the walk reports a skipped token that a field holds.
        //
        SLANG_ASSERT(m_nextToken == m_tokens.getCount());
        SLANG_ASSERT(m_nextSkippedRange == m_tree.skippedRanges.getCount());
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
        noteThatFieldHoldsSomething(field);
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
        noteThatFieldHoldsSomething(field);
        verifyHeldNode(field, child);
    }

    void visitList(const CSTFieldInfo& field, CSTList<CSTNode> children) override
    {
        if (m_hasProblem)
            return;
        verifyCountOfList(field, children.getCount());
        for (Index index = 0; index < children.getCount() && !m_hasProblem; ++index)
            verifyHeldNode(field, children[index]);
    }

    void visitSeparatedList(const CSTFieldInfo& field, CSTSeparatedList<CSTNode> children) override
    {
        if (m_hasProblem)
            return;
        verifyCountOfList(field, children.getCount());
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
            const bool hasError = m_node->hasFlag(CSTNodeFlag::ContainsError);
            const TokenIndex separator = tokens.getSeparatorBefore(index);
            const TokenIndex item = tokens.getItem(index);
            if (index == 0 && separator != kNoToken)
            {
                reportProblem(field, "has a separator before its first item");
                return;
            }
            if (index > 0 && separator == kNoToken && !hasError)
            {
                reportProblem(
                    field,
                    "lacks a separator between two items, and the node does not have the flag "
                    "ContainsError");
                return;
            }
            if (item == kNoToken && !hasError)
            {
                reportProblem(
                    field,
                    "lacks an item, and the node does not have the flag ContainsError");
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
            const char* problem = nullptr;
            if (range.lastToken < range.firstToken)
                problem = "is empty";
            else if (range.firstToken < 0 || range.lastToken >= m_tokens.getCount())
                problem = "is outside the token list";
            else if (range.firstToken < firstAllowedToken)
                problem = "overlaps or directly follows the range before it";
            if (problem != nullptr)
            {
                m_problem << "the skipped range from token " << range.firstToken << " to token "
                          << range.lastToken << " " << problem;
                return false;
            }
            firstAllowedToken = range.lastToken + 2;
        }
        return true;
    }

    /// Check `node`, which a field of `nodeAbove` holds, and everything beneath it.
    /// `nodeAbove` is null for the root.
    ///
    void verifyNode(const CSTNode* node, const CSTNode* nodeAbove)
    {
        // `reportProblem` describes the node whose fields the walk is visiting, so we
        // make `node` that node before the first check of it, and restore the node
        // above it when the checks of `node` are done. The same holds for the record of
        // which fields of the node hold something.
        //
        const CSTNode* const outerNode = m_node;
        const uint64_t outerFieldsThatHoldSomething = m_fieldsThatHoldSomething;
        m_node = node;
        m_fieldsThatHoldSomething = 0;

        verifyNodeItself(nodeAbove);
        if (!m_hasProblem)
            visitFields(node, *this);

        // The tokens of the node that no field held, up to its last token, have to be
        // skipped tokens. A node without tokens stands between two tokens, and the walk
        // accounts for the tokens before it when it meets what follows.
        //
        if (!m_hasProblem && !node->isEmpty())
            passSkippedTokensBefore(node->lastToken + 1, node);
        if (!m_hasProblem)
            verifyAlternativeFields();

        m_node = outerNode;
        m_fieldsThatHoldSomething = outerFieldsThatHoldSomething;
    }

    /// Check the node `m_node` by itself and against `nodeAbove`, without its fields.
    /// `nodeAbove` is null for the root.
    ///
    void verifyNodeItself(const CSTNode* nodeAbove)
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
            if (!node->hasFlag(CSTNodeFlag::ContainsError))
            {
                reportProblem("has the flag IsMissing, and does not have the flag ContainsError");
                return;
            }
            if (!node->isEmpty())
            {
                reportProblem("has the flag IsMissing, and has tokens");
                return;
            }
        }

        // The walk meets the nodes in the order of their tokens, so a node begins at or
        // after the first token that the walk has not accounted for.
        //
        if (node->firstToken < m_nextToken)
        {
            reportProblem("begins before the end of the tokens of a node or a field before it");
            return;
        }
        if (nodeAbove == nullptr)
            return;

        // The tokens of a node lie among the tokens of the node above it. For an empty
        // node the same comparison says that the node stands at a token of that node, or
        // directly after its last.
        //
        if (node->firstToken < nodeAbove->firstToken || node->lastToken > nodeAbove->lastToken)
        {
            reportProblem("has tokens outside the tokens of the node above it");
            return;
        }
        if (node->hasFlag(CSTNodeFlag::ContainsError) &&
            !nodeAbove->hasFlag(CSTNodeFlag::ContainsError))
        {
            reportProblem("has the flag ContainsError, and the node above it does not");
            return;
        }

        // The tokens between what the walk has met and the first token of the node are
        // tokens of the node above, which no field of that node holds.
        //
        if (!node->isEmpty())
            passSkippedTokensBefore(node->firstToken, nodeAbove);
    }

    /// Check that the node `m_node` holds exactly one of its two alternative fields,
    /// when its class has such fields. The walk has visited the fields of the node.
    ///
    void verifyAlternativeFields()
    {
        const CSTClassInfo& classInfo = getCSTClassInfo(m_node->nodeClass);
        if (!classInfo.hasAlternativeFields())
            return;
        const bool holdsFirst = doesFieldHoldSomething(classInfo.firstAlternativeField);
        const bool holdsSecond = doesFieldHoldSomething(classInfo.secondAlternativeField);
        if (holdsFirst && holdsSecond)
        {
            reportProblem("holds both of the two fields of which a node of its class holds one");
            return;
        }

        // A node that holds neither lacks a construct that the grammar requires, which
        // is a syntax error.
        //
        if (!holdsFirst && !holdsSecond && !m_node->hasFlag(CSTNodeFlag::ContainsError))
            reportProblem(
                "holds neither of the two fields of which a node of its class holds one, and "
                "does not have the flag ContainsError");
    }

    /// Check the number of nodes, `count`, that the list field `field` of `m_node`
    /// holds.
    ///
    void verifyCountOfList(const CSTFieldInfo& field, Index count)
    {
        if (count > 0 && m_node->hasFlag(CSTNodeFlag::IsMissing))
        {
            reportProblem(
                field,
                "holds a node, and the node that has the field has the flag IsMissing");
            return;
        }
        if (count == 0 && field.isNonEmpty && !m_node->hasFlag(CSTNodeFlag::ContainsError))
            reportProblem(
                field,
                "requires at least one node, and the node does not have the flag ContainsError");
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
            reportProblem(
                field,
                "holds a node, and the node that has the field has the flag IsMissing");
            return;
        }
        if (!isSameOrContainedClass(heldNode->nodeClass, field.childClass))
        {
            reportProblem(
                field,
                "holds a node of a class that the class of the field does not contain");
            return;
        }

        // A missing node stands for a construct of which the source has nothing, so
        // nothing says which member of an abstract class it would be.
        //
        if (heldNode->hasFlag(CSTNodeFlag::IsMissing) && heldNode->nodeClass != field.childClass)
        {
            reportProblem(
                field,
                "holds a missing node of a class other than the class of the field");
            return;
        }
        verifyNode(heldNode, m_node);
    }

    /// Check a token that the field `field` of `m_node` holds, apart from its lexeme
    /// kind: the token lies among the tokens of the node, the walk meets it in order,
    /// and it is no skipped token.
    ///
    void verifyHeldToken(const CSTFieldInfo& field, TokenIndex token)
    {
        if (m_node->hasFlag(CSTNodeFlag::IsMissing))
        {
            reportProblem(
                field,
                "holds a token, and the node that has the field has the flag IsMissing");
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
        if (!passSkippedTokensBefore(token, m_node))
            return;
        if (isNextTokenSkipped())
        {
            reportProblem(field, "holds a token that lies in a skipped range");
            return;
        }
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

    /// Does the token at `m_nextToken` lie in a skipped range?
    ///
    bool isNextTokenSkipped() const
    {
        // The walk has passed every skipped range that ends before `m_nextToken`, so
        // the next range holds the token when it begins at or before it.
        //
        if (m_nextSkippedRange >= m_tree.skippedRanges.getCount())
            return false;
        return m_tree.skippedRanges[m_nextSkippedRange].firstToken <= m_nextToken;
    }

    /// Check that each token from `m_nextToken` up to, but not including, `endToken`
    /// lies in a skipped range, and move `m_nextToken` to `endToken`.
    ///
    /// The tokens are tokens of `node`, which no field of it holds, so the function
    /// also checks that `node` has the flag `ContainsError` when there is such a token.
    /// Returns `false` when it found a problem.
    ///
    bool passSkippedTokensBefore(TokenIndex endToken, const CSTNode* node)
    {
        if (m_nextToken >= endToken)
            return true;
        const TokenIndex firstSkippedToken = m_nextToken;
        while (m_nextToken < endToken)
        {
            if (!isNextTokenSkipped())
            {
                m_hasProblem = true;
                m_problem << "token " << m_nextToken
                          << " is held by no field and lies in no skipped range";
                return false;
            }

            // A skipped range can run on past `endToken`, as when rejected tokens
            // follow the last token of a node whose last tokens were skipped. The walk
            // then stays in the range.
            //
            const SkippedTokenRange& range = m_tree.skippedRanges[m_nextSkippedRange];
            if (range.lastToken >= endToken)
            {
                m_nextToken = endToken;
                break;
            }
            m_nextToken = range.lastToken + 1;
            ++m_nextSkippedRange;
        }
        if (!node->hasFlag(CSTNodeFlag::ContainsError))
        {
            m_hasProblem = true;
            m_problem << "a node of the class " << getCSTClassInfo(node->nodeClass).name
                      << ", with the tokens " << node->firstToken << " to " << node->lastToken
                      << ", has the skipped token " << firstSkippedToken
                      << " among its tokens, and does not have the flag ContainsError";
            return false;
        }
        return true;
    }

    /// Record that the field `field` of `m_node` holds a token or a child.
    ///
    void noteThatFieldHoldsSomething(const CSTFieldInfo& field)
    {
        const Index fieldIndex = &field - getCSTClassInfo(m_node->nodeClass).fields;
        SLANG_ASSERT(fieldIndex >= 0 && fieldIndex < 64);
        m_fieldsThatHoldSomething |= uint64_t(1) << fieldIndex;
    }

    /// Does the field at `fieldIndex` among the fields of `m_node` hold a token or a
    /// child? The walk has visited the field.
    ///
    bool doesFieldHoldSomething(Index fieldIndex) const
    {
        return (m_fieldsThatHoldSomething & (uint64_t(1) << fieldIndex)) != 0;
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

    /// The index of the first skipped range of which the walk has not yet passed the
    /// last token.
    ///
    Index m_nextSkippedRange = 0;

    /// The node whose fields the walk is visiting.
    ///
    const CSTNode* m_node = nullptr;

    /// The fields of `m_node` of the kind `Token` or `Child` that the walk has visited
    /// and that hold a token or a child, as a set of bits: the bit for a field is the
    /// bit at its index among the fields of the class of the node.
    ///
    uint64_t m_fieldsThatHoldSomething = 0;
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
