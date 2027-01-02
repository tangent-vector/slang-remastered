// slang-remastered-values.h
#pragma once

///
/// This file declares the values of the HIR: what the remastered front end knows about
/// a program before the program runs, such as a type, a reference to a declaration, or
/// a constant. `hir.md` describes values, and defines the terms *value*, *value class*,
/// *classifier*, *level*, *operand*, *payload* and *path*.
///
/// A value is a plain struct in a memory arena, and nothing changes one once it exists.
/// Values are unique: a `ValueTable` holds every value of one compile, and gives the
/// same value for the same structure, so two values have the same structure exactly
/// when their addresses are equal.
///

#include "slang-remastered/front-end/hir/slang-remastered-decls.h"

namespace SlangRemastered
{

// clang-format off
/// A value class.
///
/// The enumerators other than `Count` are the value classes, abstract classes included.
/// The value of a class is directly followed by the values of the classes that it
/// contains. A client cannot rely on anything else about the value of a class.
///
enum class ValueClass : uint8_t
{
#if 0 // FIDDLE TEMPLATE:
% local schema = require("source/slang-remastered/front-end/hir/slang-remastered-value-defs.lua")
% for _, class in ipairs(schema.classes) do
    $(class.name),
% end
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 0
#include "slang-remastered/front-end/hir/slang-remastered-values.h.fiddle"
#endif // FIDDLE END

    /// The number of value classes, which is not itself a class.
    ///
    Count,
};
// clang-format on

/// Where the classifier of a value of one value class comes from.
///
enum class ValueClassifierSource : uint8_t
{
    /// The classifier is the first operand of the value.
    ///
    Stored,

    /// The classifier can be derived from the value, and the value does not hold it.
    ///
    Derived,

    /// A value of the class has no classifier.
    ///
    None,
};

/// What a value of one value class holds beside its operands.
///
enum class ValuePayloadKind : uint8_t
{
    None,

    /// A binding, in `ValuePayload::binding`.
    ///
    Binding,

    /// A signed integer, in `ValuePayload::bits`.
    ///
    Integer,

    /// The bits of a `double`, in `ValuePayload::bits`.
    ///
    Float,

    /// 0 or 1, in `ValuePayload::bits`.
    ///
    Boolean,

    /// A text, in `ValuePayload::text`.
    ///
    String,

    /// A `PassingMode`, in `ValuePayload::bits`.
    ///
    PassingMode,

    /// A set of flags whose meaning the class gives, in `ValuePayload::bits`.
    ///
    Flags,
};

/// The level of a value: 0 for an ordinary value, 1 for a type or a proposition, 2 for
/// a kind, and so on.
///
using ValueLevel = int8_t;

/// The level of the error value, which stands in for a value of any level.
///
constexpr ValueLevel kAnyValueLevel = -1;

/// What the schema states about one value class.
///
struct ValueClassInfo
{
    /// The name of the class.
    ///
    const char* name;

    /// Is the class abstract? No value has an abstract class as its class.
    ///
    bool isAbstract;

    /// The number of classes that the class contains, without the class itself.
    ///
    uint8_t containedClassCount;

    /// Where the classifier of a value of the class comes from.
    ///
    ValueClassifierSource classifierSource;

    /// What a value of the class holds beside its operands.
    ///
    ValuePayloadKind payloadKind;

    /// Does the level of a value of the class depend on its operands or its payload?
    ///
    bool hasComputedLevel;

    /// The level of every value of the class, when `hasComputedLevel` is `false`. It is
    /// `kAnyValueLevel` for the class of the error value.
    ///
    ValueLevel level;
};

/// Get what the schema states about the value class `valueClass`.
///
/// `valueClass` must be a value class, and not `ValueClass::Count`. The result has static
/// storage duration.
///
const ValueClassInfo& getValueClassInfo(ValueClass valueClass);

/// Is `valueClass` the class `outerClass`, or a class that `outerClass` contains?
///
bool isSameOrContainedClass(ValueClass valueClass, ValueClass outerClass);

/// The way in which a call passes an argument to a parameter.
///
enum class PassingMode : uint8_t
{
    In,
    Out,
    InOut,
    Ref,
    Borrow,
};

/// Get the keyword that states the passing mode `passingMode` in the source text.
///
const char* getKeywordOfPassingMode(PassingMode passingMode);

/// Does a parameter with the passing mode `passingMode` take a place, which the callee
/// can write to, and not a value?
///
bool doesPassingModeTakePlace(PassingMode passingMode);

/// What a value holds beside its operands. `ValuePayloadKind` says which member a value
/// of each value class uses, and the other members are at their defaults.
///
struct ValuePayload
{
    const DeclBinding* binding = nullptr;
    uint64_t bits = 0;
    UnownedStringSlice text;
};

/// A value.
///
struct Value
{
    /// The value class of the value, which is a concrete class.
    ///
    ValueClass valueClass = ValueClass::Count;

    /// The level of the value, or `kAnyValueLevel` for the error value.
    ///
    ValueLevel level = 0;

    /// The operands of the value. The first is the classifier of the value when the
    /// class of the value stores its classifier.
    ///
    ConstArrayView<const Value*> operands;

    /// What the value holds beside its operands.
    ///
    ValuePayload payload;
};

/// Is `value` a value of the value class `valueClass`, or of a class that it contains?
///
/// `value` must not be null.
///
inline bool isValueOfClass(const Value* value, ValueClass valueClass)
{
    return isSameOrContainedClass(value->valueClass, valueClass);
}

/// Is `value` the error value?
///
/// The error value stands in for a value that a mistake in the source text keeps the
/// front end from knowing. Code that gives the error value for a mistake has reported
/// the mistake, or has the error value from code that did, so code that meets the error
/// value reports nothing more about it.
///
/// `value` must not be null.
///
inline bool isErrorValue(const Value* value)
{
    return value->valueClass == ValueClass::ErrorValue;
}

/// Get the classifier that `value` stores, or null when the class of `value` does not
/// store its classifier.
///
const Value* getStoredClassifier(const Value* value);

/// Get the operands of `value` other than a classifier that it stores.
///
ConstArrayView<const Value*> getOperandsAfterClassifier(const Value* value);

/// Do `first` and `second` have the same head: the same value class, the same payload
/// and the same number of operands? Two values with the same head can differ only in
/// what their operands are.
///
bool doValuesHaveSameHead(const Value* first, const Value* second);

/// Does `value` stand in for a value of the level `level`: is that its level, or is it
/// the error value?
///
inline bool isValueOfLevel(const Value* value, ValueLevel level)
{
    return value->level == level || value->level == kAnyValueLevel;
}

//
// The functions below read the parts of a value of one value class. Each requires a
// value of the class that its name gives.
//

/// Get the result type of the function type `funcType`.
///
const Value* getResultTypeOfFuncType(const Value* funcType);

/// Get the type of the errors that a function of the type `funcType` throws, or null
/// when such a function throws nothing.
///
const Value* getErrorTypeOfFuncType(const Value* funcType);

/// Get the parameters of the function type `funcType`, each a `FuncTypeParam`.
///
ConstArrayView<const Value*> getParamsOfFuncType(const Value* funcType);

/// Get the parameters of `funcType` that stand for the parameters that the declaration
/// of `binding` states: every parameter but the one for the instance, which comes first
/// when the declaration is a function that is called on an instance.
///
/// `binding` must be the binding of a function, of an entry point or of a constructor,
/// and `funcType` must be the function type of that declaration.
///
ConstArrayView<const Value*> getDeclaredParamsOfFuncType(
    const Value* funcType,
    const DeclBinding* binding);

/// Get the type of the parameter of `funcType` that stands for the instance: the type of
/// the instance on which the function of `binding` is called.
///
/// `binding` must be the binding of a function that is called on an instance, and
/// `funcType` must be the function type of that function.
///
const Value* getTypeOfInstanceParamOfFuncType(const Value* funcType, const DeclBinding* binding);

/// Get the passing mode with which `function`, a function that is called on an
/// instance, takes the instance: `InOut` for a function that states the attribute
/// `[mutating]`, which changes the instance where it is, and `In` for any other
/// function, which only reads the instance.
///
/// The parameter that stands for the instance in the function type of `function` has
/// this passing mode.
///
PassingMode getPassingModeOfInstanceOfFunction(const DeclBinding* function);

/// Get the passing mode of `param`, a `FuncTypeParam`.
///
PassingMode getPassingModeOfFuncTypeParam(const Value* param);

/// Get the type of `param`, a `FuncTypeParam`.
///
const Value* getTypeOfFuncTypeParam(const Value* param);

/// Get the element types of the tuple type `tupleType`.
///
ConstArrayView<const Value*> getElementsOfTupleType(const Value* tupleType);

/// Get the path to the generic declaration that `genericClassifier`, a
/// `GenericClassifier`, classifies.
///
const Value* getGenericOfGenericClassifier(const Value* genericClassifier);

/// Get the reference to the interface that the conformance proposition `proposition`
/// says that a type conforms to.
///
const Value* getInterfaceOfConformanceProposition(const Value* proposition);

/// Get the type that the conformance proposition `proposition` says conforms to an
/// interface.
///
const Value* getConformingTypeOfConformanceProposition(const Value* proposition);

/// Get the binding of the declaration that the path `path` refers to. For a
/// `SpecializedValue`, that declaration is the generic declaration.
///
const DeclBinding* getBindingOfPath(const Value* path);

/// Get the content that the path `path` reaches: the content of the declaration that
/// the path refers to, or, for a `SpecializedValue`, the content that the generic
/// content of that declaration wraps.
///
const DeclContent* getContentOfPath(const Value* path);

/// Get the path that `path` goes through: the path to the container of the declaration
/// for a `StaticMemberRef`, the witness for a `DynamicMemberRef`, the path to the
/// generic declaration for a `SpecializedValue`, and null for a `DirectDeclRef`.
///
const Value* getBaseOfPath(const Value* path);

/// Is `value` a *nominal type*: a path that reaches the content of a nominal type
/// declaration, which is a struct or an enum?
///
/// Unlike in the specification, an interface is no nominal type here, as `hir.md` says
/// where it defines the term.
///
/// A path to a generic nominal type declaration without its generic arguments reaches a
/// generic content, and is no type.
///
bool isNominalType(const Value* value);

/// Is `value` an *abstract witness*: a witness whose root is a witness parameter?
///
/// An abstract witness is a path to a witness parameter, or the reference to a
/// conformance requirement of an interface through an abstract witness. The *root* of
/// an abstract witness is the path to a witness parameter that the witness is, or that
/// such references lead back to. What a requirement is through an abstract witness is
/// not known before a substitution gives the witness parameter of the root a witness
/// that is not abstract: a path to a conformance of a nominal type, or an implied
/// witness.
///
bool isAbstractWitness(const Value* value);

/// Get the root of the abstract witness `witness`.
///
const Value* getRootOfAbstractWitness(const Value* witness);

/// Is `value` an *implied witness*: the witness of an implied conformance?
///
/// A nominal type that conforms to an interface conforms to each base of that interface
/// as well. When the nominal type has no stated conformance to such a base, its
/// conformance to the base is an *implied conformance*. The witness of an implied
/// conformance is the reference to the conformance requirement of the base through the
/// witness that the nominal type conforms to the interface, which is a path to a
/// conformance of the nominal type or another implied witness. The *root* of an implied
/// witness is the path to a conformance of a nominal type that such references lead
/// back to.
///
bool isImpliedWitness(const Value* value);

/// Get the path to the stated conformance of a nominal type behind `witness`, a path to
/// a conformance of a nominal type or an implied witness: the path itself, or the root
/// of the implied witness.
///
const Value* getPathToStatedConformance(const Value* witness);

/// Is `value` a witness: an abstract witness, a path to a conformance of a nominal
/// type, or an implied witness?
///
bool isWitness(const Value* value);

/// Get the generic arguments of `specializedValue`, a `SpecializedValue`: one argument
/// for each generic parameter of the generic declaration, in the order of the
/// parameters.
///
ConstArrayView<const Value*> getArgumentsOfSpecializedValue(const Value* specializedValue);

/// Get the integer that the constant `intValue`, an `IntValue`, holds.
///
int64_t getIntegerOfIntValue(const Value* intValue);

/// Get the path to the function that `callValue`, a `CallValue`, calls.
///
const Value* getCalleeOfCallValue(const Value* callValue);

/// Get the arguments of `callValue`, a `CallValue`: one for each parameter of the
/// function that it calls, in the order of the parameters.
///
ConstArrayView<const Value*> getArgumentsOfCallValue(const Value* callValue);

/// Does `value` have an error: is it the error value, or a tuple type or a function
/// type of which a part has an error?
///
/// No other type has a part with an error: a reference to a generic declaration holds
/// no generic argument with an error. A value that is no type, such as a kind, a
/// compile-time value or a witness, has an error exactly when it is the error value.
///
bool doesValueHaveError(const Value* value);

/// Does `type` have the *form of an array type*: is it a reference to what a generic
/// declaration wraps, at exactly two generic arguments?
///
/// An array type is the struct `Array` of the core module at an *element type* and an
/// *element count*, in that order. A value does not say which module is the core
/// module, so code that knows the core module tests in addition that the generic
/// declaration is that struct.
///
/// A vector type has the same form, and `hasFormOfVectorType` and the two functions
/// after it read a vector type under its own name.
///
bool hasFormOfArrayType(const Value* type);

/// Get the element type of `arrayType`, which must have the form of an array type:
/// its first generic argument.
///
const Value* getElementTypeOfArrayType(const Value* arrayType);

/// Get the element count of `arrayType`, which must have the form of an array type:
/// its second generic argument.
///
const Value* getElementCountOfArrayType(const Value* arrayType);

/// Does `type` have the *form of a vector type*: the form of an array type?
///
/// A vector type is the struct `Vector` of the core module at an element type and an
/// element count, in that order, as an array type is the struct `Array` at the same two
/// generic arguments. The three functions for a vector type therefore give what the
/// three functions for an array type give. They let code that reads a vector type say
/// so.
///
bool hasFormOfVectorType(const Value* type);

/// Get the element type of `vectorType`, which must have the form of a vector type: its
/// first generic argument.
///
const Value* getElementTypeOfVectorType(const Value* vectorType);

/// Get the element count of `vectorType`, which must have the form of a vector type:
/// its second generic argument.
///
const Value* getElementCountOfVectorType(const Value* vectorType);

///
/// A *structured buffer type* is the struct `RWStructuredBuffer` or the struct
/// `StructuredBuffer` of the core module at an *element type*, as
/// `RWStructuredBuffer<Int>` is. As for an array type, a value does not say which
/// module is the core module.
///

/// Does `type` have the form of a structured buffer type: a generic declaration at one
/// generic argument?
///
bool hasFormOfStructuredBufferType(const Value* type);

/// Get the element type of `structuredBufferType`, which must have the form of a
/// structured buffer type: its generic argument.
///
const Value* getElementTypeOfStructuredBufferType(const Value* structuredBufferType);

///
/// A *parameter group type* is the struct `ConstantBuffer` or the struct
/// `ParameterBlock` of the core module at the *element type*, as `ConstantBuffer<Int>`
/// is. A *parameter group* is a value of such a type: it holds one value of the element
/// type, its *element*, which a program reads. A parameter group type has the form of a
/// structured buffer type, and as for an array type, a value does not say which module
/// is the core module.
///

/// Does `type` have the form of a parameter group type: a generic declaration at one
/// generic argument?
///
bool hasFormOfParameterGroupType(const Value* type);

/// Get the element type of `parameterGroupType`, which must have the form of a
/// parameter group type: its generic argument.
///
const Value* getElementTypeOfParameterGroupType(const Value* parameterGroupType);

/// Get the number that the constant `floatValue`, a `FloatValue`, holds.
///
double getNumberOfFloatValue(const Value* floatValue);

/// Get the truth value that the constant `boolValue`, a `BoolValue`, holds.
///
bool getTruthValueOfBoolValue(const Value* boolValue);

/// One parameter of a function type that a client asks a `ValueTable` for.
///
struct FuncTypeParamDesc
{
    PassingMode passingMode = PassingMode::In;
    const Value* type = nullptr;
};

/// A *requirement reducer* says what a requirement of an interface is through a
/// witness that a substitution gives.
///
/// A reference to a requirement through an abstract witness is a value of its own, a
/// `DynamicMemberRef`. When a substitution gives the witness a conformance, the
/// reference is what the conforming type provides for the requirement, which a fact
/// of the analysis `Satisfaction` states. When a substitution gives the witness
/// another abstract witness, and the requirement is a conformance requirement, the
/// reference is a witness itself, and another witness can prove the same
/// proposition. A table of values reads no facts and knows no witnesses of a type, so
/// whoever asks for a substitution passes a reducer that does.
///
class RequirementReducer
{
public:
    /// Get what the requirement of `requirement` is through `witnessOfConformance`, at
    /// the generic arguments of the path to a conformance of a nominal type that
    /// `witnessOfConformance` is or has as its root. `witnessOfConformance` is the
    /// witness of a conformance of a nominal type to the interface of the requirement:
    /// a path to a conformance, or an implied witness. The result is the error value
    /// when a diagnostic has reported why nothing satisfies the requirement.
    ///
    /// What a conformance requirement is through `witnessOfConformance` is a witness.
    /// For a base of an interface to which the nominal type has no stated conformance,
    /// it is an implied witness: the reference to the requirement through
    /// `witnessOfConformance` itself, or another implied witness of the nominal type
    /// that proves the same proposition.
    ///
    virtual const Value* getRequirementThroughConformance(
        const Value* witnessOfConformance,
        const DeclBinding* requirement) = 0;

    /// Find the witness that a substitution uses in place of the reference to
    /// `requirement`, a conformance requirement, through the abstract witness
    /// `witness`. Returns null when the substitution uses that reference itself.
    ///
    /// A reducer that gives another witness gives one that proves the same
    /// proposition as the reference, and gives the same one for every reference that
    /// proves that proposition, so that the values of a compile hold one witness for
    /// one proposition.
    ///
    virtual const Value* findWitnessInPlaceOfConformanceRequirement(
        const Value* witness,
        const DeclBinding* requirement) = 0;

protected:
    ~RequirementReducer() = default;
};

/// The table that holds the values of one compile, and makes them unique.
///
/// Each function that gets a value returns the one value of the table with that
/// structure, and creates it when the table does not hold it yet. Every value that a
/// function takes must be a value of the same table. A value is valid for as long as
/// the memory arena of the table exists.
///
class ValueTable
{
public:
    /// Create a table that allocates its values from `arena`.
    ///
    explicit ValueTable(MemoryArena& arena);

    //
    // Universes and kinds
    //

    /// Get `Universe(level)`, the universe that holds every value of the level `level`.
    /// `level` must not be negative.
    ///
    const Value* getUniverse(ValueLevel level);

    /// Get the kind of the proper types: the types that a variable can have.
    ///
    const Value* getKindOfProperTypes() const { return m_kindOfProperTypes; }

    /// Get the kind of the propositions, the kind of the interfaces, or the kind of the
    /// contracts. The table of value classes in `hir.md` says what each classifies.
    ///
    const Value* getKindOfPropositions() const { return m_kindOfPropositions; }
    const Value* getKindOfInterfaces() const { return m_kindOfInterfaces; }
    const Value* getKindOfContracts() const { return m_kindOfContracts; }

    //
    // Other classifiers
    //

    /// Get the type of modules, which is the classifier of a reference to a module.
    ///
    const Value* getTypeOfModules() const { return m_typeOfModules; }

    /// Get the type of a function with the parameters `params`, the result type
    /// `resultType`, and the type `errorType` of the errors that it throws, which is
    /// null for a function that throws nothing.
    ///
    /// Each type must be a value of level 1 or the error value, which the function
    /// asserts. It does not test that a value of level 1 is a proper type.
    ///
    const Value* getFuncType(
        ConstArrayView<FuncTypeParamDesc> params,
        const Value* resultType,
        const Value* errorType);

    /// Get the type of a tuple with the element types `elementTypes`. The tuple type
    /// without elements is the result type of a function that returns nothing.
    ///
    const Value* getTupleType(ConstArrayView<const Value*> elementTypes);

    /// Get the tuple type without elements.
    ///
    const Value* getUnitType() const { return m_unitType; }

    /// Get the classifier of `generic`, a path to a generic declaration that states no
    /// generic arguments. The classifier classifies that path alone.
    ///
    const Value* getGenericClassifier(const Value* generic);

    /// Get the proposition that the type `conformingType` conforms to the interface
    /// that `interfaceReference` refers to.
    ///
    /// `interfaceReference` must be a path to an interface, and `conformingType` must
    /// be a value of level 1.
    ///
    const Value* getConformanceProposition(
        const Value* interfaceReference,
        const Value* conformingType);

    //
    // Paths
    //

    /// Get the direct reference to the declaration of `binding`.
    ///
    const Value* getDirectDeclRef(const DeclBinding* binding);

    /// Get the reference to the declaration of `member` as a member of the container
    /// that the path `base` refers to. `member` must be a binding of a scope of the
    /// content that `getContentOfPath` gives for `base`, so the base of a member of a
    /// generic declaration is a `SpecializedValue`.
    ///
    const Value* getStaticMemberRef(const Value* base, const DeclBinding* member);

    /// Get the reference to the requirement `requirement` through the witness
    /// `witness`: the reference to what the conforming type of the witness provides
    /// for the requirement.
    ///
    /// `witness` must be a witness, and `requirement` must be the binding of a
    /// requirement of an interface. When `witness` is not abstract, `requirement`
    /// must be the conformance requirement of a base of an interface, and the result
    /// is an implied witness. No `DynamicMemberRef` stands for any other requirement
    /// through a path to a conformance of a nominal type or through an implied witness:
    /// such a requirement is what the nominal type provides for it, which a fact of
    /// `Satisfaction` states.
    ///
    const Value* getDynamicMemberRef(const Value* witness, const DeclBinding* requirement);

    /// Get the reference to what the generic declaration of the path `generic` wraps,
    /// at the generic arguments `arguments`.
    ///
    /// `generic` must reach a generic content, and `arguments` must hold one value for
    /// each generic parameter of that content, in the order of the parameters. No
    /// argument may have an error.
    ///
    const Value* getSpecializedValue(const Value* generic, ConstArrayView<const Value*> arguments);

    /// Get what `value` is at the generic arguments of `path`: `value`, with each
    /// reference to a generic parameter replaced by the argument that a
    /// `SpecializedValue` on `path` gives that parameter.
    ///
    /// The `SpecializedValue`s on a path are the path itself and each path that it goes
    /// through. A reference to a generic parameter of a declaration that none of them
    /// specializes stays as it is, so the function returns `value` itself for a path
    /// without a `SpecializedValue`.
    ///
    /// A reference to a requirement through a witness parameter that gets a
    /// conformance as its argument becomes what `reducer` gives for the requirement,
    /// and so does each step of a reference through a chain of conformance
    /// requirements. The reference becomes the error value when `reducer` gives the
    /// error value for a conformance requirement of the chain.
    ///
    /// A stuck call becomes what `getCallValue` gives for its arguments after the
    /// replacement, which is a constant when the replacement makes each of them a
    /// constant and the operation of the call gives a value for those constants.
    ///
    /// Where a replacement puts an error into a generic argument, the reference with
    /// that argument becomes the error value, and so does a member of that reference.
    /// A conformance proposition whose interface or conforming type gets an error
    /// becomes the error value as well.
    ///
    const Value* substituteArgumentsOfPath(
        const Value* value,
        const Value* path,
        RequirementReducer& reducer);

    /// Get what `value`, which is stated in terms of the parameters of an interface,
    /// is for `witness`, a witness of the conformance proposition `proposition`.
    /// The function replaces three kinds of reference in `value`:
    ///
    /// - A reference to the conforming type of the interface becomes the conforming
    ///   type of the proposition.
    /// - A reference to a generic parameter becomes the argument that the path to the
    ///   interface in the proposition gives that parameter, as
    ///   `substituteArgumentsOfPath` replaces it.
    /// - A reference to the self witness parameter of the interface becomes `witness`. A
    ///   reference to a requirement through the self witness is then one through
    ///   `witness`, or what `reducer` gives for the requirement when `witness` is not
    ///   abstract: a path to a conformance of a nominal type, or an implied witness.
    ///
    /// For `interface IBox<T> { func get() -> T; }` and a witness of the proposition
    /// `IntBox : IBox<Int>`, the function type of `get` becomes `(IntBox) -> Int`.
    ///
    /// `witness` must be a witness.
    ///
    const Value* substituteArgumentsOfWitness(
        const Value* value,
        const Value* witness,
        const Value* proposition,
        RequirementReducer& reducer);

    //
    // Constants
    //

    /// Get the integer constant of the type `type` with the value `value`.
    ///
    const Value* getIntValue(const Value* type, int64_t value);

    /// Get the value of a call of the function of the path `callee` with the arguments
    /// `arguments`, whose result has the type `type`.
    ///
    /// The function must state a known operation, as `findKnownOperationOfFunction`
    /// reads it, and `arguments` must hold one value without an error for each
    /// parameter of the function, in the order of the parameters. The result is the
    /// constant that `tryComputeKnownOperation` gives for the arguments, when each
    /// argument is a constant and the operation gives a value for them, and the stuck
    /// call of the function with the arguments otherwise.
    ///
    const Value* getCallValue(
        const Value* type,
        const Value* callee,
        ConstArrayView<const Value*> arguments);

    /// Get the floating-point constant of the type `type` with the value `value`.
    ///
    const Value* getFloatValue(const Value* type, double value);

    /// Get the Boolean constant of the type `type` with the value `value`.
    ///
    const Value* getBoolValue(const Value* type, bool value);

    /// Get the string constant of the type `type` with the text `text`, which need not
    /// outlive the call.
    ///
    const Value* getStringValue(const Value* type, UnownedStringSlice text);

    //
    // The value that stands for an error
    //

    /// Get the error value, which stands for something that the checker has already
    /// reported.
    ///
    const Value* getErrorValue() const { return m_errorValue; }

private:
    /// A value as the key of the table: two keys are equal when their values have the
    /// same structure.
    ///
    struct Key
    {
        const Value* value;
        bool operator==(const Key& other) const;
        HashCode64 getHashCode() const;
    };

    /// Get the one value of the table with the class `valueClass`, the operands
    /// `operands` and the payload `payload`, and create it when the table does not hold
    /// it yet. For a class that stores its classifier, the classifier is the first of
    /// `operands`.
    ///
    const Value* getUniqueValue(
        ValueClass valueClass,
        ConstArrayView<const Value*> operands,
        const ValuePayload& payload);

    /// Get the constant of the class `valueClass` and of the type `type` whose value
    /// `payload` holds.
    ///
    const Value* getConstant(ValueClass valueClass, const Value* type, const ValuePayload& payload);

    /// What a substitution works with: what it puts in the place of the references to
    /// parameters in a value, and the reducer that it asks what a requirement is
    /// through a conformance.
    ///
    struct ArgumentsOfParams
    {
        /// The path whose `SpecializedValue`s give the arguments of the generic
        /// parameters.
        ///
        const Value* path = nullptr;

        /// The binding of the conforming type of an interface, or null when the
        /// substitution leaves each reference to a conforming type as it is.
        ///
        const DeclBinding* conformingTypeParam = nullptr;

        /// The type that takes the place of each reference to `conformingTypeParam`,
        /// or null when `conformingTypeParam` is null.
        ///
        const Value* conformingType = nullptr;

        /// The binding of the self witness parameter of an interface, or null when
        /// the substitution leaves each reference to a self witness parameter as it
        /// is.
        ///
        const DeclBinding* selfWitnessParam = nullptr;

        /// The witness that takes the place of each reference to `selfWitnessParam`,
        /// or null when `selfWitnessParam` is null.
        ///
        const Value* witness = nullptr;

        /// The reducer that says what a requirement is through a conformance.
        ///
        RequirementReducer* reducer = nullptr;
    };

    /// Get `value` with each parameter that it mentions, at any depth among its
    /// operands, replaced by what `argumentsOfParams` gives the parameter.
    ///
    const Value* substituteInOperands(
        const Value* value,
        const ArgumentsOfParams& argumentsOfParams);

    MemoryArena& m_arena;
    Dictionary<Key, const Value*> m_values;

    //
    // The values that depend on no declaration and on no program text, which every
    // compile needs and the constructor creates.
    //

    const Value* m_universeOfValues = nullptr;
    const Value* m_kindOfProperTypes = nullptr;
    const Value* m_kindOfPropositions = nullptr;
    const Value* m_kindOfInterfaces = nullptr;
    const Value* m_kindOfContracts = nullptr;
    const Value* m_typeOfModules = nullptr;
    const Value* m_unitType = nullptr;
    const Value* m_errorValue = nullptr;
};

/// Append `value` to `builder`, in a form for a person to read.
///
/// The form follows the source text where the source text has a form:
///
/// - A universe is written as `Universe(n)`, and a kind and `TypeOfModules` as the name
///   of its value class.
/// - A function type is written as its parameter types between parentheses, `->`, and
///   its result type, as in `(Int, inout Float) -> Bool`, with `throws` and the error
///   type between the parentheses and the arrow when it has one. A parameter type has
///   its passing mode before it unless the mode is `in`.
/// - A tuple type is written as its element types between parentheses.
/// - A conformance proposition is written as its conforming type, ` : `, and its
///   interface, as in `S : I`.
/// - A path is written as the names of the declarations on it, with a `.` between two.
///   A declaration without a name is written as the name of its content class between
///   angle brackets, apart from the conforming type of an interface, which is written
///   as `This`. The generic arguments of a `SpecializedValue` for the declared
///   parameters follow the name of its generic declaration between angle brackets, as
///   in `Box<Int>.get`. The arguments for the witness parameters are left out, so two
///   values that differ in a witness alone have one text.
/// - A requirement through a witness is written after the conforming type of the
///   proposition of the witness, as the source text names that type:
///   - `T.m`, through the witness parameter of the constraint that the type
///     parameter `T` states after its name
///   - `T.A.m`, through the witness parameter of a `where` clause with the subject
///     `T.A`: the subject as the source text of the clause spells it, which can
///     differ from the text of the same type that a value reaches in another way
///   - `m`, through the self witness of an interface, as the declarations of the
///     interface name it
///   - `T.A.m`, through the conformance requirement of a base of the associated
///     type `T.A`
///   - `T.m`, through a witness that `T` conforms to a base of an interface: the
///     conformance requirement of that base, through a witness that `T` conforms to
///     the interface
/// - A constant is written as a literal, with the text of a string between quotes and
///   without escapes, and the error value as `<error>`.
///
/// `value` must not be null.
///
void appendValue(StringBuilder& builder, const Value* value);

} // namespace SlangRemastered
