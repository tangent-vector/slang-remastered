// slang-remastered-bodies.h
#pragma once

///
/// This file declares the body nodes of the HIR: the checked expressions and
/// statements of a function body or of an initial value, the cases of a checked
/// `switch` statement, and the clauses of a checked `do`-`catch` statement. `hir.md`
/// describes body nodes, and defines the terms *body node*, *expression*, *statement*
/// and *place*.
///
/// A body node is a plain struct in a memory arena. The checker creates the nodes of a
/// body while it checks the body, and nothing changes a node once the analysis that
/// checks the body has stored its result.
///

#include "slang-remastered/front-end/hir/slang-remastered-values.h"

namespace SlangRemastered
{

// clang-format off
/// A node class of a body node.
///
/// The enumerators other than `Count` are the node classes, abstract classes included.
/// The value of a class is directly followed by the values of the classes that it
/// contains. A client cannot rely on anything else about the value of a class.
///
enum class BodyNodeClass : uint8_t
{
#if 0 // FIDDLE TEMPLATE:
% local schema = require("source/slang-remastered/front-end/hir/slang-remastered-body-defs.lua")
% for _, class in ipairs(schema.classes) do
    $(class.name),
% end
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 0
#include "slang-remastered/front-end/hir/slang-remastered-bodies.h.fiddle"
#endif // FIDDLE END

    /// The number of node classes, which is not itself a class.
    ///
    Count,
};
// clang-format on

/// What the schema states about one node class of body nodes.
///
struct BodyNodeClassInfo
{
    /// The name of the class.
    ///
    const char* name;

    /// Is the class abstract? No node has an abstract class as its class.
    ///
    bool isAbstract;

    /// The number of classes that the class contains, without the class itself.
    ///
    uint8_t containedClassCount;
};

/// Get what the schema states about the node class `nodeClass`.
///
/// `nodeClass` must be a node class, and not `BodyNodeClass::Count`. The result has
/// static storage duration.
///
const BodyNodeClassInfo& getBodyNodeClassInfo(BodyNodeClass nodeClass);

/// Is `nodeClass` the class `outerClass`, or a class that `outerClass` contains?
///
bool isSameOrContainedClass(BodyNodeClass nodeClass, BodyNodeClass outerClass);

/// The accesses that a place allows: a set of the enumerators of `Access`.
///
using AccessSet = uint8_t;

/// The scope of the enumerators that name the accesses to a place, and sets of them.
///
struct Access
{
    enum Enum : AccessSet
    {
        /// The value that the place holds can be read.
        ///
        Read = 1 << 0,

        /// The value that the place holds can be replaced as a whole, as an assignment
        /// and an `out` parameter replace it.
        ///
        Write = 1 << 1,

        /// The value that the place holds can be changed where it is, as an `inout`
        /// parameter and a `ref` parameter change their argument.
        ///
        /// A place can allow `Write` and not `Modify`: a property that has a `set`
        /// accessor and no `ref` accessor is such a place.
        ///
        Modify = 1 << 2,

        /// Every access.
        ///
        Everything = Read | Write | Modify,
    };
};

/// A body node: a checked expression, a checked statement, a case of a checked
/// `switch` statement, or a clause of a checked `do`-`catch` statement.
///
/// `hir.md` lists, for each node class, what the members below hold for a node of the
/// class. A member that the class does not use is at its default.
///
struct BodyNode
{
    /// The node class of the node, which is a concrete class.
    ///
    BodyNodeClass nodeClass = BodyNodeClass::Count;

    /// The node of the syntax tree that this body node came from.
    ///
    const CSTNode* syntaxNode = nullptr;

    /// For an expression, the classifier of what the expression denotes: the type of
    /// the value that the expression denotes, or of the value that the place that it
    /// denotes holds. It is a proper type, or the error value, for every expression of
    /// a body. The checker also makes a `ValueExpr` for a term that denotes a type, an
    /// interface, a module or a generic declaration, and the classifier of such an
    /// expression is no proper type: it is the kind of that type or interface, the type
    /// of modules, or the classifier of that generic declaration.
    ///
    /// For a `LocalLet` or a `LocalVar`, the type of the local variable, which
    /// classifies the value that the variable holds. For a `CatchClause`, the type of
    /// the thrown errors that the clause takes, or null when the clause takes the
    /// thrown errors of every type.
    ///
    const Value* classifier = nullptr;

    /// Does the expression denote a place? It is `false` for a statement.
    ///
    bool isPlace = false;

    /// The accesses that the place allows, for an expression that denotes a place. The
    /// set is empty for any other node.
    ///
    AccessSet accesses = 0;

    /// A value whose role depends on the class of the node: the value that a
    /// `ValueExpr` denotes, and the reference to the field of a `Member`. It is null
    /// for a node of any other class.
    ///
    const Value* value = nullptr;

    /// The binding of the local variable of a `LocalLet` or of a `LocalVar`, of the
    /// parameter of a `DefaultValue`, or of the variable that holds the thrown error
    /// of a `CatchClause` that takes the thrown errors of one type.
    ///
    const DeclBinding* binding = nullptr;

    /// The loop or the `Switch` that a `Break` leaves, or the loop that a `Continue`
    /// continues.
    ///
    const BodyNode* target = nullptr;

    /// The nodes beneath the node, in the order that `hir.md` gives for the class of the
    /// node.
    ///
    ConstArrayView<const BodyNode*> children;
};

/// Is `node` a node of the class `nodeClass`, or of a class that it contains?
///
/// `node` must not be null.
///
inline bool isNodeOfClass(const BodyNode* node, BodyNodeClass nodeClass)
{
    return isSameOrContainedClass(node->nodeClass, nodeClass);
}

/// Is `node` an expression that denotes a *constant*: a `ValueExpr` that is no place,
/// and whose value is a constant of the value table or a reference to an enum case?
///
/// A `ValueExpr` whose value refers to a function or to a generic value parameter
/// denotes no constant. The value of a generic value parameter differs from one use of
/// its generic declaration to the next.
///
bool isConstantExpr(const BodyNode* node);

/// Append `node`, and the nodes beneath it, to `builder`, in a form for a person to
/// read and for a test to state.
///
/// A node is written between parentheses, as the name of its class and then its parts,
/// each after a space:
///
/// - A `ValueExpr` is written as its value alone, without parentheses, as `appendValue`
///   writes the value.
/// - A `Member` is written with its base and then the name of its field.
/// - A `LocalLet` or a `LocalVar` is written with the name of its variable, a `:`, and
///   the type of the variable, and then its initial value when it has one.
/// - A `DefaultValue` is written with the name of its parameter, a `:`, and the type of
///   the parameter.
/// - A `CatchClause` that has a variable is written with the name of the variable, a
///   `:`, and the type of the variable, and then its statement, as in
///   `(CatchClause e:E (BlockStmt))`. A `CatchClause` without a variable is written
///   with its statement alone.
/// - A `Break` or a `Continue` that names the innermost statement around it that a
///   jump of its class can name is written without a part. A `Break` can name a loop
///   or a `Switch`, and a `Continue` a loop. A jump that names a statement further out
///   is written with `outer:` and the number of such statements that stand around the
///   jump inside the statement that it names, as in `(Break outer:1)`.
/// - Any other node is written with the nodes beneath it, in their order.
///
/// `(Return (Call + (Read a) 1))` is the form of a statement that returns the sum of
/// the variable `a` and the constant 1.
///
/// `node` must not be null.
///
void appendBodyNode(StringBuilder& builder, const BodyNode* node);

/// Check that `node`, and each node beneath it, has the parts that `hir.md` gives a node
/// of its class, and that the nodes keep the two rules that `hir.md` states for thrown
/// errors:
///
/// - The node that holds a call of a function that throws is a `Try`, so `node` itself
///   is no such call.
/// - No thrown error leaves a `Defer`.
///
/// The check covers what the nodes themselves can show. It leaves out the following:
///
/// - What only a fact of an analysis or a type of the core module can show: the type of
///   a `ValueExpr`, of a `ThisExpr`, of a `Member` and of a `DefaultValue`, and that a
///   condition is a `Bool`
/// - Where a `DefaultValue` stands, which is beneath a `Call`, after the arguments that
///   the call states, for the parameter of the callee at that position
/// - That a thrown error that leaves `node` has the error type of the declaration whose
///   body `node` is, because a body node does not say which declaration that is
///
/// Returns `true` when every node does. Otherwise the function appends a description of
/// the first node that it found wrong to `outProblem`, and returns `false`.
///
/// `node` must not be null.
///
bool verifyBodyNode(const BodyNode* node, StringBuilder& outProblem);

} // namespace SlangRemastered
