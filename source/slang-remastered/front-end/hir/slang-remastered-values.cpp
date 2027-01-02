// slang-remastered-values.cpp
#include "slang-remastered/front-end/hir/slang-remastered-values.h"

#include "slang-remastered/front-end/hir/slang-remastered-class-hierarchy.h"
#include "slang-remastered/front-end/hir/slang-remastered-value-refs.h"

#include <string.h>

//
// # Values
//
// This file implements the values of the HIR, which `hir.md` describes. It has four
// parts:
//
// - The table of the value classes, which a text template generates from the schema
//   `slang-remastered-value-defs.lua`
// - The functions that read the parts of a value
// - The `ValueTable`, which makes values unique
// - The printer of a value
//
// Every value comes into being in one function, `ValueTable::getUniqueValue`. The
// function computes the level of the value, checks what every value has to satisfy,
// and looks for an existing value of the same structure before it creates one. The
// functions of the table that get a value of one class only put its operands and its
// payload into the encoding of that class. `ValueTable::getCallValue` is the exception:
// it gives the constant that a call computes where it can, and a stuck call otherwise.
//

namespace SlangRemastered
{

namespace
{

// clang-format off
#if 0 // FIDDLE TEMPLATE:
% local schema = require("source/slang-remastered/front-end/hir/slang-remastered-value-defs.lua")
%
% -- The name of the enumerator for `word`, a word of the schema that begins with a
% -- lower-case letter.
% local function getEnumeratorName(word)
%     return word:sub(1, 1):upper() .. word:sub(2)
% end

/// The `ValueClassInfo` of each class, at the index that is the value of the class.
///
const ValueClassInfo kValueClassInfos[] = {
% for _, class in ipairs(schema.classes) do
%     local hasComputedLevel = class.level == "computed"
%     local level = "0"
%     if class.level == "any" then
%         level = "kAnyValueLevel"
%     elseif math.type(class.level) == "integer" then
%         level = tostring(class.level)
%     end
    {
        .name = "$(class.name)",
        .isAbstract = $(class.isAbstract and "true" or "false"),
        .containedClassCount = $(class.containedClassCount),
        .classifierSource = ValueClassifierSource::$(getEnumeratorName(class.classifier or "none")),
        .payloadKind = ValuePayloadKind::$(getEnumeratorName(class.payload or "none")),
        .hasComputedLevel = $(hasComputedLevel and "true" or "false"),
        .level = $(level),
    },
% end
};
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 0
#include "slang-remastered/front-end/hir/slang-remastered-values.cpp.fiddle"
#endif // FIDDLE END
// clang-format on

static_assert(SLANG_COUNT_OF(kValueClassInfos) == size_t(ValueClass::Count));

/// The flag of the payload of a `FuncType` that says that the function throws errors,
/// so that the operand after the result type is the type of those errors.
///
const uint64_t kFuncTypeThrowsFlag = 1;

} // namespace

//
// ## Value Classes
//

const ValueClassInfo& getValueClassInfo(ValueClass valueClass)
{
    SLANG_ASSERT(valueClass < ValueClass::Count);
    return kValueClassInfos[Index(valueClass)];
}

bool isSameOrContainedClass(ValueClass valueClass, ValueClass outerClass)
{
    return isIndexOfSameOrContainedClass(
        Index(valueClass),
        Index(outerClass),
        getValueClassInfo(outerClass).containedClassCount);
}

const char* getKeywordOfPassingMode(PassingMode passingMode)
{
    switch (passingMode)
    {
    case PassingMode::In:
        return "in";
    case PassingMode::Out:
        return "out";
    case PassingMode::InOut:
        return "inout";
    case PassingMode::Ref:
        return "ref";
    case PassingMode::Borrow:
        return "borrow";
    }
    SLANG_UNEXPECTED("a value that is not a passing mode");
}

bool doValuesHaveSameHead(const Value* first, const Value* second)
{
    if (first->valueClass != second->valueClass)
        return false;
    if (first->operands.getCount() != second->operands.getCount())
        return false;
    if (first->payload.binding != second->payload.binding)
        return false;
    if (first->payload.bits != second->payload.bits)
        return false;
    return first->payload.text == second->payload.text;
}

bool hasFormOfArrayType(const Value* type)
{
    if (!isValueOfClass(type, ValueClass::SpecializedValue))
        return false;
    return getArgumentsOfSpecializedValue(type).getCount() == 2;
}

const Value* getElementTypeOfArrayType(const Value* arrayType)
{
    SLANG_ASSERT(hasFormOfArrayType(arrayType));
    return getArgumentsOfSpecializedValue(arrayType)[0];
}

const Value* getElementCountOfArrayType(const Value* arrayType)
{
    SLANG_ASSERT(hasFormOfArrayType(arrayType));
    return getArgumentsOfSpecializedValue(arrayType)[1];
}

bool hasFormOfVectorType(const Value* type)
{
    return hasFormOfArrayType(type);
}

const Value* getElementTypeOfVectorType(const Value* vectorType)
{
    return getElementTypeOfArrayType(vectorType);
}

const Value* getElementCountOfVectorType(const Value* vectorType)
{
    return getElementCountOfArrayType(vectorType);
}

bool hasFormOfStructuredBufferType(const Value* type)
{
    if (!isValueOfClass(type, ValueClass::SpecializedValue))
        return false;
    return getArgumentsOfSpecializedValue(type).getCount() == 1;
}

const Value* getElementTypeOfStructuredBufferType(const Value* structuredBufferType)
{
    SLANG_ASSERT(hasFormOfStructuredBufferType(structuredBufferType));
    return getArgumentsOfSpecializedValue(structuredBufferType)[0];
}

bool hasFormOfParameterGroupType(const Value* type)
{
    return hasFormOfStructuredBufferType(type);
}

const Value* getElementTypeOfParameterGroupType(const Value* parameterGroupType)
{
    return getElementTypeOfStructuredBufferType(parameterGroupType);
}

bool doesValueHaveError(const Value* value)
{
    if (isErrorValue(value))
        return true;

    // A tuple type and a function type are built from other types, and can have a
    // type with an error as a part. A reference to a generic declaration is built
    // from its generic arguments as well, and no such reference holds an argument
    // with an error: `getSpecializedValue` accepts none, and a substitution that
    // gives an argument an error gives the error value for the whole reference.
    //
    if (isValueOfClass(value, ValueClass::TupleType))
    {
        for (const Value* elementType : getElementsOfTupleType(value))
        {
            if (doesValueHaveError(elementType))
                return true;
        }
        return false;
    }
    if (isValueOfClass(value, ValueClass::FuncType))
    {
        for (const Value* param : getParamsOfFuncType(value))
        {
            if (doesValueHaveError(getTypeOfFuncTypeParam(param)))
                return true;
        }
        if (doesValueHaveError(getResultTypeOfFuncType(value)))
            return true;
        const Value* errorType = getErrorTypeOfFuncType(value);
        if (!errorType)
            return false;
        return doesValueHaveError(errorType);
    }
    return false;
}

bool doesPassingModeTakePlace(PassingMode passingMode)
{
    switch (passingMode)
    {
    case PassingMode::Out:
    case PassingMode::InOut:
    case PassingMode::Ref:
        return true;

    case PassingMode::In:
    case PassingMode::Borrow:
        return false;
    }
    SLANG_UNEXPECTED("a value that is not a passing mode");
}

//
// ## The Parts of a Value
//

const Value* getStoredClassifier(const Value* value)
{
    const ValueClassInfo& classInfo = getValueClassInfo(value->valueClass);
    if (classInfo.classifierSource != ValueClassifierSource::Stored)
        return nullptr;
    return value->operands[0];
}

ConstArrayView<const Value*> getOperandsAfterClassifier(const Value* value)
{
    const ConstArrayView<const Value*> operands = value->operands;
    if (!getStoredClassifier(value))
        return operands;
    return makeConstArrayView(operands.getBuffer() + 1, operands.getCount() - 1);
}

const Value* getResultTypeOfFuncType(const Value* funcType)
{
    SLANG_ASSERT(funcType->valueClass == ValueClass::FuncType);
    return getOperandsAfterClassifier(funcType)[0];
}

const Value* getErrorTypeOfFuncType(const Value* funcType)
{
    SLANG_ASSERT(funcType->valueClass == ValueClass::FuncType);
    if ((funcType->payload.bits & kFuncTypeThrowsFlag) == 0)
        return nullptr;
    return getOperandsAfterClassifier(funcType)[1];
}

ConstArrayView<const Value*> getParamsOfFuncType(const Value* funcType)
{
    // The parameters follow the result type, and the error type when there is one.
    //
    SLANG_ASSERT(funcType->valueClass == ValueClass::FuncType);
    const ConstArrayView<const Value*> operands = getOperandsAfterClassifier(funcType);
    const Index firstParam = getErrorTypeOfFuncType(funcType) ? 2 : 1;
    return makeConstArrayView(operands.getBuffer() + firstParam, operands.getCount() - firstParam);
}

ConstArrayView<const Value*> getDeclaredParamsOfFuncType(
    const Value* funcType,
    const DeclBinding* binding)
{
    const ConstArrayView<const Value*> params = getParamsOfFuncType(funcType);
    if (getInstanceSourceOfCallable(binding) != InstanceSource::Receiver)
        return params;
    return params.tail(1);
}

const Value* getTypeOfInstanceParamOfFuncType(const Value* funcType, const DeclBinding* binding)
{
    SLANG_ASSERT(getInstanceSourceOfCallable(binding) == InstanceSource::Receiver);
    return getTypeOfFuncTypeParam(getParamsOfFuncType(funcType)[0]);
}

PassingMode getPassingModeOfInstanceOfFunction(const DeclBinding* function)
{
    SLANG_ASSERT(getInstanceSourceOfCallable(function) == InstanceSource::Receiver);
    return doesFunctionStateMutating(function) ? PassingMode::InOut : PassingMode::In;
}

PassingMode getPassingModeOfFuncTypeParam(const Value* param)
{
    SLANG_ASSERT(param->valueClass == ValueClass::FuncTypeParam);
    return PassingMode(param->payload.bits);
}

const Value* getTypeOfFuncTypeParam(const Value* param)
{
    SLANG_ASSERT(param->valueClass == ValueClass::FuncTypeParam);
    return param->operands[0];
}

ConstArrayView<const Value*> getElementsOfTupleType(const Value* tupleType)
{
    SLANG_ASSERT(tupleType->valueClass == ValueClass::TupleType);
    return getOperandsAfterClassifier(tupleType);
}

const Value* getGenericOfGenericClassifier(const Value* genericClassifier)
{
    SLANG_ASSERT(genericClassifier->valueClass == ValueClass::GenericClassifier);
    return genericClassifier->operands[0];
}

const Value* getInterfaceOfConformanceProposition(const Value* proposition)
{
    SLANG_ASSERT(proposition->valueClass == ValueClass::ConformanceProposition);
    return getOperandsAfterClassifier(proposition)[0];
}

const Value* getConformingTypeOfConformanceProposition(const Value* proposition)
{
    SLANG_ASSERT(proposition->valueClass == ValueClass::ConformanceProposition);
    return getOperandsAfterClassifier(proposition)[1];
}

const DeclBinding* getBindingOfPath(const Value* path)
{
    SLANG_ASSERT(isValueOfClass(path, ValueClass::Path));

    // A `SpecializedValue` holds no binding of its own: its declaration is the generic
    // declaration that its first operand refers to.
    //
    if (path->valueClass == ValueClass::SpecializedValue)
        return getBindingOfPath(path->operands[0]);
    return path->payload.binding;
}

const DeclContent* getContentOfPath(const Value* path)
{
    const DeclContent* content = getBindingOfPath(path)->content;
    if (path->valueClass != ValueClass::SpecializedValue)
        return content;
    SLANG_ASSERT(content->contentClass == DeclContentClass::Generic);
    return content->innerContent;
}

const Value* getBaseOfPath(const Value* path)
{
    SLANG_ASSERT(isValueOfClass(path, ValueClass::Path));
    if (path->valueClass == ValueClass::DirectDeclRef)
        return nullptr;
    return path->operands[0];
}

bool isPathToContentOfClass(const Value* value, DeclContentClass contentClass)
{
    // Only a path reaches a content.
    //
    if (!isValueOfClass(value, ValueClass::Path))
        return false;
    return isSameOrContainedClass(getContentOfPath(value)->contentClass, contentClass);
}

bool isNominalType(const Value* value)
{
    return NominalTypeDeclContent::contains(value);
}

bool ProperType::contains(const Value* value)
{
    // The error value stands in for a value of any classifier.
    //
    if (isErrorValue(value))
        return true;

    // A type is a value of the level 1, so a value of another level is no proper type.
    //
    if (value->level != 1)
        return false;

    // A path does not store its classifier: the content class of the declaration that
    // it reaches says whether the path is a type with values of its own. An associated
    // type is reached through a witness, and the path through the witness reaches the
    // content of the associated type. The conforming type of an interface has values,
    // and the name `This` denotes it inside the interface.
    //
    if (isValueOfClass(value, ValueClass::Path))
    {
        switch (getContentOfPath(value)->contentClass)
        {
        case DeclContentClass::Struct:
        case DeclContentClass::Enum:
        case DeclContentClass::AssociatedType:
        case DeclContentClass::GenericTypeParam:
        case DeclContentClass::ConformingTypeParam:
            return true;
        default:
            return false;
        }
    }

    // Any other value is a proper type when it stores the kind of proper types as its
    // classifier. Three classes store no classifier, and a value of none of them is a
    // proper type: a universe, a `FuncTypeParam`, which is a part of the encoding of a
    // function type, and a `GenericClassifier`, which classifies one generic
    // declaration and no value of a program.
    //
    const Value* classifier = getStoredClassifier(value);
    if (!classifier)
        return false;
    return classifier->valueClass == ValueClass::KindOfProperTypes;
}

bool Interface::contains(const Value* value)
{
    // The error value stands in for a value of any classifier.
    //
    if (isErrorValue(value))
        return true;
    return InterfaceDeclContent::contains(value);
}

bool Kind::contains(const Value* value)
{
    // The error value stands in for a value of any level.
    //
    if (isErrorValue(value))
        return true;
    return value->level == 2;
}

bool isAbstractWitness(const Value* value)
{
    if (!isValueOfClass(value, ValueClass::Path))
        return false;

    switch (getContentOfPath(value)->contentClass)
    {
    case DeclContentClass::WitnessParam:
        return true;

    // The reference to a conformance requirement is a `DynamicMemberRef`, and it is
    // an abstract witness when the witness that it goes through is one.
    //
    case DeclContentClass::ConformanceRequirement:
        return isAbstractWitness(getBaseOfPath(value));

    default:
        return false;
    }
}

/// Get the path that the witness `witness` is, or that its references to conformance
/// requirements lead back to: a path to a witness parameter or to a conformance of a
/// nominal type.
///
static const Value* getRootOfWitness(const Value* witness)
{
    while (witness->valueClass == ValueClass::DynamicMemberRef)
        witness = getBaseOfPath(witness);
    return witness;
}

const Value* getRootOfAbstractWitness(const Value* witness)
{
    SLANG_ASSERT(isAbstractWitness(witness));
    return getRootOfWitness(witness);
}

bool isImpliedWitness(const Value* value)
{
    if (!ConformanceRequirementDeclContent::contains(value))
        return false;

    // The reference goes through a witness. A witness that is not abstract is a path
    // to a conformance of a nominal type, or an implied witness.
    //
    return !isAbstractWitness(getBaseOfPath(value));
}

const Value* getPathToStatedConformance(const Value* witness)
{
    const Value* root = getRootOfWitness(witness);
    SLANG_ASSERT(ConformanceDeclContent::contains(root));
    return root;
}

bool isWitness(const Value* value)
{
    if (!isValueOfClass(value, ValueClass::Path))
        return false;
    switch (getContentOfPath(value)->contentClass)
    {
    // A path to a witness parameter or to a conformance of a nominal type is a witness,
    // and so is the reference to a conformance requirement, through either kind of
    // witness.
    //
    case DeclContentClass::WitnessParam:
    case DeclContentClass::Conformance:
    case DeclContentClass::ConformanceRequirement:
        return true;
    default:
        return false;
    }
}

/// Does the path `path` have generic arguments: is `path`, or a path that it goes
/// through, a `SpecializedValue`?
///
static bool doesPathHaveGenericArguments(const Value* path)
{
    SLANG_ASSERT(isValueOfClass(path, ValueClass::Path));
    for (const Value* part = path; part; part = getBaseOfPath(part))
    {
        if (part->valueClass == ValueClass::SpecializedValue)
            return true;
    }
    return false;
}

ConstArrayView<const Value*> getArgumentsOfSpecializedValue(const Value* specializedValue)
{
    SLANG_ASSERT(specializedValue->valueClass == ValueClass::SpecializedValue);
    return specializedValue->operands.tail(1);
}

int64_t getIntegerOfIntValue(const Value* intValue)
{
    SLANG_ASSERT(intValue->valueClass == ValueClass::IntValue);
    return int64_t(intValue->payload.bits);
}

const Value* getCalleeOfCallValue(const Value* callValue)
{
    // A `CallValue` holds the type of its result, then the path to the function, and
    // then the arguments.
    //
    SLANG_ASSERT(callValue->valueClass == ValueClass::CallValue);
    return callValue->operands[1];
}

ConstArrayView<const Value*> getArgumentsOfCallValue(const Value* callValue)
{
    SLANG_ASSERT(callValue->valueClass == ValueClass::CallValue);
    return callValue->operands.tail(2);
}

double getNumberOfFloatValue(const Value* floatValue)
{
    // The payload holds the bits of the number, as `ValueTable::getFloatValue` stores
    // them.
    //
    SLANG_ASSERT(floatValue->valueClass == ValueClass::FloatValue);
    double number;
    static_assert(sizeof(number) == sizeof(floatValue->payload.bits));
    memcpy(&number, &floatValue->payload.bits, sizeof(number));
    return number;
}

bool getTruthValueOfBoolValue(const Value* boolValue)
{
    SLANG_ASSERT(boolValue->valueClass == ValueClass::BoolValue);
    return boolValue->payload.bits != 0;
}

//
// ## The Table
//

bool ValueTable::Key::operator==(const Key& other) const
{
    // Two values have the same structure when they agree in their class, in their
    // operands, and in their payload. The operands are unique values themselves, so
    // they are the same exactly when their addresses are.
    //
    const Value* first = value;
    const Value* second = other.value;
    if (!doValuesHaveSameHead(first, second))
        return false;
    for (Index i = 0; i < first->operands.getCount(); i++)
    {
        if (first->operands[i] != second->operands[i])
            return false;
    }
    return true;
}

HashCode64 ValueTable::Key::getHashCode() const
{
    HashCode64 hash = HashCode64(value->valueClass);
    for (const Value* operand : value->operands)
        hash = combineHash(hash, HashCode64(uintptr_t(operand)));
    hash = combineHash(hash, HashCode64(uintptr_t(value->payload.binding)));
    hash = combineHash(hash, HashCode64(value->payload.bits));
    hash = combineHash(hash, HashCode64(value->payload.text.getHashCode()));
    return hash;
}

ValueTable::ValueTable(MemoryArena& arena)
    : m_arena(arena)
{
    // The values that depend on no declaration and on no program text exist from the
    // start, so that a client reads them without a search. A kind is a value of level 2, which
    // `Universe(2)` classifies, and `TypeOfModules` is a type, which `Universe(1)`
    // classifies.
    //
    const ConstArrayView<const Value*> noOperands;
    m_universeOfValues = getUniqueValue(ValueClass::UniverseOfValues, noOperands, ValuePayload());
    m_errorValue = getUniqueValue(ValueClass::ErrorValue, noOperands, ValuePayload());

    const Value* universeOfKinds = getUniverse(2);
    const ConstArrayView<const Value*> operandsOfKind = makeConstArrayView(&universeOfKinds, 1);
    m_kindOfProperTypes =
        getUniqueValue(ValueClass::KindOfProperTypes, operandsOfKind, ValuePayload());
    m_kindOfPropositions =
        getUniqueValue(ValueClass::KindOfPropositions, operandsOfKind, ValuePayload());
    m_kindOfInterfaces =
        getUniqueValue(ValueClass::KindOfInterfaces, operandsOfKind, ValuePayload());
    m_kindOfContracts = getUniqueValue(ValueClass::KindOfContracts, operandsOfKind, ValuePayload());

    const Value* universeOfTypes = getUniverse(1);
    m_typeOfModules = getUniqueValue(
        ValueClass::TypeOfModules,
        makeConstArrayView(&universeOfTypes, 1),
        ValuePayload());
    m_unitType = getTupleType(ConstArrayView<const Value*>());
}

/// Get the level of a value of the class `valueClass` with the operands `operands` and
/// the payload `payload`.
///
static ValueLevel getLevelOfValue(
    ValueClass valueClass,
    ConstArrayView<const Value*> operands,
    const ValuePayload& payload)
{
    const ValueClassInfo& classInfo = getValueClassInfo(valueClass);
    if (!classInfo.hasComputedLevel)
        return classInfo.level;

    switch (valueClass)
    {
    // `Universe(n + 1)` classifies the values of level `n + 1`, of which `Universe(n)`
    // is one, so each universe lies one level above the one before it.
    //
    case ValueClass::SuccessorUniverse:
        return ValueLevel(operands[0]->level + 1);

    // A classifier lies one level above what it classifies, which is the path to a
    // generic declaration for a `GenericClassifier`.
    //
    case ValueClass::GenericClassifier:
        return ValueLevel(operands[0]->level + 1);

    // A path is a type when the declaration that it reaches declares a type, and an
    // ordinary value otherwise. The leaf content decides, so a path to a generic
    // struct has the level of a type as well. The level alone therefore does not
    // show that a path is a type that a variable can have: the code that needs to
    // know looks at the content that `getContentOfPath` gives for the path.
    //
    case ValueClass::DirectDeclRef:
    case ValueClass::StaticMemberRef:
    case ValueClass::DynamicMemberRef:
        {
            const DeclContentClass contentClass = getLeafContent(payload.binding)->contentClass;
            return getDeclContentClassInfo(contentClass).denotesType ? 1 : 0;
        }

    // A `SpecializedValue` reaches the leaf content of its generic declaration, so it
    // has the level of the path to that declaration.
    //
    case ValueClass::SpecializedValue:
        return operands[0]->level;

    default:
        SLANG_UNEXPECTED("a value class whose level the schema gives");
    }
}

/// Get the value of the class `valueClass` with the operands `operands` and the payload
/// `payload`.
///
/// `operands` holds the classifier of the value first, when the class stores its
/// classifier. Neither `operands` nor the text of `payload` need outlive the call.
///
const Value* ValueTable::getUniqueValue(
    ValueClass valueClass,
    ConstArrayView<const Value*> operands,
    const ValuePayload& payload)
{
    const ValueClassInfo& classInfo = getValueClassInfo(valueClass);
    SLANG_ASSERT(!classInfo.isAbstract);

    Value candidate;
    candidate.valueClass = valueClass;
    candidate.level = getLevelOfValue(valueClass, operands, payload);
    candidate.operands = operands;
    candidate.payload = payload;

    // The classifier of a value lies one level above the value. The error value can
    // stand in for a classifier that the checker could not work out.
    //
    if (classInfo.classifierSource == ValueClassifierSource::Stored)
    {
        SLANG_ASSERT(operands.getCount() >= 1);
        SLANG_ASSERT(isValueOfLevel(operands[0], ValueLevel(candidate.level + 1)));
    }

    // A value with this structure may exist already, and then it is the result.
    //
    if (const Value** existingValue = m_values.tryGetValue(Key{&candidate}))
        return *existingValue;

    // Otherwise the candidate becomes a value of the table. Its operands and its text
    // belong to the caller, so the value gets copies that live as long as it does.
    //
    Value* value = new (m_arena.allocateAligned(sizeof(Value), alignof(Value))) Value(candidate);
    if (operands.getCount() != 0)
    {
        value->operands = makeConstArrayView(
            m_arena.allocateAndCopyArray(operands.getBuffer(), size_t(operands.getCount())),
            operands.getCount());
    }
    if (payload.text.getLength() != 0)
    {
        const char* text =
            m_arena.allocateAndCopyArray(payload.text.begin(), size_t(payload.text.getLength()));
        value->payload.text = UnownedStringSlice(text, size_t(payload.text.getLength()));
    }
    m_values.add(Key{value}, value);
    return value;
}

const Value* ValueTable::getUniverse(ValueLevel level)
{
    // `Universe(0)` is a value of its own class, and each further universe is the
    // successor of the one below it.
    //
    SLANG_ASSERT(level >= 0);
    const Value* universe = m_universeOfValues;
    for (ValueLevel i = 0; i < level; i++)
    {
        universe = getUniqueValue(
            ValueClass::SuccessorUniverse,
            makeConstArrayView(&universe, 1),
            ValuePayload());
    }
    return universe;
}

const Value* ValueTable::getFuncType(
    ConstArrayView<FuncTypeParamDesc> params,
    const Value* resultType,
    const Value* errorType)
{
    // The operands of a function type are its classifier, its result type, its error
    // type when it has one, and one `FuncTypeParam` for each parameter.
    //
    List<const Value*> operands;
    operands.add(m_kindOfProperTypes);

    SLANG_ASSERT(isValueOfLevel(resultType, 1));
    operands.add(resultType);

    ValuePayload payload;
    if (errorType)
    {
        SLANG_ASSERT(isValueOfLevel(errorType, 1));
        operands.add(errorType);
        payload.bits = kFuncTypeThrowsFlag;
    }

    for (const FuncTypeParamDesc& param : params)
    {
        SLANG_ASSERT(isValueOfLevel(param.type, 1));
        ValuePayload payloadOfParam;
        payloadOfParam.bits = uint64_t(param.passingMode);
        operands.add(getUniqueValue(
            ValueClass::FuncTypeParam,
            makeConstArrayView(&param.type, 1),
            payloadOfParam));
    }
    return getUniqueValue(
        ValueClass::FuncType,
        makeConstArrayView(operands.getBuffer(), operands.getCount()),
        payload);
}

const Value* ValueTable::getTupleType(ConstArrayView<const Value*> elementTypes)
{
    List<const Value*> operands;
    operands.add(m_kindOfProperTypes);
    for (const Value* elementType : elementTypes)
    {
        SLANG_ASSERT(isValueOfLevel(elementType, 1));
        operands.add(elementType);
    }
    return getUniqueValue(
        ValueClass::TupleType,
        makeConstArrayView(operands.getBuffer(), operands.getCount()),
        ValuePayload());
}

const Value* ValueTable::getGenericClassifier(const Value* generic)
{
    SLANG_ASSERT(GenericDeclContent::contains(generic));
    return getUniqueValue(
        ValueClass::GenericClassifier,
        makeConstArrayView(&generic, 1),
        ValuePayload());
}

const Value* ValueTable::getConformanceProposition(
    const Value* interfaceReference,
    const Value* conformingType)
{
    SLANG_ASSERT(InterfaceDeclContent::contains(interfaceReference));
    SLANG_ASSERT(isValueOfLevel(conformingType, 1));
    const Value* const operands[] = {m_kindOfPropositions, interfaceReference, conformingType};
    return getUniqueValue(
        ValueClass::ConformanceProposition,
        makeConstArrayView(operands, SLANG_COUNT_OF(operands)),
        ValuePayload());
}

const Value* ValueTable::getDirectDeclRef(const DeclBinding* binding)
{
    ValuePayload payload;
    payload.binding = binding;
    return getUniqueValue(ValueClass::DirectDeclRef, ConstArrayView<const Value*>(), payload);
}

const Value* ValueTable::getStaticMemberRef(const Value* base, const DeclBinding* member)
{
    SLANG_ASSERT(isValueOfClass(base, ValueClass::Path));

    // A path to a declaration through another base would be a second value for the
    // declaration, and values are compared by their addresses. The content that owns
    // the scope of a member of a generic declaration is the content that the generic
    // content wraps, which only a `SpecializedValue` reaches.
    //
    SLANG_ASSERT(member->scope->owner == getContentOfPath(base));
    ValuePayload payload;
    payload.binding = member;
    return getUniqueValue(ValueClass::StaticMemberRef, makeConstArrayView(&base, 1), payload);
}

const Value* ValueTable::getDynamicMemberRef(const Value* witness, const DeclBinding* requirement)
{
    SLANG_ASSERT(isWitness(witness));
    SLANG_ASSERT(requirement->scope->owner->contentClass == DeclContentClass::Interface);

    // A requirement through a witness that is not abstract is replaced by what the
    // nominal type provides for it. The one reference that stays is an implied witness,
    // which is what the nominal type provides for the conformance requirement of a base
    // of an interface to which it has no stated conformance.
    //
    if (!isAbstractWitness(witness))
    {
        SLANG_ASSERT(
            requirement->content->contentClass == DeclContentClass::ConformanceRequirement);
        SLANG_ASSERT(isConformanceRequirementOfBaseOfInterface(requirement));
    }
    ValuePayload payload;
    payload.binding = requirement;
    return getUniqueValue(ValueClass::DynamicMemberRef, makeConstArrayView(&witness, 1), payload);
}

const Value* ValueTable::getSpecializedValue(
    const Value* generic,
    ConstArrayView<const Value*> arguments)
{
    SLANG_ASSERT(isValueOfClass(generic, ValueClass::Path));
    const DeclContent* genericContent = getContentOfPath(generic);
    SLANG_ASSERT(genericContent->contentClass == DeclContentClass::Generic);
    SLANG_ASSERT(arguments.getCount() == genericContent->parameterScope->bindings.getCount());

    List<const Value*> operands;
    operands.add(generic);
    for (const Value* argument : arguments)
    {
        SLANG_ASSERT(!doesValueHaveError(argument));
        operands.add(argument);
    }
    return getUniqueValue(
        ValueClass::SpecializedValue,
        makeConstArrayView(operands.getBuffer(), operands.getCount()),
        ValuePayload());
}

namespace
{

/// Find the argument that a `SpecializedValue` on `path` gives the generic parameter of
/// `binding`. Returns null when `binding` is no binding of a generic parameter, or when
/// no `SpecializedValue` on `path` specializes the declaration of the parameter.
///
const Value* findArgumentOfGenericParam(const Value* path, const DeclBinding* binding)
{
    if (!isSameOrContainedClass(binding->content->contentClass, DeclContentClass::GenericParam))
        return nullptr;

    // The self witness parameter of an interface is a witness parameter that is no
    // generic parameter: it stands in the parameter scope of the interface, and no
    // path states an argument for it.
    //
    if (isSelfWitnessParam(binding))
        return nullptr;
    const Scope* parameterScope = binding->scope;
    SLANG_ASSERT(parameterScope->owner->contentClass == DeclContentClass::Generic);

    // The scope of a generic parameter is the parameter scope of a generic content, and
    // a `SpecializedValue` that specializes the declaration of that content holds the
    // argument of the parameter at the position of the parameter in that scope.
    //
    const DeclBinding* genericDeclaration = parameterScope->owner->binding;
    for (const Value* part = path; part; part = getBaseOfPath(part))
    {
        if (part->valueClass != ValueClass::SpecializedValue)
            continue;
        if (getBindingOfPath(part) != genericDeclaration)
            continue;
        const Index indexOfParam = parameterScope->bindings.indexOf(binding);
        SLANG_ASSERT(indexOfParam >= 0);
        return getArgumentsOfSpecializedValue(part)[indexOfParam];
    }
    return nullptr;
}

} // namespace

const Value* ValueTable::substituteArgumentsOfPath(
    const Value* value,
    const Value* path,
    RequirementReducer& reducer)
{
    // Most paths have no generic arguments, and leave every value as it is.
    //
    if (!doesPathHaveGenericArguments(path))
        return value;
    ArgumentsOfParams argumentsOfParams;
    argumentsOfParams.path = path;
    argumentsOfParams.reducer = &reducer;
    return substituteInOperands(value, argumentsOfParams);
}

const Value* ValueTable::substituteArgumentsOfWitness(
    const Value* value,
    const Value* witness,
    const Value* proposition,
    RequirementReducer& reducer)
{
    // A conformance proposition holds an argument for each parameter of its
    // interface that stands for a type: the conforming type, for the parameter of
    // the conforming type, and the generic arguments of the path to the interface,
    // for its generic parameters. The witness of the proposition is the argument of
    // the self witness parameter of the interface.
    //
    SLANG_ASSERT(isWitness(witness));
    const Value* interfaceReference = getInterfaceOfConformanceProposition(proposition);
    const DeclContent* interfaceContent = getContentOfPath(interfaceReference);
    ArgumentsOfParams argumentsOfParams;
    argumentsOfParams.path = interfaceReference;
    argumentsOfParams.conformingTypeParam = getConformingTypeParamOfInterface(interfaceContent);
    argumentsOfParams.conformingType = getConformingTypeOfConformanceProposition(proposition);
    argumentsOfParams.selfWitnessParam = getSelfWitnessParamOfInterface(interfaceContent);
    argumentsOfParams.witness = witness;
    argumentsOfParams.reducer = &reducer;
    return substituteInOperands(value, argumentsOfParams);
}

const Value* ValueTable::substituteInOperands(
    const Value* value,
    const ArgumentsOfParams& argumentsOfParams)
{
    // A value mentions a parameter as a direct reference to the parameter, which can
    // stand at any depth among its operands. We build the value again from operands in
    // which each such reference is replaced, with the function that builds a value of
    // its class, so that the result is the one value of the table with its structure.
    // What takes the place of a reference is not searched in turn, so a parameter
    // that an argument mentions stays as it is.
    //
    switch (value->valueClass)
    {
    case ValueClass::DirectDeclRef:
        {
            const DeclBinding* binding = getBindingOfPath(value);
            if (binding == argumentsOfParams.conformingTypeParam)
                return argumentsOfParams.conformingType;
            if (binding == argumentsOfParams.selfWitnessParam)
                return argumentsOfParams.witness;
            const Value* argument = findArgumentOfGenericParam(argumentsOfParams.path, binding);
            return argument ? argument : value;
        }

    // The container of a member can be a reference to a generic declaration, which
    // a substitution can make the error value, as the case of a `SpecializedValue`
    // below explains. A member of that container is then the error value as well.
    //
    case ValueClass::StaticMemberRef:
        {
            const Value* base = substituteInOperands(getBaseOfPath(value), argumentsOfParams);
            if (isErrorValue(base))
                return base;
            return getStaticMemberRef(base, getBindingOfPath(value));
        }

    // When the substitution leaves the witness that a `DynamicMemberRef` goes through
    // abstract, the result is the reference to the requirement through the new witness.
    // When the new witness is a path to a conformance of a nominal type or an implied
    // witness, the result is what the nominal type provides for the requirement, which
    // a fact of `Satisfaction` states and the reducer reads. An implied witness goes
    // through such a witness before the substitution already, and the reducer then
    // gives a witness of the same proposition at the new generic arguments. The
    // substitution of the witness can itself ask the reducer, for a conformance
    // requirement through a conformance, and it gives the error value when the nominal
    // type provides nothing for that requirement, which a diagnostic has reported.
    //
    case ValueClass::DynamicMemberRef:
        {
            const Value* witness = substituteInOperands(getBaseOfPath(value), argumentsOfParams);
            const DeclBinding* requirement = getBindingOfPath(value);
            if (isErrorValue(witness))
                return witness;
            if (isAbstractWitness(witness))
            {
                // The reference to a conformance requirement through an abstract
                // witness is an abstract witness as well, and the reducer can know
                // another witness that the values of the compile use for the same
                // proposition.
                //
                const bool isConformanceRequirement =
                    requirement->content->contentClass == DeclContentClass::ConformanceRequirement;
                if (isConformanceRequirement)
                {
                    const Value* witnessInPlace =
                        argumentsOfParams.reducer->findWitnessInPlaceOfConformanceRequirement(
                            witness,
                            requirement);
                    if (witnessInPlace)
                        return witnessInPlace;
                }
                return getDynamicMemberRef(witness, requirement);
            }
            SLANG_ASSERT(isWitness(witness));
            return argumentsOfParams.reducer->getRequirementThroughConformance(
                witness,
                requirement);
        }

    // A generic argument can be a requirement through a witness, for which the
    // reducer gives the error value when the conforming type provides nothing. A
    // reference to a generic declaration holds no argument with an error, so the
    // whole reference is then the error value, which every test for an error sees.
    //
    case ValueClass::SpecializedValue:
        {
            const Value* generic = substituteInOperands(getBaseOfPath(value), argumentsOfParams);
            if (isErrorValue(generic))
                return generic;
            List<const Value*> arguments;
            for (const Value* argument : getArgumentsOfSpecializedValue(value))
            {
                const Value* newArgument = substituteInOperands(argument, argumentsOfParams);
                if (doesValueHaveError(newArgument))
                    return getErrorValue();
                arguments.add(newArgument);
            }
            return getSpecializedValue(
                generic,
                makeConstArrayView(arguments.getBuffer(), arguments.getCount()));
        }

    case ValueClass::FuncType:
        {
            List<FuncTypeParamDesc> params;
            for (const Value* param : getParamsOfFuncType(value))
            {
                FuncTypeParamDesc desc;
                desc.passingMode = getPassingModeOfFuncTypeParam(param);
                desc.type = substituteInOperands(getTypeOfFuncTypeParam(param), argumentsOfParams);
                params.add(desc);
            }
            const Value* errorType = getErrorTypeOfFuncType(value);
            return getFuncType(
                makeConstArrayView(params.getBuffer(), params.getCount()),
                substituteInOperands(getResultTypeOfFuncType(value), argumentsOfParams),
                errorType ? substituteInOperands(errorType, argumentsOfParams) : nullptr);
        }

    case ValueClass::TupleType:
        {
            List<const Value*> elementTypes;
            for (const Value* elementType : getElementsOfTupleType(value))
                elementTypes.add(substituteInOperands(elementType, argumentsOfParams));
            return getTupleType(
                makeConstArrayView(elementTypes.getBuffer(), elementTypes.getCount()));
        }

    // The classifier of a generic declaration follows the path to the declaration. A
    // path with an error reaches no declaration, so its classifier is the error value.
    //
    case ValueClass::GenericClassifier:
        {
            const Value* generic =
                substituteInOperands(getGenericOfGenericClassifier(value), argumentsOfParams);
            if (isErrorValue(generic))
                return generic;
            return getGenericClassifier(generic);
        }

    // A proposition about a type with an error, or about an interface at generic
    // arguments with an error, says nothing that a witness could prove, so it is the
    // error value.
    //
    case ValueClass::ConformanceProposition:
        {
            const Value* interfaceReference = substituteInOperands(
                getInterfaceOfConformanceProposition(value),
                argumentsOfParams);
            if (isErrorValue(interfaceReference))
                return interfaceReference;
            const Value* conformingType = substituteInOperands(
                getConformingTypeOfConformanceProposition(value),
                argumentsOfParams);
            if (doesValueHaveError(conformingType))
                return getErrorValue();
            return getConformanceProposition(interfaceReference, conformingType);
        }

    // A replacement can give an argument of a stuck call a constant, so we build the
    // call again with `getCallValue`, which computes the constant when it can. An
    // argument with an error makes the call the error value, as it does for a reference
    // to a generic declaration, and so does a path to the function that the replacement
    // has made the error value.
    //
    case ValueClass::CallValue:
        {
            const Value* type = substituteInOperands(getStoredClassifier(value), argumentsOfParams);
            const Value* callee =
                substituteInOperands(getCalleeOfCallValue(value), argumentsOfParams);
            // A result type that the replacement gives an error leaves no type for the
            // call to have.
            //
            if (doesValueHaveError(type))
                return getErrorValue();

            // The replacement has made the path to the function the error value.
            //
            if (isErrorValue(callee))
                return getErrorValue();
            List<const Value*> arguments;
            for (const Value* argument : getArgumentsOfCallValue(value))
            {
                const Value* newArgument = substituteInOperands(argument, argumentsOfParams);
                if (doesValueHaveError(newArgument))
                    return getErrorValue();
                arguments.add(newArgument);
            }
            return getCallValue(
                type,
                callee,
                makeConstArrayView(arguments.getBuffer(), arguments.getCount()));
        }

    // A universe, a kind and the type of modules have no operand that names a
    // declaration. A constant holds its type alone, which is a type of the core
    // module, and the error value holds nothing.
    //
    case ValueClass::UniverseOfValues:
    case ValueClass::SuccessorUniverse:
    case ValueClass::KindOfProperTypes:
    case ValueClass::KindOfPropositions:
    case ValueClass::KindOfInterfaces:
    case ValueClass::KindOfContracts:
    case ValueClass::TypeOfModules:
    case ValueClass::IntValue:
    case ValueClass::FloatValue:
    case ValueClass::BoolValue:
    case ValueClass::StringValue:
    case ValueClass::ErrorValue:
        return value;

    // The case of a `FuncType` takes each `FuncTypeParam` apart itself, so no call
    // has one as its value.
    //
    default:
        break;
    }
    SLANG_UNREACHABLE("a value of a class whose operands the substitution does not know");
}

/// Get the constant of the class `valueClass` and of the type `type`, with the payload
/// `payload`.
///
const Value* ValueTable::getConstant(
    ValueClass valueClass,
    const Value* type,
    const ValuePayload& payload)
{
    return getUniqueValue(valueClass, makeConstArrayView(&type, 1), payload);
}

const Value* ValueTable::getIntValue(const Value* type, int64_t value)
{
    ValuePayload payload;
    payload.bits = uint64_t(value);
    return getConstant(ValueClass::IntValue, type, payload);
}

const Value* ValueTable::getCallValue(
    const Value* type,
    const Value* callee,
    ConstArrayView<const Value*> arguments)
{
    SLANG_ASSERT(isValueOfClass(callee, ValueClass::Path));
    const KnownOperation operation = findKnownOperationOfFunction(getBindingOfPath(callee));
    SLANG_ASSERT(operation != KnownOperation::None);

    // The operation computes a constant from constants. Every known operation works on
    // integers, so an argument that is no `IntValue` is no constant: it is a generic
    // value parameter, or another stuck call.
    //
    bool isEachArgumentConstant = true;
    List<int64_t> integers;
    for (const Value* argument : arguments)
    {
        SLANG_ASSERT(!doesValueHaveError(argument));
        if (argument->valueClass != ValueClass::IntValue)
        {
            isEachArgumentConstant = false;
            continue;
        }
        integers.add(getIntegerOfIntValue(argument));
    }
    if (isEachArgumentConstant)
    {
        int64_t result = 0;
        const bool hasResult = tryComputeKnownOperation(
            operation,
            makeConstArrayView(integers.getBuffer(), integers.getCount()),
            result);
        if (hasResult)
            return getIntValue(type, result);
    }

    // Any other call is stuck, and is a value of its own.
    //
    List<const Value*> operands;
    operands.add(type);
    operands.add(callee);
    for (const Value* argument : arguments)
        operands.add(argument);
    return getUniqueValue(
        ValueClass::CallValue,
        makeConstArrayView(operands.getBuffer(), operands.getCount()),
        ValuePayload());
}

const Value* ValueTable::getFloatValue(const Value* type, double value)
{
    // The payload holds the bits of the number, so two constants are one value exactly
    // when their numbers have the same bits. A positive and a negative zero are
    // therefore two values.
    //
    ValuePayload payload;
    static_assert(sizeof(value) == sizeof(payload.bits));
    memcpy(&payload.bits, &value, sizeof(value));
    return getConstant(ValueClass::FloatValue, type, payload);
}

const Value* ValueTable::getBoolValue(const Value* type, bool value)
{
    ValuePayload payload;
    payload.bits = value ? 1 : 0;
    return getConstant(ValueClass::BoolValue, type, payload);
}

const Value* ValueTable::getStringValue(const Value* type, UnownedStringSlice text)
{
    ValuePayload payload;
    payload.text = text;
    return getConstant(ValueClass::StringValue, type, payload);
}

//
// ## The Printer
//

/// Append the name of the declaration of `binding`. For a declaration without a
/// name, append `This` when it is the conforming type of an interface, and the name
/// of its content class between angle brackets otherwise.
///
static void appendNameOfBinding(StringBuilder& builder, const DeclBinding* binding)
{
    if (binding->name.getLength() != 0)
    {
        builder << binding->name;
        return;
    }

    // The conforming type of an interface has no name of its own, and the source
    // text of the interface names it `This`.
    //
    const DeclContentClass contentClass = getLeafContent(binding)->contentClass;
    if (contentClass == DeclContentClass::ConformingTypeParam)
    {
        builder << "This";
        return;
    }
    builder << "<" << getDeclContentClassInfo(contentClass).name << ">";
}

/// Append what stands before the name of a requirement in the text of a reference to
/// the requirement through the witness `witness`, and return whether the function
/// appended anything.
///
/// That is the conforming type of the proposition of the witness, as the source text
/// names that type. A conformance that an extension states is the exception: for it,
/// the function appends the reference to the extension, which `appendValue` writes as
/// `<Extension>`, because an extension has no name.
///
static bool appendTextBeforeRequirementThroughWitness(StringBuilder& builder, const Value* witness)
{
    const DeclBinding* binding = getBindingOfPath(witness);

    // The path to a stated conformance goes through its stating declaration. For a
    // nominal type declaration, that container is the nominal type that the conformance
    // is about. For an extension, it is the reference to the extension, which we write
    // in place of the type: the extended type of the extension is a fact of an
    // analysis, and a value does not hold it.
    //
    if (binding->content->contentClass == DeclContentClass::Conformance)
    {
        appendValue(builder, getBaseOfPath(witness));
        return true;
    }
    if (witness->valueClass == ValueClass::DynamicMemberRef)
    {
        // The conformance requirement of a base of an interface is about the
        // conforming type of the interface, which is the type that the witness
        // before it is about.
        //
        if (isConformanceRequirementOfBaseOfInterface(binding))
            return appendTextBeforeRequirementThroughWitness(builder, getBaseOfPath(witness));

        // The conformance requirement of a base of an associated type is about
        // that associated type, which the source text reaches as a member of the
        // type that the witness before it is about.
        //
        if (appendTextBeforeRequirementThroughWitness(builder, getBaseOfPath(witness)))
            builder << ".";
        appendNameOfBinding(builder, getAssociatedTypeOfConformanceRequirement(binding));
        return true;
    }

    // The self witness of an interface is about the conforming type. The source
    // text of the interface names a requirement by its name alone, without that
    // type before it.
    //
    if (isSelfWitnessParam(binding))
        return false;

    // The witness parameter of a `where` clause is about the type that the subject
    // of its conformance proposition names. A value does not hold that type, so we
    // write the subject as the source text spells it, token by token.
    //
    if (isWitnessParamOfWhereClause(binding))
    {
        auto whereClause = as<CSTWhereClause>(binding->syntaxNode);
        auto proposition = as<CSTConformanceProposition>(whereClause->proposition);
        SLANG_ASSERT(proposition);
        const CSTTerm* subject = proposition->subject;

        // The parser gives a clause without a subject a term without tokens. The
        // proposition of such a clause is the error value, so the checker builds
        // no reference to a requirement through its witness parameter. A dump can
        // still be asked to write a value that names one, and it then writes the
        // requirement without a type before it.
        //
        if (subject->isEmpty())
            return false;
        for (TokenIndex token = subject->firstToken; token <= subject->lastToken; token++)
            builder << getSpellingOrEmpty(*binding->tree, token);
        return true;
    }

    // The witness parameter of any other constraint is about the type parameter that
    // states the constraint after its name.
    //
    appendNameOfBinding(builder, getTypeParamOfWitnessParam(binding));
    return true;
}

/// Is `name`, the name of the function of a stuck call, the name of an operator?
///
static bool isNameOfOperator(UnownedStringSlice name)
{
    // A stuck call calls a function that a callee term has named, so the function has a
    // name. That name is an identifier or an operator, and an identifier starts with a
    // letter or with `_`.
    //
    SLANG_ASSERT(name.getLength() != 0);
    const char first = name[0];
    if (first >= 'a' && first <= 'z')
        return false;
    if (first >= 'A' && first <= 'Z')
        return false;
    return first != '_';
}

/// Append `operand`, an operand of a stuck call of an operator, to `builder`: between
/// parentheses when it is a stuck call itself, and as `appendValue` writes it
/// otherwise.
///
static void appendOperandOfOperator(StringBuilder& builder, const Value* operand)
{
    const bool isStuckCall = operand->valueClass == ValueClass::CallValue;
    if (isStuckCall)
        builder << "(";
    appendValue(builder, operand);
    if (isStuckCall)
        builder << ")";
}

void appendValue(StringBuilder& builder, const Value* value)
{
    switch (value->valueClass)
    {
    // `Universe(n)` has the level `n + 1`.
    //
    case ValueClass::UniverseOfValues:
    case ValueClass::SuccessorUniverse:
        builder << "Universe(" << Index(value->level - 1) << ")";
        return;

    // A classifier with no operand after its own classifier has no form in the source
    // text, so it is written as the name of its class.
    //
    case ValueClass::KindOfProperTypes:
    case ValueClass::KindOfPropositions:
    case ValueClass::KindOfInterfaces:
    case ValueClass::KindOfContracts:
    case ValueClass::TypeOfModules:
        builder << getValueClassInfo(value->valueClass).name;
        return;

    case ValueClass::FuncType:
        {
            builder << "(";
            const ConstArrayView<const Value*> params = getParamsOfFuncType(value);
            for (Index i = 0; i < params.getCount(); i++)
            {
                if (i != 0)
                    builder << ", ";
                appendValue(builder, params[i]);
            }
            builder << ")";
            if (const Value* errorType = getErrorTypeOfFuncType(value))
            {
                builder << " throws ";
                appendValue(builder, errorType);
            }
            builder << " -> ";
            appendValue(builder, getResultTypeOfFuncType(value));
            return;
        }

    // A parameter that states no passing mode in the source text has the mode `in`, so
    // the printer leaves that mode out as well.
    //
    case ValueClass::FuncTypeParam:
        {
            const PassingMode passingMode = getPassingModeOfFuncTypeParam(value);
            if (passingMode != PassingMode::In)
                builder << getKeywordOfPassingMode(passingMode) << " ";
            appendValue(builder, getTypeOfFuncTypeParam(value));
            return;
        }

    case ValueClass::TupleType:
        {
            builder << "(";
            const ConstArrayView<const Value*> elements = getElementsOfTupleType(value);
            for (Index i = 0; i < elements.getCount(); i++)
            {
                if (i != 0)
                    builder << ", ";
                appendValue(builder, elements[i]);
            }
            builder << ")";
            return;
        }

    // The classifier of a generic declaration has no form in the source text either, so
    // it is written as the name of its class around the path that it classifies.
    //
    case ValueClass::GenericClassifier:
        builder << "GenericClassifier(";
        appendValue(builder, getGenericOfGenericClassifier(value));
        builder << ")";
        return;

    // A proposition is written as a bases clause states it: the type, and then the
    // interface.
    //
    case ValueClass::ConformanceProposition:
        appendValue(builder, getConformingTypeOfConformanceProposition(value));
        builder << " : ";
        appendValue(builder, getInterfaceOfConformanceProposition(value));
        return;

    case ValueClass::DirectDeclRef:
        appendNameOfBinding(builder, getBindingOfPath(value));
        return;

    case ValueClass::StaticMemberRef:
        appendValue(builder, getBaseOfPath(value));
        builder << ".";
        appendNameOfBinding(builder, getBindingOfPath(value));
        return;

    // The witness of a `DynamicMemberRef` has no name. The source text reaches a
    // requirement through a witness as a member of the type that the witness is
    // about, and through the self witness of an interface by the name of the
    // requirement alone.
    //
    case ValueClass::DynamicMemberRef:
        if (appendTextBeforeRequirementThroughWitness(builder, getBaseOfPath(value)))
            builder << ".";
        appendNameOfBinding(builder, getBindingOfPath(value));
        return;

    case ValueClass::SpecializedValue:
        {
            // The source text writes an argument for each generic parameter that a
            // generic parameters clause declares, and none for a witness parameter,
            // so we write the arguments of the declared parameters alone.
            //
            appendValue(builder, getBaseOfPath(value));
            builder << "<";
            const ConstArrayView<const Value*> arguments = getArgumentsOfSpecializedValue(value);
            const Index declaredCount =
                getDeclaredParamsOfGeneric(getBindingOfPath(value)->content).getCount();
            for (Index i = 0; i < declaredCount; i++)
            {
                if (i != 0)
                    builder << ", ";
                appendValue(builder, arguments[i]);
            }
            builder << ">";
            return;
        }

    case ValueClass::IntValue:
        builder << getIntegerOfIntValue(value);
        return;

    case ValueClass::FloatValue:
        builder << getNumberOfFloatValue(value);
        return;

    case ValueClass::BoolValue:
        builder << (getTruthValueOfBoolValue(value) ? "true" : "false");
        return;

    case ValueClass::StringValue:
        builder << "\"" << value->payload.text << "\"";
        return;

    // A stuck call is written as the source text writes the call: an application of an
    // operator for a function whose name is an operator, and a call of a name for any
    // other function. An operand of an operator that is a stuck call itself stands
    // between parentheses, so that the text needs no rule of precedence.
    //
    case ValueClass::CallValue:
        {
            const UnownedStringSlice name = getBindingOfPath(getCalleeOfCallValue(value))->name;
            const ConstArrayView<const Value*> arguments = getArgumentsOfCallValue(value);
            const bool isNameAnOperator = isNameOfOperator(name);
            if (isNameAnOperator && arguments.getCount() == 1)
            {
                builder << name;
                appendOperandOfOperator(builder, arguments[0]);
                return;
            }
            if (isNameAnOperator && arguments.getCount() == 2)
            {
                appendOperandOfOperator(builder, arguments[0]);
                builder << " " << name << " ";
                appendOperandOfOperator(builder, arguments[1]);
                return;
            }
            builder << name << "(";
            for (Index i = 0; i < arguments.getCount(); i++)
            {
                if (i != 0)
                    builder << ", ";
                appendValue(builder, arguments[i]);
            }
            builder << ")";
            return;
        }

    case ValueClass::ErrorValue:
        builder << "<error>";
        return;

    default:
        SLANG_UNEXPECTED("a value class that is not a concrete class of values");
    }
}

} // namespace SlangRemastered
