// slang-remastered-cst-classes.h
#pragma once

///
/// This file declares what a program can ask about the node classes of the concrete
/// syntax tree while it runs: the name, the description and the fields of each class.
/// It also declares `visitFields`, which passes each field of a node to a visitor, so
/// that the caller need not know the class of the node.
///
/// Code that handles nodes of one class reads the data members of the struct of that class,
/// which `slang-remastered-cst-nodes.h` declares. The declarations of this file serve
/// code that handles a node of any class in one way, such as a dump of a tree. Such code
/// works for a class that a later change adds to the schema, without a change of its own.
///

#include "slang-remastered/front-end/cst/slang-remastered-cst-nodes.h"

namespace SlangRemastered
{

/// The kind of a field: what the field holds. The table at the head of
/// `slang-remastered-cst-nodes.h` gives the type of the data member for each kind.
///
enum class CSTFieldKind : uint8_t
{
    /// The field holds one token.
    ///
    Token,

    /// The field holds one node.
    ///
    Child,

    /// The field holds any number of nodes.
    ///
    List,

    /// The field holds any number of nodes, with a separator token after each.
    ///
    SeparatedList,

    /// The field holds one or more tokens, with a separator token between each two.
    ///
    SeparatedTokens,
};

/// What the schema states about one field of a node class.
///
struct CSTFieldInfo
{
    /// The name of the field, which is the name of the member that holds it.
    ///
    const char* name;

    /// The kind of the field.
    ///
    CSTFieldKind kind;

    /// Can a well-formed node lack what the field holds? Only a field of the kind
    /// `Token` or `Child` can be optional.
    ///
    bool isOptional;

    /// Does every token that the field can hold have the same spelling? A field of the
    /// kind `Token` that holds a piece of punctuation or one keyword has one spelling,
    /// and the name of such a field says as much as its token does.
    ///
    bool hasOneSpelling;

    /// Does the list of a well-formed node hold at least one node? Only a field of the
    /// kind `List` or `SeparatedList` can be non-empty in this sense.
    ///
    bool isNonEmpty;

    /// The class of the field, for a field of the kind `Child`, `List` or
    /// `SeparatedList`: each node that the field holds is a node of this class, or of a
    /// class that it contains. It is `CSTNodeClass::Count` for a field of another kind.
    ///
    CSTNodeClass childClass;

    /// The lexeme kind of the separators, for a field of the kind `SeparatedList` or
    /// `SeparatedTokens`. It is `LexemeKind::Count` for a field of another kind.
    ///
    LexemeKind separatorKind;

    /// Get the sets of lexeme kinds that the field accepts, for a field of the kind
    /// `Token` or `SeparatedTokens`: the lexeme kind of the token of the field, or of
    /// each of its items, is in one of the sets. The list is empty for a field of
    /// another kind.
    ///
    ConstArrayView<LexemeKindRange> getTokenKinds() const
    {
        return makeConstArrayView(tokenKinds, tokenKindCount);
    }

    /// Get the spellings that the field accepts, for a field that holds a keyword: the
    /// token of the field has one of them. The list is empty for every other field.
    ///
    ConstArrayView<const char*> getKeywords() const
    {
        return makeConstArrayView(keywords, keywordCount);
    }

    /// Can the field hold a token of the lexeme kind `lexemeKind`?
    ///
    bool canHoldTokenOfKind(LexemeKind lexemeKind) const;

    //
    // The two lists are a pointer and a count, and not array views, so that a table of
    // these structs is a constant that the C++ compiler evaluates.
    //

    const LexemeKindRange* tokenKinds;
    Index tokenKindCount;
    const char* const* keywords;
    Index keywordCount;
};

/// What the schema states about one node class.
///
struct CSTClassInfo
{
    /// The name of the class, without the prefix `CST` of its struct.
    ///
    const char* name;

    /// A phrase that names a node of the class in a message for a person, such as
    /// `'if' statement`. It is null for an abstract class.
    ///
    const char* description;

    /// Is the class abstract? No node has an abstract class as its class.
    ///
    bool isAbstract;

    /// The number of classes that the class contains, without the class itself.
    ///
    uint16_t containedClassCount;

    /// Get the fields of the class, in the order in which their tokens stand in the
    /// source. The fields that the class has from the classes that contain it come
    /// first.
    ///
    ConstArrayView<CSTFieldInfo> getFields() const
    {
        return makeConstArrayView(fields, fieldCount);
    }

    /// Does the class have two optional fields of which a well-formed node holds
    /// exactly one, as the declaration of a function has a body or a `;`?
    ///
    bool hasAlternativeFields() const { return firstAlternativeField >= 0; }

    //
    // The list of the fields is a pointer and a count, and not an array view, for the
    // reason that the comment in `CSTFieldInfo` gives.
    //

    const CSTFieldInfo* fields;
    Index fieldCount;

    /// The indices, in the list that `getFields` returns, of the two fields of which a
    /// well-formed node holds exactly one. Both are -1 when `hasAlternativeFields`
    /// returns `false`.
    ///
    Index firstAlternativeField;
    Index secondAlternativeField;
};

/// Get what the schema states about the node class `nodeClass`.
///
/// `nodeClass` must be a node class, and not `CSTNodeClass::Count`. The result has
/// static storage duration.
///
const CSTClassInfo& getCSTClassInfo(CSTNodeClass nodeClass);

/// Is `nodeClass` the class `outerClass`, or a class that `outerClass` contains?
///
bool isSameOrContainedClass(CSTNodeClass nodeClass, CSTNodeClass outerClass);

/// The receiver of the fields of a node, for `visitFields`.
///
/// `visitFields` calls one function for each field of a node, with what the schema
/// states about the field and what the field holds.
///
class CSTFieldVisitor
{
public:
    /// Receive a field of the kind `Token`. `token` is `kNoToken` when the node lacks
    /// the token.
    ///
    virtual void visitToken(const CSTFieldInfo& field, TokenIndex token) = 0;

    /// Receive a field of the kind `Child`. `child` is null when the node lacks the
    /// child.
    ///
    virtual void visitChild(const CSTFieldInfo& field, const CSTNode* child) = 0;

    /// Receive a field of the kind `List`.
    ///
    virtual void visitList(const CSTFieldInfo& field, CSTList<CSTNode> children) = 0;

    /// Receive a field of the kind `SeparatedList`.
    ///
    virtual void visitSeparatedList(
        const CSTFieldInfo& field,
        CSTSeparatedList<CSTNode> children) = 0;

    /// Receive a field of the kind `SeparatedTokens`.
    ///
    virtual void visitSeparatedTokens(const CSTFieldInfo& field, CSTSeparatedTokens tokens) = 0;

protected:
    ~CSTFieldVisitor() = default;
};

/// Pass each field of `node` to `visitor`, in the order of `CSTClassInfo::getFields`.
///
/// `node` must not be null.
///
void visitFields(const CSTNode* node, CSTFieldVisitor& visitor);

} // namespace SlangRemastered
