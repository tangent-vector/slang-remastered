// slang-remastered-cst-nodes.h
#pragma once

///
/// This file declares the nodes of the concrete syntax tree of the remastered front end:
/// the type that every node begins with, the types of the lists that a node can hold, and
/// a struct for each node class of the schema `slang-remastered-cst-defs.lua`. `cst.md`
/// defines the terms *node*, *node class*, *member*, *contain* and *field*. A node class
/// is a member of another node class in the sense of that document, which is not the
/// sense in which a C++ struct has data members.
///
/// The struct of a node class has the name of the class with the prefix `CST`, as
/// `CSTIfStatement` for `IfStatement`, and it derives from the struct of the class that
/// the class is a member of. It has a data member for each field that the schema gives
/// the class, with the name of the field and a type that follows from the kind of the
/// field:
///
/// | Kind of field     | Type                     | Holds                                    |
/// |-------------------|--------------------------|------------------------------------------|
/// | `Token`           | `TokenIndex`             | The index of a token, or `kNoToken`      |
/// | `Child`           | `const CSTX*`            | A node of the class `X`, or null         |
/// | `List`            | `CSTList<CSTX>`          | Nodes of the class `X`                   |
/// | `SeparatedList`   | `CSTSeparatedList<CSTX>` | Nodes of the class `X`, and separators   |
/// | `SeparatedTokens` | `CSTSeparatedTokens`     | Tokens, and separators                   |
///
/// A node holds its tokens as indices into the token list of its source unit, and holds
/// no trivia, because each token of that list holds its own. `cst.md` says when a field
/// holds `kNoToken` or null: an optional field does when the source has nothing for it,
/// and any field can after a syntax error.
///
/// A node is a plain value in a memory arena. Nothing destroys a node, so the struct of a
/// node class is trivially destructible, which a `static_assert` after each struct
/// checks.
///

//
// Each part of this file that depends on the classes of the schema is a text template,
// between an `#if 0` line and the `#endif` line that matches it, from which the build
// generates the code that the C++ compiler reads in its place. `../front-end.md`
// describes text templates. A change that adds a class or a field therefore edits the
// schema, and not this file.
//

#include "slang-remastered/front-end/lexer/slang-remastered-token.h"
#include "slang-remastered/front-end/slang-remastered-imported-core-names.h"

#include <type_traits>

namespace SlangRemastered
{

// clang-format off
/// A node class of the concrete syntax tree.
///
/// The enumerators other than `Count` are the node classes, abstract classes included.
/// The value of a class is directly followed by the values of the classes that it
/// contains, so a class together with the classes that it contains is a range of
/// consecutive values. A client cannot rely on anything else about the value of a class.
///
enum class CSTNodeClass : uint16_t
{
    // The schema lists the classes in an order in which the classes that a class
    // contains directly follow that class, and the text template writes an enumerator
    // for each class in that order.
    //
#if 0 // FIDDLE TEMPLATE:
% local schema = require("source/slang-remastered/front-end/cst/slang-remastered-cst-defs.lua")
% for _, class in ipairs(schema.classes) do
    $(class.name),
% end
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 0
#include "slang-remastered/front-end/cst/slang-remastered-cst-nodes.h.fiddle"
#endif // FIDDLE END

    /// The number of node classes, which is not itself a class.
    ///
    Count,
};
// clang-format on

/// The facts about a node that do not depend on its class.
///
using CSTNodeFlags = uint16_t;
struct CSTNodeFlag
{
    enum Enum : CSTNodeFlags
    {
        /// The parser found a syntax error in the node, or in a node beneath it.
        /// `cst.md` lists the marks that a syntax error leaves in a tree. Some syntax
        /// errors, such as two infix operators that need parentheses between them,
        /// leave no mark but this flag.
        ///
        ContainsError = 1 << 0,

        /// The node stands for a construct that the grammar requires and that the source
        /// lacks. Such a node has no tokens, and each of its fields is empty. It has the
        /// flag `ContainsError` as well.
        ///
        IsMissing = 1 << 1,
    };
};

/// A node of the concrete syntax tree.
///
/// Every node is an object of the struct of its class, which derives from this struct.
/// `as` converts a pointer to a node into a pointer to such a struct.
///
struct CSTNode
{
    /// The class `Node`, which contains every other class.
    ///
    static constexpr CSTNodeClass kClass = CSTNodeClass::Node;

    /// The number of classes that the class `Node` contains, without itself.
    ///
    static constexpr uint16_t kContainedClassCount = uint16_t(CSTNodeClass::Count) - 1;

    /// The class of the node, which is a concrete class.
    ///
    CSTNodeClass nodeClass;

    /// The flags of the node.
    ///
    CSTNodeFlags flags = 0;

    /// The index of the first token of the node.
    ///
    /// The tokens of a node are the tokens from `firstToken` to `lastToken`. Each of
    /// them is held by a field of the node or of a node beneath it, or is a skipped
    /// token. A node with no tokens has a `lastToken` that is one less than its
    /// `firstToken`, and its `firstToken` is then the index of the token before which
    /// the node stands.
    ///
    TokenIndex firstToken = 0;

    /// The index of the last token of the node.
    ///
    TokenIndex lastToken = -1;

    /// Does the node have the flag `flag`?
    ///
    bool hasFlag(CSTNodeFlag::Enum flag) const { return (flags & flag) != 0; }

    /// Does the node have no tokens?
    ///
    bool isEmpty() const { return lastToken < firstToken; }
};

/// Is `nodeClass` the class `outerClass`, or one of the `containedClassCount` classes
/// that `outerClass` contains?
///
inline bool isClassInRangeOfClass(
    CSTNodeClass nodeClass,
    CSTNodeClass outerClass,
    uint16_t containedClassCount)
{
    // A class and the classes that it contains have consecutive values, which begin
    // with the value of the class, so one comparison of the offset of `nodeClass` from
    // `outerClass` tests both ends of that range. The operands of the subtraction are
    // promoted to `int`, so the difference is negative for a class with a lower value
    // than `outerClass`. The conversion of the difference to `uint16_t` turns such a
    // difference into a value that is greater than every count of classes.
    //
    const uint16_t classOffset = uint16_t(uint16_t(nodeClass) - uint16_t(outerClass));
    return classOffset <= containedClassCount;
}

/// Is `node` a node of the class of `T`, or of a class that the class of `T` contains?
///
/// `T` is the struct of a node class, and `node` must not be null.
///
template<typename T>
bool is(const CSTNode* node)
{
    return isClassInRangeOfClass(node->nodeClass, T::kClass, T::kContainedClassCount);
}

/// Get `node` as a node of the class of `T`.
///
/// Returns null when `node` is not such a node. `node` must not be null.
///
template<typename T>
const T* as(const CSTNode* node)
{
    return is<T>(node) ? static_cast<const T*>(node) : nullptr;
}

/// The nodes that a field of the kind `List` holds, in the order in which they stand in
/// the source.
///
/// `T` is the struct of the class of the nodes. No entry of the list is null.
///
/// A list refers to an array that it does not own, which has to exist for as long as
/// the list is in use. The array of a list that a node of a tree holds is in the memory
/// arena of the tree.
///
template<typename T>
class CSTList
{
public:
    /// Create an empty list.
    ///
    CSTList() = default;

    /// Create the list of the `count` nodes at `nodes`, each of which is a node of the
    /// class of `T`.
    ///
    CSTList(const CSTNode* const* nodes, Index count)
        : m_nodes(nodes), m_count(count)
    {
    }

    /// Get the number of nodes of the list.
    ///
    Index getCount() const { return m_count; }

    /// Get the node at `index`, which must be at least 0 and less than `getCount()`.
    ///
    const T* operator[](Index index) const
    {
        SLANG_ASSERT(index >= 0 && index < m_count);
        return static_cast<const T*>(m_nodes[index]);
    }

    /// Get the same list as a list of nodes of any class.
    ///
    CSTList<CSTNode> asNodes() const { return CSTList<CSTNode>(m_nodes, m_count); }

private:
    //
    // The list holds its nodes as pointers to `CSTNode`, whatever `T` is, so that the
    // lists of every class share one representation, which `asNodes` relies on.
    //

    const CSTNode* const* m_nodes = nullptr;
    Index m_count = 0;
};

/// The nodes that a field of the kind `SeparatedList` holds, with the separator token
/// after each.
///
/// `T` is the struct of the class of the nodes. No node of the list is null. The
/// separator of the last node is `kNoToken` when the list does not end with a separator,
/// and the separator of another node is `kNoToken` only where the source lacks it, which
/// is a syntax error.
///
/// A list refers to two arrays that it does not own, as a `CSTList` refers to one.
///
template<typename T>
class CSTSeparatedList
{
public:
    /// Create an empty list.
    ///
    CSTSeparatedList() = default;

    /// Create the list of the `count` nodes at `nodes`, each of which is a node of the
    /// class of `T`, with the `count` separators at `separators`.
    ///
    CSTSeparatedList(const CSTNode* const* nodes, const TokenIndex* separators, Index count)
        : m_nodes(nodes), m_separators(separators), m_count(count)
    {
    }

    /// Get the number of nodes of the list.
    ///
    Index getCount() const { return m_count; }

    /// Get the node at `index`, which must be at least 0 and less than `getCount()`.
    ///
    const T* operator[](Index index) const
    {
        SLANG_ASSERT(index >= 0 && index < m_count);
        return static_cast<const T*>(m_nodes[index]);
    }

    /// Get the separator after the node at `index`, or `kNoToken`.
    ///
    TokenIndex getSeparator(Index index) const
    {
        SLANG_ASSERT(index >= 0 && index < m_count);
        return m_separators[index];
    }

    /// Get the same list as a list of nodes of any class.
    ///
    CSTSeparatedList<CSTNode> asNodes() const
    {
        return CSTSeparatedList<CSTNode>(m_nodes, m_separators, m_count);
    }

private:
    const CSTNode* const* m_nodes = nullptr;
    const TokenIndex* m_separators = nullptr;
    Index m_count = 0;
};

/// The tokens that a field of the kind `SeparatedTokens` holds, with the separator token
/// before each but the first.
///
/// An item, or a separator before an item other than the first, is `kNoToken` only
/// where the source lacks it, which is a syntax error.
///
/// A list refers to two arrays that it does not own, as a `CSTList` refers to one.
///
class CSTSeparatedTokens
{
public:
    /// Create an empty list.
    ///
    CSTSeparatedTokens() = default;

    /// Create the list of the `count` tokens at `items`, with the `count` separators at
    /// `separators`, of which the first is `kNoToken`.
    ///
    CSTSeparatedTokens(const TokenIndex* items, const TokenIndex* separators, Index count)
        : m_items(items), m_separators(separators), m_count(count)
    {
    }

    /// Get the number of items of the list.
    ///
    Index getCount() const { return m_count; }

    /// Get the item at `index`, which must be at least 0 and less than `getCount()`.
    ///
    TokenIndex getItem(Index index) const
    {
        SLANG_ASSERT(index >= 0 && index < m_count);
        return m_items[index];
    }

    /// Get the separator before the item at `index`, which is `kNoToken` for the first
    /// item.
    ///
    TokenIndex getSeparatorBefore(Index index) const
    {
        SLANG_ASSERT(index >= 0 && index < m_count);
        return m_separators[index];
    }

private:
    const TokenIndex* m_items = nullptr;
    const TokenIndex* m_separators = nullptr;
    Index m_count = 0;
};

// clang-format off
#if 0 // FIDDLE TEMPLATE:
% local schema = require("source/slang-remastered/front-end/cst/slang-remastered-cst-defs.lua")
%
% -- The struct of a class refers to the structs of other classes by pointer, and a class
% -- can refer to a class that the schema defines later, so we declare every struct
% -- before we define the first. `CSTNode` is the struct of the class without a parent,
% -- which this file writes by hand.
% for _, class in ipairs(schema.classes) do
%     if class.parent then
struct CST$(class.name);
%     end
% end
%
% -- The declaration of the data member that holds a field.
% local function getMemberDeclaration(field)
%     if field.kind == "Token" then
%         return "TokenIndex " .. field.name .. " = kNoToken;"
%     elseif field.kind == "Child" then
%         return "const CST" .. field.class .. "* " .. field.name .. " = nullptr;"
%     elseif field.kind == "List" then
%         return "CSTList<CST" .. field.class .. "> " .. field.name .. ";"
%     elseif field.kind == "SeparatedList" then
%         return "CSTSeparatedList<CST" .. field.class .. "> " .. field.name .. ";"
%     else
%         return "CSTSeparatedTokens " .. field.name .. ";"
%     end
% end
%
% for _, class in ipairs(schema.classes) do
%     if class.parent then

/// A node of the class `$(class.name)`.
///
struct CST$(class.name) : CST$(class.parent.name)
{
    static constexpr CSTNodeClass kClass = CSTNodeClass::$(class.name);
    static constexpr uint16_t kContainedClassCount = $(class.containedClassCount);
%         for _, field in ipairs(class.fields) do
    $(getMemberDeclaration(field))
%         end
};
static_assert(std::is_trivially_destructible<CST$(class.name)>::value, "nothing destroys a node");
%     end
% end
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 1
#include "slang-remastered/front-end/cst/slang-remastered-cst-nodes.h.fiddle"
#endif // FIDDLE END
// clang-format on

} // namespace SlangRemastered
