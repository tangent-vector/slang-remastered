// slang-remastered-decls.h
#pragma once

///
/// This file declares the form in which the remastered front end holds the declarations
/// of a module: scopes, bindings and contents. `hir.md` describes that form, and defines
/// the terms *binding*, *content*, *content class*, *leaf content*, *scope*, *analysis*
/// and *rate*.
///
/// The file also declares what a program can ask about the content classes, the
/// analyses and the rates of the schema `slang-remastered-decl-defs.lua` while it runs.
///
/// Scopes, bindings and contents are plain values in a memory arena. The collection of
/// declarations, which `../checker/slang-remastered-collection.h` declares, creates
/// those of the declarations of a module, and the checker creates those of each local
/// variable when it checks the body that declares the variable. Nothing changes one
/// afterward.
///

#include "slang-remastered/front-end/cst/slang-remastered-syntax-tree.h"

namespace SlangRemastered
{

// clang-format off
/// A content class of a declaration.
///
/// The enumerators other than `Count` are the content classes, abstract classes
/// included. The value of a class is directly followed by the values of the classes that
/// it contains. A client cannot rely on anything else about the value of a class.
///
enum class DeclContentClass : uint8_t
{
#if 0 // FIDDLE TEMPLATE:
% local schema = require("source/slang-remastered/front-end/hir/slang-remastered-decl-defs.lua")
% for _, class in ipairs(schema.classes) do
    $(class.name),
% end
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 0
#include "slang-remastered/front-end/hir/slang-remastered-decls.h.fiddle"
#endif // FIDDLE END

    /// The number of content classes, which is not itself a class.
    ///
    Count,
};
// clang-format on

// clang-format off
/// An analysis: a computation of one kind of fact about a declaration.
///
/// The enumerators other than `Count` are the analyses, in the order of the schema.
///
enum class Analysis : uint8_t
{
#if 0 // FIDDLE TEMPLATE:
% local schema = require("source/slang-remastered/front-end/hir/slang-remastered-decl-defs.lua")
% for _, analysis in ipairs(schema.analyses) do
    $(analysis.name),
% end
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 1
#include "slang-remastered/front-end/hir/slang-remastered-decls.h.fiddle"
#endif // FIDDLE END

    /// The number of analyses, which is not itself an analysis.
    ///
    Count,
};
// clang-format on

/// Get the name of the analysis `analysis`, which must not be `Analysis::Count`. The
/// result has static storage duration.
///
const char* getNameOfAnalysis(Analysis analysis);

/// What the schema states about one content class.
///
struct DeclContentClassInfo
{
    /// The name of the class.
    ///
    const char* name;

    /// A noun phrase without an article that names a declaration of the class in a
    /// message for a person, such as `function`. It is null for an abstract class.
    ///
    const char* description;

    /// A noun phrase with an article that names a declaration of the class as what holds
    /// another declaration, such as `an 'enum' declaration`. It is null for a class
    /// without named members.
    ///
    const char* descriptionAsContainer;

    /// Is the class abstract? No content has an abstract class as its class.
    ///
    bool isAbstract;

    /// The number of classes that the class contains, without the class itself.
    ///
    uint8_t containedClassCount;

    /// Does a content of the class hold a parameter scope?
    ///
    bool hasParameterScope;

    /// Does a content of the class hold a member scope?
    ///
    bool hasMemberScope;

    /// Does the member scope of a content of the class hold the declarations of a
    /// declaration body or of a module, which a name can refer to? The member scope of
    /// a property or of a subscript holds accessors, which no name refers to.
    ///
    bool hasNamedMembers;

    /// Can several declarations of the class share a name in one scope, as functions
    /// can?
    ///
    bool isOverloadable;

    /// Is a reference to a declaration of the class a type?
    ///
    bool denotesType;

    /// The analyses that compute a fact about a declaration of the class: the bit
    /// `1 << Index(analysis)` is set for each of them.
    ///
    uint32_t analyses;
};

/// Get what the schema states about the content class `contentClass`.
///
/// `contentClass` must be a content class, and not `DeclContentClass::Count`. The result
/// has static storage duration.
///
const DeclContentClassInfo& getDeclContentClassInfo(DeclContentClass contentClass);

/// Is `contentClass` the class `outerClass`, or a class that `outerClass` contains?
///
bool isSameOrContainedClass(DeclContentClass contentClass, DeclContentClass outerClass);

/// Does the analysis `analysis` compute a fact about a declaration of the class
/// `contentClass`?
///
bool doesContentClassHaveAnalysis(DeclContentClass contentClass, Analysis analysis);

/// What the schema states about the variable declarations that have one rate, or that
/// have no rate modifier.
///
/// Each of the three classes is the content class of a variable declaration with one
/// keyword, and it is `DeclContentClass::Count` when the language has no such
/// declaration.
///
struct RateInfo
{
    /// The name of the rate, as it stands after the `@` of a rate modifier. It is null
    /// in the record of the declarations that have no rate modifier.
    ///
    const char* name;

    /// The content class of a declaration that has the keyword `let`.
    ///
    DeclContentClass classOfLet;

    /// The content class of a declaration that has the keyword `var`.
    ///
    DeclContentClass classOfVar;

    /// The content class of a declaration that has the keyword `param`.
    ///
    DeclContentClass classOfParam;

    /// Can a parameter of an entry point have the rate? It is `false` in the record of
    /// the declarations without a rate modifier, which is about no rate.
    ///
    bool isRateOfEntryPointParameter;
};

/// Get what the schema states about the rate with the name `name`.
///
/// Returns null when the language has no rate of that name. The result has static
/// storage duration.
///
const RateInfo* findRateInfo(UnownedStringSlice name);

/// Get what the schema states about the variable declarations that have no rate
/// modifier. The result has static storage duration.
///
const RateInfo& getInfoOfDeclarationsWithoutRate();

struct DeclBinding;
struct DeclContent;

/// A scope: the bindings of the declarations that stand in one region of a module.
///
struct Scope
{
    /// The scope around this scope, in which a lookup goes on when it finds nothing in
    /// this scope. It is null for the member scope of a module.
    ///
    const Scope* parent = nullptr;

    /// The content that holds this scope as its parameter scope or as its member scope.
    ///
    /// No content holds the scope of a local variable, and the owner of such a scope is
    /// the leaf content of the callable whose body declares the variable.
    ///
    const DeclContent* owner = nullptr;

    /// The bindings of the scope, in the order in which their declarations stand in the
    /// source text, with two exceptions. The bindings of the member scope of a module
    /// are in the order of the source units of the module. The witness parameters of
    /// the parameter scope of a generic content stand after its declared parameters:
    /// first those of the constraints that type parameters state after their names,
    /// in the order of the type parameters, and then those of the `where` clauses,
    /// in the order of the clauses.
    ///
    ConstArrayView<const DeclBinding*> bindings;

    /// The bindings of the scope that have a name, in the order of their names.
    /// Bindings with one name are in the order of `bindings`.
    ///
    ConstArrayView<const DeclBinding*> bindingsByName;

    /// The member scopes of the modules that the scope imports. Only the member scope
    /// of a module imports a scope.
    ///
    ConstArrayView<const Scope*> importedScopes;
};

/// Get the bindings of `scope` that have the name `name`, in the order of their
/// declarations.
///
ConstArrayView<const DeclBinding*> findBindingsWithName(
    const Scope& scope,
    UnownedStringSlice name);

/// A binding: the identity of one declaration, with its name and where it came from.
///
struct DeclBinding
{
    /// The name of the declaration. It is empty for a declaration that has no name,
    /// such as an extension, and for one whose name the source text lacks.
    ///
    UnownedStringSlice name;

    /// The scope that holds the binding. It is null for the binding of a module.
    ///
    const Scope* scope = nullptr;

    /// The syntax tree that holds `syntaxNode`.
    ///
    const SyntaxTree* tree = nullptr;

    /// The node of the syntax tree that the declaration came from.
    ///
    /// Six kinds of binding came from a node that is not the node of a declaration
    /// of their own:
    ///
    /// - The binding of a module came from the module declaration of the first
    ///   source unit that has one, and from the root of the first source unit when no
    ///   source unit has one.
    /// - The binding of a conformance came from the term of the base that states it.
    /// - The binding of a conformance requirement came from the term of the base
    ///   that states it.
    /// - The binding of the witness parameter of a constraint came from the clause
    ///   that states the constraint: the type ascription clause of a type parameter,
    ///   or a `where` clause, which `isWitnessParamOfWhereClause` tells apart.
    /// - The binding of the conforming type of an interface came from the body of the
    ///   `interface` declaration, because the source text does not write it.
    /// - The binding of the self witness parameter of an interface came from that
    ///   body as well.
    ///
    const CSTNode* syntaxNode = nullptr;

    /// The index, in the token list of `tree`, of the token that gives the declaration
    /// its name, or `kNoToken` when `name` is empty.
    ///
    TokenIndex nameToken = kNoToken;

    /// The content of the binding, which is a generic content when the declaration has
    /// a generic parameters clause.
    ///
    const DeclContent* content = nullptr;
};

/// A content: what a binding introduces.
///
struct DeclContent
{
    /// The class of the content, which is a concrete class.
    ///
    DeclContentClass contentClass = DeclContentClass::Count;

    /// The binding that the content belongs to.
    ///
    const DeclBinding* binding = nullptr;

    /// The content that a generic content wraps. It is null for a content of any other
    /// class.
    ///
    const DeclContent* innerContent = nullptr;

    /// The parameter scope of the content, which holds the generic parameters of a
    /// generic content, the parameters of a callable or of a subscript, and the
    /// conforming type and the self witness parameter of an interface. It is null
    /// when the class of the content has no parameter scope.
    ///
    const Scope* parameterScope = nullptr;

    /// The member scope of the content, which holds the members of a module or of a
    /// type, and the accessors of a property or of a subscript. It is null when the
    /// class of the content has no member scope.
    ///
    const Scope* memberScope = nullptr;
};

/// Get the leaf content of `binding`: the content of the binding, or the content that it
/// wraps when the content of the binding is a generic content.
///
/// `binding` must not be null.
///
const DeclContent* getLeafContent(const DeclBinding* binding);

/// Get the binding of the conforming type of the interface with the leaf content
/// `interfaceContent`: the type that conforms to the interface, as the declarations of
/// the interface see it.
///
/// `interfaceContent` must be a content of the class `Interface`.
///
const DeclBinding* getConformingTypeParamOfInterface(const DeclContent* interfaceContent);

/// Get the binding of the self witness parameter of the interface with the leaf
/// content `interfaceContent`: the witness parameter that takes the witness that the
/// conforming type conforms to the interface, through which the declarations of the
/// interface name its requirements.
///
/// `interfaceContent` must be a content of the class `Interface`.
///
const DeclBinding* getSelfWitnessParamOfInterface(const DeclContent* interfaceContent);

/// Get the bindings of the generic parameters that the generic parameters clause of
/// the generic content `genericContent` declares, in the order of the clause.
///
/// The parameter scope of a generic content holds those bindings, and after them the
/// bindings of its witness parameters, which the result leaves out.
///
/// `genericContent` must be a content of the class `Generic`.
///
ConstArrayView<const DeclBinding*> getDeclaredParamsOfGeneric(const DeclContent* genericContent);

/// Is the declaration of `binding` the self witness parameter of an interface?
///
/// A witness parameter is either the self witness parameter of an interface, or the
/// witness parameter of a constraint, which is a generic parameter of the declaration
/// that states the constraint. A generic declaration states a constraint after the
/// name of a type parameter, as in `T : I`, or in a `where` clause, as in
/// `where T : I`.
///
bool isSelfWitnessParam(const DeclBinding* binding);

/// Is the declaration of `binding` the witness parameter of a constraint that a
/// `where` clause states?
///
bool isWitnessParamOfWhereClause(const DeclBinding* binding);

/// A *known operation* is an operation whose result the front end can compute from
/// constants. A function states that it performs one with the attribute
/// `[KnownSemantics("name")]`, which says that the front end knows the semantics of the
/// function, and whose argument is the name of the operation.
///
enum class KnownOperation : uint8_t
{
    /// No known operation.
    ///
    None,

    /// The sum of two integers, with the name `add`.
    ///
    Add,

    /// The difference of two integers, with the name `subtract`.
    ///
    Subtract,

    /// The product of two integers, with the name `multiply`.
    ///
    Multiply,

    /// The quotient of two integers, rounded toward zero, with the name `divide`.
    ///
    Divide,

    /// The remainder of the division that `Divide` performs, with the name `remainder`.
    ///
    Remainder,

    /// The negation of one integer, with the name `negate`.
    ///
    Negate,
};

/// Get the fixity that the declaration of `function`, a function, states: `Prefix` with
/// the modifier `prefix`, `Postfix` with the modifier `postfix`, and `Infix` without a
/// fixity modifier. The result is never `OperatorFixity::None`.
///
/// An operator before its operand, an operator after its operand and an operator
/// between two operands are three different operators, and the fixity of a function
/// says which of them the function implements. A function whose name is an identifier
/// takes no fixity modifier, so the result for such a function is `Infix` when the
/// validation of declarations has accepted its declaration.
///
OperatorFixity getFixityOfFunction(const DeclBinding* function);

/// Does the declaration of `function`, a function, state the attribute
/// `[DiscardableResult]`? A statement can drop the result of a call of such a function.
///
bool doesFunctionStateDiscardableResult(const DeclBinding* function);

/// Does the declaration of `function`, a function, state the attribute `[mutating]`?
///
/// A function that is called on an instance and states the attribute changes the
/// instance where it is, as it would change the argument of an `inout` parameter. A
/// function that is called on an instance and does not state the attribute only reads
/// the instance. The attribute says nothing about a function that is called on no
/// instance.
///
bool doesFunctionStateMutating(const DeclBinding* function);

/// Does the interface that `interfaceBinding` declares state the attribute `[sealed]`?
///
/// Only a declaration of the module of such an interface can state a conformance to it,
/// or state it as a base of an interface.
///
bool doesInterfaceStateSealed(const DeclBinding* interfaceBinding);

/// Get the binding of the module that holds the declaration of `binding`, which is
/// `binding` itself for the binding of a module.
///
const DeclBinding* getBindingOfModuleOfDeclaration(const DeclBinding* binding);

/// Get the known operation that the declaration of `function`, a function, states with
/// an attribute `[KnownSemantics(...)]`, or `KnownOperation::None` when it states none.
///
/// Only the first attribute of the declaration with the name `KnownSemantics` counts.
/// The declaration states a known operation when the arguments of that attribute are
/// one string literal that is the name of a known operation.
///
/// The result says what the declaration claims, whatever module holds the declaration
/// and whatever parameters it declares. A caller decides whether to trust the claim.
///
KnownOperation findKnownOperationOfFunction(const DeclBinding* function);

/// Compute the integer that the known operation `operation` gives for `operands`, and
/// set `outResult` to it. `operation` must not be `KnownOperation::None`, and
/// `operands` holds one integer of the type `Int` for each operand of the operation, in
/// the order of the operands.
///
/// Returns false, and leaves `outResult` as it is, when the operation gives no value
/// for the operands. That is so in two cases:
///
/// - A division or a remainder with a divisor of zero, whose result is undefined
/// - A division or a remainder of the least integer of the type by -1, whose result
///   depends on the target
///
/// A sum, a difference, a product or a negation that the 32 bits of the type `Int` do
/// not hold wraps around. The function takes no type for its operands, because `Int` is
/// the one integer type of the core module.
///
bool tryComputeKnownOperation(
    KnownOperation operation,
    ConstArrayView<int64_t> operands,
    int64_t& outResult);

/// Get the binding of the generic type parameter that states, after its name, the
/// constraint that the witness parameter of `witnessParam` stands for.
///
/// `witnessParam` must be the binding of the witness parameter of such a constraint:
/// neither a self witness parameter nor the witness parameter of a `where` clause.
///
const DeclBinding* getTypeParamOfWitnessParam(const DeclBinding* witnessParam);

/// Get the binding of the witness parameter that stands for the constraint that the
/// generic type parameter of `typeParam` states after its name, or null when the
/// parameter states none there.
///
/// `typeParam` must be the binding of a generic type parameter.
///
const DeclBinding* findWitnessParamOfTypeParam(const DeclBinding* typeParam);

/// Get the requirement clauses of `declaration`, the node from which a declaration
/// came, in the order of the source text. The grammar has one kind of requirement
/// clause, the `where` clause.
///
/// The result is empty for a node of a class that the grammar gives no requirement
/// clause.
///
CSTList<CSTRequirementClause> getRequirementClausesOfDeclaration(const CSTNode* declaration);

/// Is the proposition of the requirement clause `clause` a conformance proposition,
/// as that of `where T : I` is?
///
bool doesClauseStateConformanceProposition(const CSTRequirementClause* clause);

/// Does the declaration of `binding` state a `where` clause without a witness
/// parameter?
///
/// A `where` clause has a witness parameter when its declaration has a generic
/// parameters clause and its proposition is a conformance proposition. The HIR holds
/// nothing for any other `where` clause.
///
bool doesDeclarationStateWhereClauseWithoutWitnessParam(const DeclBinding* binding);

/// Does a base of an interface state the conformance requirement of `requirement`?
///
/// A conformance requirement is stated either by a base of an interface, about the
/// conforming type of the interface, or by a base of an associated type, about the
/// type that satisfies the associated type.
///
/// `requirement` must be the binding of a conformance requirement.
///
bool isConformanceRequirementOfBaseOfInterface(const DeclBinding* requirement);

/// Get the bindings of the conformance requirements that the bases of the interface
/// with the leaf content `interfaceContent` state, in the order of the bases.
///
/// `interfaceContent` must be a content of the class `Interface`.
///
ConstArrayView<const DeclBinding*> getConformanceRequirementsOfBasesOfInterface(
    const DeclContent* interfaceContent);

/// Get the binding of the declaration whose bases clause states the conformance
/// requirement of `requirement`: an interface, or an associated type of one.
///
/// `requirement` must be the binding of a conformance requirement.
///
const DeclBinding* getDeclarationThatStatesConformanceRequirement(const DeclBinding* requirement);

/// Get the binding of the associated type whose bases clause states the conformance
/// requirement of `requirement`.
///
/// `requirement` must be the binding of a conformance requirement that a base of an
/// associated type states.
///
const DeclBinding* getAssociatedTypeOfConformanceRequirement(const DeclBinding* requirement);

/// Get the bindings of the conformance requirements that the bases of the associated
/// type of `associatedType` state, in the order of the bases.
///
/// `associatedType` must be the binding of an associated type.
///
ConstArrayView<const DeclBinding*> getConformanceRequirementsOfAssociatedType(
    const DeclBinding* associatedType);

/// Get the bindings of the requirements of the interface with the leaf content
/// `interfaceContent`. Each member of an interface is a requirement, and so is each
/// conformance requirement that a base of the interface or a base of one of its
/// associated types states. The conformance requirements of the bases of the
/// interface come first, in the order of the bases, and the members follow in the
/// order of their declarations. The conformance requirements of an associated type
/// stand right after the associated type, in the order of its bases.
///
/// `interfaceContent` must be a content of the class `Interface`.
///
ConstArrayView<const DeclBinding*> getRequirementsOfInterface(const DeclContent* interfaceContent);

/// Is the declaration of `binding` a requirement of an interface: a member of an
/// interface, or a conformance requirement of an interface?
///
bool isRequirementOfInterface(const DeclBinding* binding);

/// Is `contentClass` the class of the content of a variable: a class that the class
/// `Var` contains, or the class `LocalBinding` of a variable that a statement declares?
///
bool isContentClassOfVariable(DeclContentClass contentClass);

/// Can the declaration of `binding` share its name with other declarations of its
/// scope, as the class of its leaf content says?
///
/// `binding` must not be null.
///
bool isOverloadable(const DeclBinding* binding);

/// The way in which the body of a callable gets an instance to work on, which `this`
/// denotes in the body.
///
enum class InstanceSource : uint8_t
{
    /// The body works on no instance: the callable is a member of a module, or it
    /// carries the modifier `static`.
    ///
    None,

    /// The callable is called on an instance, which its body can read.
    ///
    Receiver,

    /// The callable is a constructor: its body fills in the instance that the
    /// constructor returns.
    ///
    Result,
};

/// Get the way in which the body of the callable of `binding` gets an instance to work
/// on.
///
/// `binding` must be the binding of a function, of an entry point or of a constructor.
///
InstanceSource getInstanceSourceOfCallable(const DeclBinding* binding);

/// Get the range of the source text at which a diagnostic reports something about the
/// declaration of `binding` as a whole: the name of the declaration, or its keyword when
/// it has no name. For a binding that came from a node that is no declaration, as the
/// binding of a conformance did, the range is the first token of that node.
///
/// `binding` must not be null.
///
SourceRange getRangeToReport(const DeclBinding* binding);

} // namespace SlangRemastered
