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
    SLANG_CHECK(values.substituteArgumentsOfPath(paramT, boxOfS) == refToS);
    SLANG_CHECK(values.substituteArgumentsOfPath(paramT, getAtBox) == refToS);
    SLANG_CHECK(values.substituteArgumentsOfPath(paramU, getAtBox) == boxOfS);
    SLANG_CHECK(values.substituteArgumentsOfPath(paramB, funcAtArguments) == boxOfS);
    SLANG_CHECK(values.substituteArgumentsOfPath(paramU, boxOfS) == paramU);
    SLANG_CHECK(values.substituteArgumentsOfPath(paramT, refToS) == paramT);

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
        values.substituteArgumentsOfPath(funcType, getAtBox),
        "(S, inout Box<Box<S>>) throws S -> (S, Box<S>)");

    // A member that is reached through a generic at its own parameters becomes the
    // member of the generic at the arguments.
    //
    const Value* boxOfT = values.getSpecializedValue(boxRef, makeConstArrayView(&paramT, 1));
    const Value* fieldOfBoxOfT = values.getStaticMemberRef(boxOfT, fieldBinding);
    SLANG_CHECK_VALUE(fieldOfBoxOfT, "Box<T>.x");
    SLANG_CHECK(
        values.substituteArgumentsOfPath(fieldOfBoxOfT, boxOfS) ==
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
        "interface I {} interface J<T> {} struct S {} struct Box<T> {}"));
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
    SLANG_CHECK_VALUE(values.substituteArgumentsOfPath(boxConformsToJ, boxOfS), "Box<S> : J<S>");

    // The substitution of the arguments of a proposition puts the conforming type of
    // the proposition in the place of the conforming type of its interface, and the
    // generic arguments of the interface in the place of its generic parameters. The
    // generic parameter `T` of `Box` in the conforming type `Box<T>` stays as it is,
    // although the generic parameter of `J` has the same name.
    //
    const DeclBinding* bindingOfI = findBindingsWithName(*moduleScope, UnownedStringSlice("I"))[0];
    const DeclBinding* bindingOfJ = findBindingsWithName(*moduleScope, UnownedStringSlice("J"))[0];
    const Value* conformingTypeOfI =
        values.getDirectDeclRef(getConformingTypeParamOfInterface(getLeafContent(bindingOfI)));
    const Value* conformingTypeOfJ =
        values.getDirectDeclRef(getConformingTypeParamOfInterface(getLeafContent(bindingOfJ)));
    const Value* paramOfJ =
        values.getDirectDeclRef(bindingOfJ->content->parameterScope->bindings[0]);
    FuncTypeParamDesc params[2];
    params[0].type = conformingTypeOfJ;
    params[1].type = paramOfJ;
    const Value* funcType = values.getFuncType(makeConstArrayView(params), paramOfJ, nullptr);
    SLANG_CHECK_VALUE(funcType, "(<ConformingTypeParam>, T) -> T");
    const Value* jOfS = values.getSpecializedValue(refToJ, makeConstArrayView(&refToS, 1));
    const Value* boxConformsToJOfS = values.getConformanceProposition(jOfS, boxOfT);
    SLANG_CHECK_VALUE(
        values.substituteArgumentsOfProposition(funcType, boxConformsToJOfS),
        "(Box<T>, S) -> S");

    // A proposition of an interface without generic parameters has the conforming
    // type as its one argument, and a reference to the conforming type of another
    // interface stays as it is.
    //
    SLANG_CHECK(values.substituteArgumentsOfProposition(conformingTypeOfI, sConformsToI) == refToS);
    SLANG_CHECK(
        values.substituteArgumentsOfProposition(conformingTypeOfJ, sConformsToI) ==
        conformingTypeOfJ);
}

// The test `valueTableRefersToRequirementsThroughWitnesses` checks the reference to a
// requirement of an interface through a witness: its parts, its level and its
// rendering, and that the same parts give the same value. It also checks that the
// rendering of a reference to a generic declaration at its generic arguments leaves
// out the argument of a witness parameter.
//
SLANG_UNIT_TEST(valueTableRefersToRequirementsThroughWitnesses, NoRenderApi)
{
    ParsedModule parsed(
        UnownedStringSlice::fromLiteral("interface I { func m(); func n(); } func f<T : I>() {}"));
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
    const ConstArrayView<const DeclBinding*> parametersOfF =
        bindingOfF->content->parameterScope->bindings;

    // A reference to a witness parameter is an ordinary value, and so is the
    // reference to a function requirement through it. The reference is rendered as
    // the witness, a dot, and the name of the requirement.
    //
    const Value* witness = values.getDirectDeclRef(parametersOfF[1]);
    SLANG_CHECK(witness->level == 0);
    const Value* mThroughWitness = values.getDynamicMemberRef(witness, requirementM);
    SLANG_CHECK_VALUE(mThroughWitness, "<WitnessParam>.m");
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
}
