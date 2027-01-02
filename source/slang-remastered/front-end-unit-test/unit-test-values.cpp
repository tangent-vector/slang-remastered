// unit-test-values.cpp
//
// This file tests the values of the HIR of the remastered front end, through the
// `ValueTable` and the functions that `slang-remastered-values.h` declares.
//
// The tests build values directly, without a source text, except for the paths, which
// need the bindings of a module. Most checks compare the rendering of a value by
// `appendValue` with a string that they state, or compare the addresses of two values:
// two values of one table have the same structure exactly when they are one value.
// The other checks read a part of a value, such as its level or its operands.
//

#include "slang-remastered/front-end-unit-test/unit-test-support.h"
#include "slang-remastered/front-end/checker/slang-remastered-collection.h"
#include "slang-remastered/front-end/hir/slang-remastered-value-refs.h"
#include "slang-remastered/front-end/hir/slang-remastered-values.h"
#include "unit-test/slang-unit-test.h"

using namespace SlangRemastered;
using namespace SlangRemasteredUnitTest;

namespace
{

/// Render `value` as `appendValue` writes it.
///
String render(const Value* value)
{
    StringBuilder builder;
    appendValue(builder, value);
    return builder.produceString();
}

#define SLANG_CHECK_VALUE(value, expected) \
    checkEqual(render(value), expected, #value, __FILE__, __LINE__)

/// The size, in bytes, of each block of the memory arena of a test.
///
const size_t kArenaBlockSize = 16 * 1024;

/// A requirement reducer for a test whose substitutions give no witness parameter a
/// conformance, and build no reference to a conformance requirement, so that none of
/// them asks the reducer anything.
///
class ReducerThatNothingAsks final : public RequirementReducer
{
public:
    const Value* getRequirementThroughConformance(const Value*, const DeclBinding*) override
    {
        SLANG_UNEXPECTED("a substitution that gives a witness parameter a conformance");
    }

    const Value* findWitnessInPlaceOfConformanceRequirement(const Value*, const DeclBinding*)
        override
    {
        SLANG_UNEXPECTED("a substitution that builds a reference to a conformance requirement");
    }
};

/// A requirement reducer that gives `valueToGive` for every requirement through a
/// conformance, and notes the conformance and the requirement of the latest such
/// request. It gives no witness in place of a reference to a conformance requirement
/// through an abstract witness.
///
class ReducerThatGivesOneValue final : public RequirementReducer
{
public:
    const Value* valueToGive = nullptr;
    const Value* latestConformance = nullptr;
    const DeclBinding* latestRequirement = nullptr;

    const Value* getRequirementThroughConformance(
        const Value* conformance,
        const DeclBinding* requirement) override
    {
        latestConformance = conformance;
        latestRequirement = requirement;
        return valueToGive;
    }

    const Value* findWitnessInPlaceOfConformanceRequirement(const Value*, const DeclBinding*)
        override
    {
        return nullptr;
    }
};

} // namespace

// The test `valueTableGivesUniversesAndKinds` checks the values that every table holds
// from the start: their levels, their classifiers, and that asking for one twice gives
// one value.
//
SLANG_UNIT_TEST(valueTableGivesUniversesAndKinds, NoRenderApi)
{
    MemoryArena arena(kArenaBlockSize);
    ValueTable values(arena);

    // `Universe(n)` has the level `n + 1`, and stores no classifier.
    //
    SLANG_CHECK_VALUE(values.getUniverse(0), "Universe(0)");
    SLANG_CHECK_VALUE(values.getUniverse(2), "Universe(2)");
    SLANG_CHECK(values.getUniverse(0)->level == 1);
    SLANG_CHECK(values.getUniverse(2)->level == 3);
    SLANG_CHECK(values.getUniverse(2) == values.getUniverse(2));
    SLANG_CHECK(values.getUniverse(2) != values.getUniverse(1));
    SLANG_CHECK(getStoredClassifier(values.getUniverse(1)) == nullptr);

    // A kind has the level 2, and `Universe(2)` classifies it.
    //
    SLANG_CHECK_VALUE(values.getKindOfProperTypes(), "KindOfProperTypes");
    SLANG_CHECK(values.getKindOfProperTypes()->level == 2);
    SLANG_CHECK(getStoredClassifier(values.getKindOfProperTypes()) == values.getUniverse(2));
    SLANG_CHECK(values.getKindOfInterfaces() != values.getKindOfContracts());

    SLANG_CHECK_VALUE(values.getTypeOfModules(), "TypeOfModules");
    SLANG_CHECK(values.getTypeOfModules()->level == 1);
    SLANG_CHECK(getStoredClassifier(values.getTypeOfModules()) == values.getUniverse(1));

    // The error value stands in for a value of any level, and has no classifier.
    //
    SLANG_CHECK_VALUE(values.getErrorValue(), "<error>");
    SLANG_CHECK(isValueOfLevel(values.getErrorValue(), 0));
    SLANG_CHECK(isValueOfLevel(values.getErrorValue(), 2));
    SLANG_CHECK(!isValueOfLevel(values.getKindOfProperTypes(), 1));
    SLANG_CHECK(getStoredClassifier(values.getErrorValue()) == nullptr);
}

// The test `valueTableMakesTypesUnique` checks tuple types and function types: that the
// same parts give the same value, that different parts give different values, and what
// the functions that read the parts of a type return.
//
SLANG_UNIT_TEST(valueTableMakesTypesUnique, NoRenderApi)
{
    MemoryArena arena(kArenaBlockSize);
    ValueTable values(arena);

    // The tests have no declared types, so they use tuple types as the types of
    // parameters and of results.
    //
    const Value* unit = values.getUnitType();
    const Value* pairElements[] = {unit, unit};
    const Value* pair = values.getTupleType(makeConstArrayView(pairElements));
    SLANG_CHECK_VALUE(unit, "()");
    SLANG_CHECK_VALUE(pair, "((), ())");
    SLANG_CHECK(pair == values.getTupleType(makeConstArrayView(pairElements)));
    SLANG_CHECK(pair != unit);
    SLANG_CHECK(pair->level == 1);
    SLANG_CHECK(getStoredClassifier(pair) == values.getKindOfProperTypes());
    SLANG_CHECK(getElementsOfTupleType(pair).getCount() == 2);
    SLANG_CHECK(getElementsOfTupleType(unit).getCount() == 0);

    const FuncTypeParamDesc params[] = {
        {PassingMode::In, pair},
        {PassingMode::InOut, unit},
    };
    const Value* funcType = values.getFuncType(makeConstArrayView(params), pair, nullptr);
    SLANG_CHECK_VALUE(funcType, "(((), ()), inout ()) -> ((), ())");
    SLANG_CHECK(funcType == values.getFuncType(makeConstArrayView(params), pair, nullptr));
    SLANG_CHECK(getResultTypeOfFuncType(funcType) == pair);
    SLANG_CHECK(getErrorTypeOfFuncType(funcType) == nullptr);
    SLANG_CHECK(getParamsOfFuncType(funcType).getCount() == 2);
    SLANG_CHECK(
        getPassingModeOfFuncTypeParam(getParamsOfFuncType(funcType)[1]) == PassingMode::InOut);
    SLANG_CHECK(getTypeOfFuncTypeParam(getParamsOfFuncType(funcType)[0]) == pair);

    // A passing mode, a result type and an error type each make a different type.
    //
    const FuncTypeParamDesc otherParams[] = {
        {PassingMode::In, pair},
        {PassingMode::Out, unit},
    };
    SLANG_CHECK(funcType != values.getFuncType(makeConstArrayView(otherParams), pair, nullptr));
    SLANG_CHECK(funcType != values.getFuncType(makeConstArrayView(params), unit, nullptr));

    const Value* throwingFuncType = values.getFuncType(makeConstArrayView(params), pair, unit);
    SLANG_CHECK_VALUE(throwingFuncType, "(((), ()), inout ()) throws () -> ((), ())");
    SLANG_CHECK(throwingFuncType != funcType);
    SLANG_CHECK(getErrorTypeOfFuncType(throwingFuncType) == unit);
    SLANG_CHECK(getParamsOfFuncType(throwingFuncType).getCount() == 2);

    // A function type without parameters whose result is the unit type is not the type
    // that also throws the unit type: the second has the error type as one more
    // operand, and the flag of its payload says what that operand is.
    //
    const ConstArrayView<FuncTypeParamDesc> noParams;
    SLANG_CHECK(
        values.getFuncType(noParams, unit, nullptr) != values.getFuncType(noParams, unit, unit));
}

// The test `valueTableMakesConstantsUnique` checks that the table gives one value for
// one constant of each of the four classes, and other values for another type or
// another value. The table does not look at the type of a constant, so the unit type
// stands in for the types that constants have.
//
SLANG_UNIT_TEST(valueTableMakesConstantsUnique, NoRenderApi)
{
    MemoryArena arena(kArenaBlockSize);
    ValueTable values(arena);
    const Value* type = values.getUnitType();

    SLANG_CHECK_VALUE(values.getIntValue(type, -7), "-7");
    SLANG_CHECK_VALUE(values.getBoolValue(type, true), "true");
    SLANG_CHECK_VALUE(values.getFloatValue(type, 1.5), "1.5");
    SLANG_CHECK(values.getIntValue(type, 3) == values.getIntValue(type, 3));
    SLANG_CHECK(values.getIntValue(type, 3) != values.getIntValue(type, 4));
    SLANG_CHECK(values.getIntValue(type, 1) != values.getBoolValue(type, true));
    SLANG_CHECK(values.getFloatValue(type, 0.0) != values.getFloatValue(type, -0.0));
    SLANG_CHECK(values.getIntValue(type, 3)->level == 0);
    SLANG_CHECK(getStoredClassifier(values.getIntValue(type, 3)) == type);

    // The table keeps a copy of the text of a string, so the text that the caller gave
    // can change afterward.
    //
    char text[] = "abc";
    const Value* stringValue = values.getStringValue(type, UnownedStringSlice(text, 3));
    text[0] = 'x';
    SLANG_CHECK_VALUE(stringValue, "\"abc\"");
    SLANG_CHECK(stringValue == values.getStringValue(type, UnownedStringSlice("abc")));
    SLANG_CHECK(stringValue != values.getStringValue(type, UnownedStringSlice("xbc")));
}

// The test `valueTableComputesCallsOfKnownOperations` checks the known operation that
// `findKnownOperationOfFunction` reads from a function, and the value of a call of a
// function that states one: the constant that the operation computes from constants for
// which it gives a value, and the stuck call for any other arguments, with its parts,
// its rendering, and the substitution of generic arguments in it.
//
SLANG_UNIT_TEST(valueTableComputesCallsOfKnownOperations, NoRenderApi)
{
    ParsedModule parsed(UnownedStringSlice::fromLiteral(
        "[KnownSemantics(\"add\")] func +(a: Int, b: Int) -> Int; "
        "[KnownSemantics(\"subtract\")] func -(a: Int, b: Int) -> Int; "
        "[KnownSemantics(\"multiply\")] func *(a: Int, b: Int) -> Int; "
        "[KnownSemantics(\"divide\")] func /(a: Int, b: Int) -> Int; "
        "[KnownSemantics(\"remainder\")] func %(a: Int, b: Int) -> Int; "
        "[KnownSemantics(\"negate\")] prefix func -(a: Int) -> Int; "
        "[KnownSemantics(\"add\")] func plus(a: Int, b: Int) -> Int; "
        "[KnownSemantics(\"shout\")] func shout(a: Int) -> Int; "
        "func plain(a: Int) -> Int; struct V<let N: Int> {}"));
    const SyntaxTree* tree = &parsed.getTree();
    const DeclBinding* moduleBinding = collectDeclarations(
        makeConstArrayView(&tree, 1),
        ConstArrayView<const DeclBinding*>(),
        parsed.arena);
    ValueTable values(parsed.arena);
    ReducerThatNothingAsks reducer;

    // The module declares the two functions with the name `-` in the order in which the
    // checks below take them: the subtraction, and then the negation.
    //
    const Scope* moduleScope = moduleBinding->content->memberScope;
    auto findFunction = [&](const char* name, Index index = 0)
    { return findBindingsWithName(*moduleScope, UnownedStringSlice(name))[index]; };
    const Value* add = values.getDirectDeclRef(findFunction("+"));
    const Value* subtract = values.getDirectDeclRef(findFunction("-"));
    const Value* multiply = values.getDirectDeclRef(findFunction("*"));
    const Value* divide = values.getDirectDeclRef(findFunction("/"));
    const Value* remainder = values.getDirectDeclRef(findFunction("%"));
    const Value* negate = values.getDirectDeclRef(findFunction("-", 1));
    const Value* plus = values.getDirectDeclRef(findFunction("plus"));

    // A function states a known operation with an attribute that names one.
    //
    SLANG_CHECK(findKnownOperationOfFunction(findFunction("+")) == KnownOperation::Add);
    SLANG_CHECK(findKnownOperationOfFunction(findFunction("-", 1)) == KnownOperation::Negate);
    SLANG_CHECK(findKnownOperationOfFunction(findFunction("plus")) == KnownOperation::Add);
    SLANG_CHECK(findKnownOperationOfFunction(findFunction("shout")) == KnownOperation::None);
    SLANG_CHECK(findKnownOperationOfFunction(findFunction("plain")) == KnownOperation::None);

    // The table does not look at the type of a call, so the unit type stands in for the
    // type `Int`. `call` gives the value of a call of `callee` with one or two
    // arguments.
    //
    const Value* type = values.getUnitType();
    auto call = [&](const Value* callee, const Value* first, const Value* second = nullptr)
    {
        const Value* arguments[] = {first, second};
        return values.getCallValue(type, callee, makeConstArrayView(arguments, second ? 2 : 1));
    };
    auto constant = [&](int64_t integer) { return values.getIntValue(type, integer); };

    // A call whose arguments are constants is the constant that the operation computes.
    // A division rounds toward zero, and its remainder has the sign of the dividend.
    //
    SLANG_CHECK(call(add, constant(2), constant(3)) == constant(5));
    SLANG_CHECK(call(subtract, constant(2), constant(3)) == constant(-1));
    SLANG_CHECK(call(multiply, constant(4), constant(5)) == constant(20));
    SLANG_CHECK(call(divide, constant(-7), constant(2)) == constant(-3));
    SLANG_CHECK(call(remainder, constant(-7), constant(2)) == constant(-1));
    SLANG_CHECK(call(negate, constant(5)) == constant(-5));
    SLANG_CHECK(call(plus, constant(2), constant(3)) == constant(5));

    // A result that 32 bits do not hold wraps around.
    //
    SLANG_CHECK(call(add, constant(2147483647), constant(1)) == constant(-2147483648LL));
    SLANG_CHECK(call(multiply, constant(65536), constant(65536)) == constant(0));
    SLANG_CHECK(call(negate, constant(-2147483648LL)) == constant(-2147483648LL));

    // An operation gives no value for a divisor of zero, nor for the least integer and
    // a divisor of -1, so such a call is stuck although its arguments are constants.
    //
    const Value* divisionByZero = call(divide, constant(1), constant(0));
    SLANG_CHECK(divisionByZero->valueClass == ValueClass::CallValue);
    SLANG_CHECK_VALUE(divisionByZero, "1 / 0");
    SLANG_CHECK_VALUE(call(remainder, constant(1), constant(0)), "1 % 0");
    SLANG_CHECK_VALUE(call(divide, constant(-2147483648LL), constant(-1)), "-2147483648 / -1");

    // A call with an argument that is no constant is stuck. The same function and the
    // same arguments give the same value, and other arguments give another.
    //
    const DeclBinding* genericV = findBindingsWithName(*moduleScope, UnownedStringSlice("V"))[0];
    const Value* paramN = values.getDirectDeclRef(genericV->content->parameterScope->bindings[0]);
    const Value* nPlusOne = call(add, paramN, constant(1));
    SLANG_CHECK(nPlusOne->valueClass == ValueClass::CallValue);
    SLANG_CHECK(nPlusOne->level == 0);
    SLANG_CHECK(getStoredClassifier(nPlusOne) == type);
    SLANG_CHECK(getCalleeOfCallValue(nPlusOne) == add);
    SLANG_CHECK(getArgumentsOfCallValue(nPlusOne).getCount() == 2);
    SLANG_CHECK(getArgumentsOfCallValue(nPlusOne)[0] == paramN);
    SLANG_CHECK(getArgumentsOfCallValue(nPlusOne)[1] == constant(1));
    SLANG_CHECK(nPlusOne == call(add, paramN, constant(1)));
    SLANG_CHECK(nPlusOne != call(add, constant(1), paramN));
    SLANG_CHECK(nPlusOne != call(plus, paramN, constant(1)));

    // The rendering of a stuck call writes an operator between or before its arguments,
    // and the name of any other function before them. An argument of an operator stands
    // between parentheses when it is a stuck call itself.
    //
    const Value* nPlusOneTwice = call(multiply, nPlusOne, constant(2));
    SLANG_CHECK_VALUE(nPlusOne, "N + 1");
    SLANG_CHECK_VALUE(nPlusOneTwice, "(N + 1) * 2");
    SLANG_CHECK_VALUE(call(negate, paramN), "-N");
    SLANG_CHECK_VALUE(call(negate, nPlusOne), "-(N + 1)");
    SLANG_CHECK_VALUE(call(plus, paramN, nPlusOne), "plus(N, N + 1)");

    // The substitution of generic arguments computes a stuck call again, so the call
    // becomes a constant when its arguments become constants, and a stuck call of the
    // arguments that take their place otherwise.
    //
    const Value* three = constant(3);
    const Value* zero = constant(0);
    const Value* refToV = values.getDirectDeclRef(genericV);
    const Value* vOfThree = values.getSpecializedValue(refToV, makeConstArrayView(&three, 1));
    const Value* vOfZero = values.getSpecializedValue(refToV, makeConstArrayView(&zero, 1));
    const Value* vOfCall = values.getSpecializedValue(refToV, makeConstArrayView(&nPlusOne, 1));
    SLANG_CHECK_VALUE(vOfCall, "V<N + 1>");
    SLANG_CHECK(values.substituteArgumentsOfPath(nPlusOne, vOfThree, reducer) == constant(4));
    SLANG_CHECK(values.substituteArgumentsOfPath(nPlusOneTwice, vOfThree, reducer) == constant(8));
    SLANG_CHECK_VALUE(
        values.substituteArgumentsOfPath(nPlusOneTwice, vOfCall, reducer),
        "((N + 1) + 1) * 2");
    SLANG_CHECK_VALUE(
        values.substituteArgumentsOfPath(call(divide, constant(1), paramN), vOfZero, reducer),
        "1 / 0");
    SLANG_CHECK_VALUE(values.substituteArgumentsOfPath(vOfCall, vOfThree, reducer), "V<4>");
}

// The test `valueTableMakesPathsUnique` checks the references to declarations: their
// levels, which follow from the declarations, and their renderings.
//
SLANG_UNIT_TEST(valueTableMakesPathsUnique, NoRenderApi)
{
    ParsedModule parsed(UnownedStringSlice::fromLiteral(
        "struct S { let x: Int; struct T {} init() {} } func f() {}"));
    const SyntaxTree* tree = &parsed.getTree();
    const DeclBinding* moduleBinding = collectDeclarations(
        makeConstArrayView(&tree, 1),
        ConstArrayView<const DeclBinding*>(),
        parsed.arena);
    ValueTable values(parsed.arena);

    const Scope* moduleScope = moduleBinding->content->memberScope;
    const DeclBinding* structBinding =
        findBindingsWithName(*moduleScope, UnownedStringSlice("S"))[0];
    const DeclBinding* funcBinding = findBindingsWithName(*moduleScope, UnownedStringSlice("f"))[0];
    const Scope* structScope = structBinding->content->memberScope;
    const DeclBinding* fieldBinding =
        findBindingsWithName(*structScope, UnownedStringSlice("x"))[0];
    const DeclBinding* nestedBinding =
        findBindingsWithName(*structScope, UnownedStringSlice("T"))[0];
    // A constructor has no name, so we take it by its position after `x` and `T`.
    //
    const DeclBinding* constructorBinding = structScope->bindings[2];

    // A reference to a struct is a type, and a reference to a function, to a field or
    // to a module is an ordinary value.
    //
    const Value* structRef = values.getDirectDeclRef(structBinding);
    SLANG_CHECK_VALUE(structRef, "S");
    SLANG_CHECK(structRef->level == 1);
    SLANG_CHECK(structRef == values.getDirectDeclRef(structBinding));
    SLANG_CHECK(getBindingOfPath(structRef) == structBinding);
    SLANG_CHECK(getBaseOfPath(structRef) == nullptr);
    SLANG_CHECK(getStoredClassifier(structRef) == nullptr);
    SLANG_CHECK(values.getDirectDeclRef(funcBinding)->level == 0);
    SLANG_CHECK(values.getDirectDeclRef(moduleBinding)->level == 0);
    SLANG_CHECK_VALUE(values.getDirectDeclRef(moduleBinding), "<Module>");

    const Value* fieldRef = values.getStaticMemberRef(structRef, fieldBinding);
    SLANG_CHECK_VALUE(fieldRef, "S.x");
    SLANG_CHECK(fieldRef->level == 0);
    SLANG_CHECK(fieldRef == values.getStaticMemberRef(structRef, fieldBinding));
    SLANG_CHECK(getBaseOfPath(fieldRef) == structRef);
    SLANG_CHECK(getBindingOfPath(fieldRef) == fieldBinding);

    const Value* nestedRef = values.getStaticMemberRef(structRef, nestedBinding);
    SLANG_CHECK_VALUE(nestedRef, "S.T");
    SLANG_CHECK(nestedRef->level == 1);
    SLANG_CHECK(nestedRef != fieldRef);
    SLANG_CHECK_VALUE(values.getStaticMemberRef(structRef, constructorBinding), "S.<Constructor>");

    // A path to a type is a type like any other, so it can be an element of a tuple
    // type.
    //
    const Value* elements[] = {structRef, nestedRef};
    SLANG_CHECK_VALUE(values.getTupleType(makeConstArrayView(elements)), "(S, S.T)");
}

// The test `valueTableSpecializesGenerics` checks the references to what a generic
// declaration wraps: their parts, their levels and their renderings, and the
// substitution of their arguments for the generic parameters.
//
SLANG_UNIT_TEST(valueTableSpecializesGenerics, NoRenderApi)
{
    ParsedModule parsed(UnownedStringSlice::fromLiteral(
        "struct Box<T> { let x: T; func get<U>() {} } struct S {} func f<A, B>() {}"));
    const SyntaxTree* tree = &parsed.getTree();
    const DeclBinding* moduleBinding = collectDeclarations(
        makeConstArrayView(&tree, 1),
        ConstArrayView<const DeclBinding*>(),
        parsed.arena);
    ValueTable values(parsed.arena);

    const Scope* moduleScope = moduleBinding->content->memberScope;
    const DeclBinding* boxBinding =
        findBindingsWithName(*moduleScope, UnownedStringSlice("Box"))[0];
    const DeclBinding* structBinding =
        findBindingsWithName(*moduleScope, UnownedStringSlice("S"))[0];
    const DeclBinding* funcBinding = findBindingsWithName(*moduleScope, UnownedStringSlice("f"))[0];
    const Scope* boxScope = boxBinding->content->innerContent->memberScope;
    const DeclBinding* fieldBinding = findBindingsWithName(*boxScope, UnownedStringSlice("x"))[0];
    const DeclBinding* getBinding = findBindingsWithName(*boxScope, UnownedStringSlice("get"))[0];
    const Value* paramT = values.getDirectDeclRef(boxBinding->content->parameterScope->bindings[0]);
    const Value* paramU = values.getDirectDeclRef(getBinding->content->parameterScope->bindings[0]);
    const Value* paramB =
        values.getDirectDeclRef(funcBinding->content->parameterScope->bindings[1]);
    ReducerThatNothingAsks reducer;

    // A reference to a generic struct at its generic arguments is a type, and
    // `getContentOfPath` gives the content of the struct for it. For the reference to
    // the generic struct itself, `getContentOfPath` gives the generic content.
    //
    const Value* boxRef = values.getDirectDeclRef(boxBinding);
    const Value* refToS = values.getDirectDeclRef(structBinding);
    const Value* boxOfS = values.getSpecializedValue(boxRef, makeConstArrayView(&refToS, 1));
    SLANG_CHECK_VALUE(boxOfS, "Box<S>");
    SLANG_CHECK(boxOfS->level == 1);
    SLANG_CHECK(boxOfS == values.getSpecializedValue(boxRef, makeConstArrayView(&refToS, 1)));
    SLANG_CHECK(boxOfS != values.getSpecializedValue(boxRef, makeConstArrayView(&paramT, 1)));
    SLANG_CHECK(getBindingOfPath(boxOfS) == boxBinding);
    SLANG_CHECK(getBaseOfPath(boxOfS) == boxRef);
    SLANG_CHECK(getArgumentsOfSpecializedValue(boxOfS).getCount() == 1);

    SLANG_CHECK(getArgumentsOfSpecializedValue(boxOfS)[0] == refToS);
    SLANG_CHECK(getContentOfPath(boxRef)->contentClass == DeclContentClass::Generic);
    SLANG_CHECK(getContentOfPath(boxOfS)->contentClass == DeclContentClass::Struct);

    // The classifier of a path to a generic declaration classifies that path alone, and
    // lies one level above it: the classifier of a generic struct is a kind, and the
    // classifier of a generic function is a type. Neither is a proper type.
    //
    const Value* classifierOfBox = values.getGenericClassifier(boxRef);
    SLANG_CHECK_VALUE(classifierOfBox, "GenericClassifier(Box)");
    SLANG_CHECK(classifierOfBox->level == 2);
    SLANG_CHECK(classifierOfBox == values.getGenericClassifier(boxRef));
    SLANG_CHECK(getGenericOfGenericClassifier(classifierOfBox) == boxRef);
    SLANG_CHECK(!ProperType::contains(classifierOfBox));
    const Value* classifierOfFunc =
        values.getGenericClassifier(values.getDirectDeclRef(funcBinding));
    SLANG_CHECK_VALUE(classifierOfFunc, "GenericClassifier(f)");
    SLANG_CHECK(classifierOfFunc->level == 1);
    SLANG_CHECK(classifierOfFunc != classifierOfBox);
    SLANG_CHECK(!ProperType::contains(classifierOfFunc));

    // A member of a specialized struct is reached through the specialized struct, and
    // a generic member takes arguments of its own.
    //
    const Value* getOfBox = values.getStaticMemberRef(boxOfS, getBinding);
    const Value* getAtBox = values.getSpecializedValue(getOfBox, makeConstArrayView(&boxOfS, 1));
    SLANG_CHECK_VALUE(getAtBox, "Box<S>.get<Box<S>>");
    SLANG_CHECK(getAtBox->level == 0);
    SLANG_CHECK(getContentOfPath(getAtBox)->contentClass == DeclContentClass::Func);

    const Value* argumentsOfFunc[] = {refToS, boxOfS};
    const Value* funcAtArguments = values.getSpecializedValue(
        values.getDirectDeclRef(funcBinding),
        makeConstArrayView(argumentsOfFunc));
    SLANG_CHECK_VALUE(funcAtArguments, "f<S, Box<S>>");

    // A reference to a generic parameter becomes the argument that a path gives the
    // parameter, wherever on the path the argument stands, and stays as it is when the
    // path gives the parameter none.
    //
    SLANG_CHECK(values.substituteArgumentsOfPath(paramT, boxOfS, reducer) == refToS);
    SLANG_CHECK(values.substituteArgumentsOfPath(paramT, getAtBox, reducer) == refToS);
    SLANG_CHECK(values.substituteArgumentsOfPath(paramU, getAtBox, reducer) == boxOfS);
    SLANG_CHECK(values.substituteArgumentsOfPath(paramB, funcAtArguments, reducer) == boxOfS);
    SLANG_CHECK(values.substituteArgumentsOfPath(paramU, boxOfS, reducer) == paramU);
    SLANG_CHECK(values.substituteArgumentsOfPath(paramT, refToS, reducer) == paramT);

    // The substitution reaches the references at any depth of a type.
    //
    const Value* boxOfU = values.getSpecializedValue(boxRef, makeConstArrayView(&paramU, 1));
    FuncTypeParamDesc params[2];
    params[0].type = paramT;
    params[1].passingMode = PassingMode::InOut;
    params[1].type = boxOfU;
    const Value* elements[] = {paramT, paramU};
    const Value* funcType = values.getFuncType(
        makeConstArrayView(params),
        values.getTupleType(makeConstArrayView(elements)),
        paramT);
    SLANG_CHECK_VALUE(funcType, "(T, inout Box<U>) throws T -> (T, U)");
    SLANG_CHECK_VALUE(
        values.substituteArgumentsOfPath(funcType, getAtBox, reducer),
        "(S, inout Box<Box<S>>) throws S -> (S, Box<S>)");

    // A member that is reached through a generic at its own parameters becomes the
    // member of the generic at the arguments.
    //
    const Value* boxOfT = values.getSpecializedValue(boxRef, makeConstArrayView(&paramT, 1));
    const Value* fieldOfBoxOfT = values.getStaticMemberRef(boxOfT, fieldBinding);
    SLANG_CHECK_VALUE(fieldOfBoxOfT, "Box<T>.x");
    SLANG_CHECK(
        values.substituteArgumentsOfPath(fieldOfBoxOfT, boxOfS, reducer) ==
        values.getStaticMemberRef(boxOfS, fieldBinding));
}

// The test `valueTableMakesConformancePropositions` checks the proposition that a type
// conforms to an interface: its parts, its level, its classifier and its rendering,
// that the same parts give the same value, the substitution of generic arguments in
// its parts, and the substitution of its arguments in a value that is stated in terms
// of the parameters of its interface.
//
SLANG_UNIT_TEST(valueTableMakesConformancePropositions, NoRenderApi)
{
    ParsedModule parsed(UnownedStringSlice::fromLiteral(
        "interface I {} interface J<T> {} struct S : I {} struct Box<T> : J<S> {}"));
    const SyntaxTree* tree = &parsed.getTree();
    const DeclBinding* moduleBinding = collectDeclarations(
        makeConstArrayView(&tree, 1),
        ConstArrayView<const DeclBinding*>(),
        parsed.arena);
    ValueTable values(parsed.arena);

    const Scope* moduleScope = moduleBinding->content->memberScope;
    const DeclBinding* boxBinding =
        findBindingsWithName(*moduleScope, UnownedStringSlice("Box"))[0];
    const Value* refToI =
        values.getDirectDeclRef(findBindingsWithName(*moduleScope, UnownedStringSlice("I"))[0]);
    const Value* refToJ =
        values.getDirectDeclRef(findBindingsWithName(*moduleScope, UnownedStringSlice("J"))[0]);
    const Value* refToS =
        values.getDirectDeclRef(findBindingsWithName(*moduleScope, UnownedStringSlice("S"))[0]);
    const Value* boxRef = values.getDirectDeclRef(boxBinding);
    const Value* paramT = values.getDirectDeclRef(boxBinding->content->parameterScope->bindings[0]);
    const Value* boxOfS = values.getSpecializedValue(boxRef, makeConstArrayView(&refToS, 1));
    const Value* boxOfT = values.getSpecializedValue(boxRef, makeConstArrayView(&paramT, 1));
    ReducerThatNothingAsks reducer;

    // A conformance proposition has the level 1, `KindOfPropositions` classifies it,
    // and it is rendered as the type, a colon, and the interface.
    //
    const Value* sConformsToI = values.getConformanceProposition(refToI, refToS);
    SLANG_CHECK_VALUE(sConformsToI, "S : I");
    SLANG_CHECK(sConformsToI->level == 1);
    SLANG_CHECK(getStoredClassifier(sConformsToI) == values.getKindOfPropositions());
    SLANG_CHECK(getInterfaceOfConformanceProposition(sConformsToI) == refToI);
    SLANG_CHECK(getConformingTypeOfConformanceProposition(sConformsToI) == refToS);

    // The same interface and the same type give the same proposition, and another
    // type gives another proposition.
    //
    SLANG_CHECK(sConformsToI == values.getConformanceProposition(refToI, refToS));
    SLANG_CHECK(sConformsToI != values.getConformanceProposition(refToI, boxOfS));

    // The substitution of the generic arguments of a path reaches the interface and
    // the type of a proposition.
    //
    const Value* jOfT = values.getSpecializedValue(refToJ, makeConstArrayView(&paramT, 1));
    const Value* boxConformsToJ = values.getConformanceProposition(jOfT, boxOfT);
    SLANG_CHECK_VALUE(boxConformsToJ, "Box<T> : J<T>");
    SLANG_CHECK_VALUE(
        values.substituteArgumentsOfPath(boxConformsToJ, boxOfS, reducer),
        "Box<S> : J<S>");

    // The substitution of the arguments of a witness puts the conforming type of the
    // proposition of the witness in the place of the conforming type of its
    // interface, and the generic arguments of the interface in the place of its
    // generic parameters. The generic parameter `T` of `Box` in the conforming type
    // `Box<T>` stays as it is, although the generic parameter of `J` has the same
    // name. Each check passes the conformance of the struct as the witness of the
    // proposition. The values of these checks mention no self witness parameter, so
    // that witness takes the place of nothing.
    //
    const DeclBinding* bindingOfI = findBindingsWithName(*moduleScope, UnownedStringSlice("I"))[0];
    const DeclBinding* bindingOfJ = findBindingsWithName(*moduleScope, UnownedStringSlice("J"))[0];
    const Value* conformingTypeOfI =
        values.getDirectDeclRef(getConformingTypeParamOfInterface(getLeafContent(bindingOfI)));
    const Value* conformingTypeOfJ =
        values.getDirectDeclRef(getConformingTypeParamOfInterface(getLeafContent(bindingOfJ)));
    const Value* paramOfJ =
        values.getDirectDeclRef(bindingOfJ->content->parameterScope->bindings[0]);
    const Value* selfWitnessOfJ =
        values.getDirectDeclRef(getSelfWitnessParamOfInterface(getLeafContent(bindingOfJ)));
    const DeclBinding* bindingOfS = findBindingsWithName(*moduleScope, UnownedStringSlice("S"))[0];
    const Value* conformanceOfS =
        values.getStaticMemberRef(refToS, getLeafContent(bindingOfS)->memberScope->bindings[0]);
    const Value* conformanceOfBox =
        values.getStaticMemberRef(boxOfT, getLeafContent(boxBinding)->memberScope->bindings[0]);
    FuncTypeParamDesc params[2];
    params[0].type = conformingTypeOfJ;
    params[1].type = paramOfJ;
    const Value* funcType = values.getFuncType(makeConstArrayView(params), paramOfJ, nullptr);
    SLANG_CHECK_VALUE(funcType, "(This, T) -> T");
    const Value* jOfS = values.getSpecializedValue(refToJ, makeConstArrayView(&refToS, 1));
    const Value* boxConformsToJOfS = values.getConformanceProposition(jOfS, boxOfT);
    SLANG_CHECK_VALUE(
        values.substituteArgumentsOfWitness(funcType, conformanceOfBox, boxConformsToJOfS, reducer),
        "(Box<T>, S) -> S");

    // A proposition of an interface without generic parameters has the conforming
    // type as its one argument, and a reference to the conforming type of another
    // interface stays as it is.
    //
    const Value* conformingTypeOfIForS = values.substituteArgumentsOfWitness(
        conformingTypeOfI,
        conformanceOfS,
        sConformsToI,
        reducer);
    SLANG_CHECK(conformingTypeOfIForS == refToS);
    const Value* conformingTypeOfJForS = values.substituteArgumentsOfWitness(
        conformingTypeOfJ,
        conformanceOfS,
        sConformsToI,
        reducer);
    SLANG_CHECK(conformingTypeOfJForS == conformingTypeOfJ);

    // The self witness parameter of a generic interface is no generic parameter of
    // the interface, so the generic arguments of a path to the interface leave a
    // reference to it as it is.
    //
    SLANG_CHECK(values.substituteArgumentsOfPath(selfWitnessOfJ, jOfS, reducer) == selfWitnessOfJ);
}

// The test `valueTableRefersToRequirementsThroughWitnesses` checks the reference to a
// requirement of an interface through a witness: its parts, its level and its
// rendering, and that the same parts give the same value. It also checks that the
// rendering of a reference to a generic declaration at its generic arguments leaves
// out the argument of a witness parameter, what a substitution makes of a reference
// through a witness parameter that gets a witness, and the reference to a requirement
// through a conformance requirement through a witness.
//
SLANG_UNIT_TEST(valueTableRefersToRequirementsThroughWitnesses, NoRenderApi)
{
    ParsedModule parsed(UnownedStringSlice::fromLiteral(
        "interface I { associatedtype A; func m(); func n(); } struct S : I {} "
        "func f<T : I>() {} "
        "interface J { associatedtype B : I; } struct R : J {} func h<U : J>() {}"));
    const SyntaxTree* tree = &parsed.getTree();
    const DeclBinding* moduleBinding = collectDeclarations(
        makeConstArrayView(&tree, 1),
        ConstArrayView<const DeclBinding*>(),
        parsed.arena);
    ValueTable values(parsed.arena);

    const Scope* moduleScope = moduleBinding->content->memberScope;
    const DeclBinding* bindingOfI = findBindingsWithName(*moduleScope, UnownedStringSlice("I"))[0];
    const DeclBinding* bindingOfF = findBindingsWithName(*moduleScope, UnownedStringSlice("f"))[0];
    const Scope* requirements = getLeafContent(bindingOfI)->memberScope;
    const DeclBinding* requirementM =
        findBindingsWithName(*requirements, UnownedStringSlice("m"))[0];
    const DeclBinding* requirementN =
        findBindingsWithName(*requirements, UnownedStringSlice("n"))[0];
    const DeclBinding* requirementA =
        findBindingsWithName(*requirements, UnownedStringSlice("A"))[0];
    const ConstArrayView<const DeclBinding*> parametersOfF =
        bindingOfF->content->parameterScope->bindings;

    // A reference to a witness parameter is an ordinary value, and so is the
    // reference to a function requirement through it. The reference is rendered as
    // the source text names the requirement: after the name of the type parameter
    // that states the constraint of the witness parameter.
    //
    const Value* witness = values.getDirectDeclRef(parametersOfF[1]);
    SLANG_CHECK(witness->level == 0);
    const Value* mThroughWitness = values.getDynamicMemberRef(witness, requirementM);
    SLANG_CHECK_VALUE(mThroughWitness, "T.m");
    SLANG_CHECK(mThroughWitness->level == 0);
    SLANG_CHECK(getBindingOfPath(mThroughWitness) == requirementM);
    SLANG_CHECK(getBaseOfPath(mThroughWitness) == witness);
    SLANG_CHECK(getContentOfPath(mThroughWitness)->contentClass == DeclContentClass::Func);
    SLANG_CHECK(mThroughWitness == values.getDynamicMemberRef(witness, requirementM));
    SLANG_CHECK(mThroughWitness != values.getDynamicMemberRef(witness, requirementN));

    // A generic declaration takes an argument for each of its parameters, witness
    // parameters included, and the rendering shows the arguments that the source text
    // writes.
    //
    const Value* argumentsOfF[] = {values.getDirectDeclRef(parametersOfF[0]), witness};
    SLANG_CHECK_VALUE(
        values.getSpecializedValue(
            values.getDirectDeclRef(bindingOfF),
            makeConstArrayView(argumentsOfF)),
        "f<T>");

    // The reference to an associated type through a witness is a type. Through the
    // self witness of the interface, it is rendered as the name of the associated
    // type alone, as the declarations of the interface write it.
    //
    const Value* aThroughWitness = values.getDynamicMemberRef(witness, requirementA);
    SLANG_CHECK_VALUE(aThroughWitness, "T.A");
    SLANG_CHECK(aThroughWitness->level == 1);
    const DeclContent* contentOfI = getLeafContent(bindingOfI);
    const Value* selfWitness = values.getDirectDeclRef(getSelfWitnessParamOfInterface(contentOfI));
    const Value* aThroughSelfWitness = values.getDynamicMemberRef(selfWitness, requirementA);
    SLANG_CHECK_VALUE(aThroughSelfWitness, "A");

    // The substitution of the arguments of a witness puts the witness in the place
    // of the self witness of the interface. A reference through the self witness is
    // then one through the witness, when the witness is a witness parameter.
    //
    ReducerThatGivesOneValue reducer;
    const Value* typeParamOfF = values.getDirectDeclRef(parametersOfF[0]);
    const Value* refToI = values.getDirectDeclRef(bindingOfI);
    const Value* tConformsToI = values.getConformanceProposition(refToI, typeParamOfF);
    const Value* aForWitness =
        values.substituteArgumentsOfWitness(aThroughSelfWitness, witness, tConformsToI, reducer);
    SLANG_CHECK(aForWitness == aThroughWitness);
    SLANG_CHECK(reducer.latestRequirement == nullptr);

    // When the witness is a conformance, the reference becomes what the reducer
    // gives for the requirement through that conformance.
    //
    const DeclBinding* bindingOfS = findBindingsWithName(*moduleScope, UnownedStringSlice("S"))[0];
    const Value* refToS = values.getDirectDeclRef(bindingOfS);
    const DeclBinding* conformanceOfS = nullptr;
    for (const DeclBinding* member : bindingOfS->content->memberScope->bindings)
    {
        if (member->content->contentClass == DeclContentClass::Conformance)
            conformanceOfS = member;
    }
    SLANG_CHECK_ABORT(conformanceOfS != nullptr);
    const Value* conformance = values.getStaticMemberRef(refToS, conformanceOfS);
    const Value* sConformsToI = values.getConformanceProposition(refToI, refToS);
    reducer.valueToGive = values.getUnitType();
    const Value* aForConformance = values.substituteArgumentsOfWitness(
        aThroughSelfWitness,
        conformance,
        sConformsToI,
        reducer);
    SLANG_CHECK(aForConformance == values.getUnitType());
    SLANG_CHECK(reducer.latestConformance == conformance);
    SLANG_CHECK(reducer.latestRequirement == requirementA);

    // The substitution of the generic arguments of a path does the same for a
    // reference through a witness parameter whose argument is a conformance.
    //
    const Value* argumentsOfFAtS[] = {refToS, conformance};
    const Value* fAtS = values.getSpecializedValue(
        values.getDirectDeclRef(bindingOfF),
        makeConstArrayView(argumentsOfFAtS));
    reducer.latestConformance = nullptr;
    reducer.latestRequirement = nullptr;
    SLANG_CHECK(
        values.substituteArgumentsOfPath(aThroughWitness, fAtS, reducer) == values.getUnitType());
    SLANG_CHECK(reducer.latestConformance == conformance);
    SLANG_CHECK(reducer.latestRequirement == requirementA);

    // A base of an associated type states a conformance requirement of the interface,
    // which stands after the associated type. A path to a witness parameter is an
    // abstract witness, and so is the reference to a conformance requirement through
    // an abstract witness. A conformance of a struct is not, and neither is the
    // reference to another requirement through a witness.
    //
    const DeclBinding* bindingOfJ = findBindingsWithName(*moduleScope, UnownedStringSlice("J"))[0];
    const DeclBinding* bindingOfH = findBindingsWithName(*moduleScope, UnownedStringSlice("h"))[0];
    const DeclContent* contentOfJ = getLeafContent(bindingOfJ);
    const ConstArrayView<const DeclBinding*> requirementsOfJ =
        getRequirementsOfInterface(contentOfJ);
    SLANG_CHECK_ABORT(requirementsOfJ.getCount() == 2);
    const DeclBinding* requirementB = requirementsOfJ[0];
    const DeclBinding* requirementBConformsToI = requirementsOfJ[1];
    SLANG_CHECK_ABORT(
        requirementBConformsToI->content->contentClass == DeclContentClass::ConformanceRequirement);
    SLANG_CHECK(getAssociatedTypeOfConformanceRequirement(requirementBConformsToI) == requirementB);
    const Value* witnessOfU =
        values.getDirectDeclRef(bindingOfH->content->parameterScope->bindings[1]);
    const Value* witnessOfB = values.getDynamicMemberRef(witnessOfU, requirementBConformsToI);
    SLANG_CHECK(isAbstractWitness(witnessOfU));
    SLANG_CHECK(isAbstractWitness(witnessOfB));
    SLANG_CHECK(witnessOfB->level == 0);
    SLANG_CHECK(!isAbstractWitness(conformance));
    SLANG_CHECK(!isAbstractWitness(values.getDynamicMemberRef(witnessOfU, requirementB)));

    // The reference to a requirement through a conformance requirement through a
    // witness is rendered after the associated type of the conformance requirement.
    //
    const Value* aThroughWitnessOfB = values.getDynamicMemberRef(witnessOfB, requirementA);
    SLANG_CHECK_VALUE(aThroughWitnessOfB, "U.B.A");
    SLANG_CHECK(aThroughWitnessOfB->level == 1);
    SLANG_CHECK_VALUE(values.getDynamicMemberRef(witnessOfB, requirementM), "U.B.m");
    const Value* selfWitnessOfJ =
        values.getDirectDeclRef(getSelfWitnessParamOfInterface(contentOfJ));
    const Value* aThroughSelfWitnessOfJ = values.getDynamicMemberRef(
        values.getDynamicMemberRef(selfWitnessOfJ, requirementBConformsToI),
        requirementA);
    SLANG_CHECK_VALUE(aThroughSelfWitnessOfJ, "B.A");

    // A substitution that gives the root of such a reference an abstract witness
    // leaves a reference through that witness, and asks the reducer for nothing.
    //
    const Value* refToJ = values.getDirectDeclRef(bindingOfJ);
    const Value* typeParamOfH =
        values.getDirectDeclRef(bindingOfH->content->parameterScope->bindings[0]);
    const Value* uConformsToJ = values.getConformanceProposition(refToJ, typeParamOfH);
    reducer.latestConformance = nullptr;
    reducer.latestRequirement = nullptr;
    SLANG_CHECK(
        values.substituteArgumentsOfWitness(
            aThroughSelfWitnessOfJ,
            witnessOfU,
            uConformsToJ,
            reducer) == aThroughWitnessOfB);
    SLANG_CHECK(reducer.latestRequirement == nullptr);

    // A substitution that gives the root a conformance asks the reducer for the
    // conformance requirement through that conformance, and then for the requirement
    // through the witness that the reducer gave.
    //
    const DeclBinding* bindingOfR = findBindingsWithName(*moduleScope, UnownedStringSlice("R"))[0];
    const Value* refToR = values.getDirectDeclRef(bindingOfR);
    const DeclBinding* conformanceOfR = nullptr;
    for (const DeclBinding* member : bindingOfR->content->memberScope->bindings)
    {
        if (member->content->contentClass == DeclContentClass::Conformance)
            conformanceOfR = member;
    }
    SLANG_CHECK_ABORT(conformanceOfR != nullptr);
    const Value* rConformsToJ = values.getConformanceProposition(refToJ, refToR);
    reducer.valueToGive = conformance;
    SLANG_CHECK(
        values.substituteArgumentsOfWitness(
            aThroughSelfWitnessOfJ,
            values.getStaticMemberRef(refToR, conformanceOfR),
            rConformsToJ,
            reducer) == conformance);
    SLANG_CHECK(reducer.latestConformance == conformance);
    SLANG_CHECK(reducer.latestRequirement == requirementA);

    // A conformance requirement that the reducer gives the error value for makes the
    // reference through it the error value.
    //
    reducer.valueToGive = values.getErrorValue();
    reducer.latestRequirement = nullptr;
    SLANG_CHECK(
        values.substituteArgumentsOfWitness(
            aThroughSelfWitnessOfJ,
            values.getStaticMemberRef(refToR, conformanceOfR),
            rConformsToJ,
            reducer) == values.getErrorValue());
    SLANG_CHECK(reducer.latestRequirement == requirementBConformsToI);
}
