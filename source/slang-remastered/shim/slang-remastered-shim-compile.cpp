// slang-remastered-shim-compile.cpp

//
// # Compiling a Module with the Remastered Front End
//
// This file defines the functions through which the compiler's common objects have the
// front end of this library compile the source code of a translation unit, find the
// entry points of the module that results, and build a program from them. The headers
// of the compiler declare those functions, and state at each declaration what every
// definition of the function does. `shim.md` says why the shim defines them.
//
// The file has five parts, in this order:
//
// - Describing a module to the program layer
// - Checking a translation unit, and lowering it to IR
// - Finding and validating entry points
// - Assembling the program of a compile request
// - Lowering the layout of a program
//
// A comment at the start of each part says how the part works. The records that the
// parts share come before the first part.
//

#include "compiler-core/slang-name.h"
#include "core/slang-io.h"
#include "slang-remastered/front-end/checker/slang-remastered-module.h"
#include "slang-remastered/front-end/checker/slang-remastered-stage-attributes.h"
#include "slang-remastered/front-end/hir/slang-remastered-core-types.h"
#include "slang-remastered/lowering/slang-remastered-lowering.h"
#include "slang/ir/slang-ir-insts.h"
#include "slang/ir/slang-ir-validate.h"
#include "slang/layout-and-binding/slang-layout-lowering.h"
#include "slang/layout-and-binding/slang-type-layout.h"
#include "slang/lower-to-ir/slang-lower-to-ir.h"
#include "slang/semantic-checking/slang-check-impl.h"
#include "slang/slang-compiler.h"
#include "slang/slang-front-end.h"
#include "slang/slang-mangle.h"
#include "slang/slang-markdown.h"
#include "slang/slang-module-ir-pipeline.h"
#include "slang/slang-program-assembly.h"
#include "slang/slang-rich-diagnostics.h"

namespace Slang
{

namespace
{

/// An entry point of a module that the remastered front end checked, with the
/// declaration that stands for it in the AST.
///
struct CheckedEntryPoint
{
    /// The binding of the entry point in the checked module.
    ///
    const SlangRemastered::DeclBinding* binding = nullptr;

    /// The function declaration that the shim added to the module declaration for the
    /// entry point.
    ///
    FuncDecl* funcDecl = nullptr;

    /// The stage attributes of the entry point.
    ///
    SlangRemastered::StageAttributes stageAttributes;
};

/// A program parameter, or a field of a struct, of a module that the remastered front
/// end checked, with the declaration that stands for it in the AST.
///
struct CheckedProgramParamOrField
{
    /// The binding of the program parameter or of the field in the checked module.
    ///
    const SlangRemastered::DeclBinding* binding = nullptr;

    /// The variable declaration that the shim added for it. The declaration of a
    /// program parameter is a member of the module declaration. The declaration of a
    /// field is a member of the struct declaration that stands for the struct that
    /// declares the field.
    ///
    VarDecl* varDecl = nullptr;
};

/// What the shim found out about a parameter of an entry point, and needs in order to
/// declare the parameter in the AST.
///
struct EntryPointParamDescription
{
    /// The binding of the parameter in the checked module.
    ///
    const SlangRemastered::DeclBinding* binding = nullptr;

    /// The type of the AST that describes the type of the parameter.
    ///
    Type* type = nullptr;

    /// The attribute `[SystemValue(...)]` of the parameter.
    ///
    SlangRemastered::SystemValueAttribute systemValueAttribute;

    /// Whether the parameter is a uniform parameter: one with the rate modifier
    /// `@Uniform`.
    ///
    bool isUniform = false;
};

/// How far the shim has described a struct of a module to the program layer.
///
struct DescriptionOfStruct
{
    /// The struct declaration that stands for the struct in the AST. It is null for a
    /// struct that the shim cannot describe, and for a struct whose fields the shim is
    /// describing.
    ///
    StructDecl* structDecl = nullptr;

    /// For a struct without a struct declaration, the part of the struct that the shim
    /// cannot describe, as `tryGetASTTypeOfType()` names such a part.
    ///
    const char* unsupportedPart = nullptr;
};

/// What a module keeps of its check by the remastered front end.
///
struct CheckedModuleState : RefObject
{
    /// The compile scope of the check, which owns the syntax and the facts of the module.
    ///
    SlangRemastered::CompileScope compileScope;

    /// The checked module.
    ///
    /// Its binding is null when the check did not run, because the translation unit has
    /// no source file. A user of the API can add a translation unit to a compile request
    /// and give it no source file, and the module of such a translation unit is empty.
    ///
    SlangRemastered::CheckedModule checkedModule;

    /// The entry points of the module that have a declaration in the AST.
    ///
    List<CheckedEntryPoint> entryPoints;

    /// The program parameters of the module, and the fields of its structs, that have a
    /// declaration in the AST.
    ///
    List<CheckedProgramParamOrField> programParamsAndFields;

    /// How far the shim has described each struct of the module that it has met in the
    /// type of a parameter.
    ///
    Dictionary<const SlangRemastered::DeclBinding*, DescriptionOfStruct> descriptionsOfStructs;

    /// Whether `entryPoints` holds every entry point of the module.
    ///
    /// The list lacks an entry point in three cases, and an error has been reported in
    /// each:
    ///
    /// - The translation unit has a literate source file, which the shim does not
    ///   check.
    /// - The check of the module reported an error, after which the shim describes
    ///   nothing of the module.
    /// - The shim cannot describe the entry point.
    ///
    bool hasEveryEntryPoint = false;
};

} // namespace

/// Get what `module` keeps of its check by the remastered front end, or null.
///
/// The result is null for a module that `checkTranslationUnit()` has not checked, such as
/// a module that the library loaded from its serialized form.
///
static CheckedModuleState* findCheckedModuleState(Module* module)
{
    return static_cast<CheckedModuleState*>(module->getFrontEndState());
}

/// Get the record of `state` for the entry point that `funcDecl` stands for, or null when
/// `state` has no such record.
///
static const CheckedEntryPoint* findCheckedEntryPoint(
    const CheckedModuleState* state,
    const FuncDecl* funcDecl)
{
    for (const CheckedEntryPoint& checkedEntryPoint : state->entryPoints)
    {
        if (checkedEntryPoint.funcDecl == funcDecl)
            return &checkedEntryPoint;
    }
    return nullptr;
}

/// Report that the compiler does not support `construct` yet, at `location`.
///
/// `construct` completes the sentence "the compiler does not support ... yet".
///
static void diagnoseNotSupportedYet(DiagnosticSink* sink, const char* construct, SourceLoc location)
{
    sink->diagnose(Diagnostics::NotSupportedYet{.construct = construct, .location = location});
}

/// Report that the front end of this library does not support `construct` yet, for a
/// construct that has no location in the source code, such as an argument of a compile
/// request.
///
/// `construct` completes the sentence "the front end does not support ... yet".
///
static void diagnoseNotSupportedYetWithoutLocation(DiagnosticSink* sink, const char* construct)
{
    sink->diagnose(Diagnostics::FrontEndDoesNotSupport{
        .frontEnd = getFrontEndDesc().name,
        .construct = construct});
}

//
// ## Describing a Module to the Program Layer
//
// The *program layer* is the part of the common objects that assembles a program from
// modules, lays out its parameters, and describes it to a user. It reads the
// declarations of a module from the compiler's AST, which the remastered front end does
// not produce. The shim therefore *describes* to the program layer each declaration of
// a module that the program layer has to see: it adds to the module declaration a
// declaration of the AST that stands for the declaration of the module.
//
// - Each program parameter of the module becomes a variable declaration of module
//   scope.
// - Each entry point of the module becomes a function declaration with the result type
//   `void`, and with a parameter declaration for each parameter of the entry point.
//
// The program layer lays out a parameter by its type, so the declaration of each
// parameter, of a program or of an entry point, has a type of the AST.
// `tryGetASTTypeOfType()` gives the type of the AST that describes a type of the
// remastered front end, for the types that the shim can describe. Where such a type is
// a struct of the module, the shim also adds a struct declaration to the module
// declaration, with a variable declaration for each field.
//
// The shim reports each program parameter and each entry point that it cannot describe,
// in `addDeclOfProgramParamOrDiagnose()` and in `tryDescribeEntryPoint()`. The request
// fails with such a report.
//

/// Get the location of the name of the declaration of `binding`.
///
static SourceLoc getLocOfName(const SlangRemastered::DeclBinding* binding)
{
    return SlangRemastered::getRangeOfToken(*binding->tree, binding->nameToken).begin;
}

/// Get the fact of the analysis `analysis` about the declaration of `binding`, which
/// the check of the module has left in the analysis tables of `compileScope`.
///
static const SlangRemastered::AnalysisResult& getFact(
    const SlangRemastered::CompileScope& compileScope,
    SlangRemastered::Analysis analysis,
    const SlangRemastered::DeclBinding* binding)
{
    SlangRemastered::AnalysisKey key;
    key.analysis = analysis;
    key.binding = binding;
    const SlangRemastered::AnalysisResult* result = compileScope.analyses.findResult(key);
    SLANG_ASSERT(result);
    return *result;
}

/// Record in `decl`, a declaration that the shim added to the AST, that nothing remains
/// for a checker of the AST to do.
///
/// The AST records how far the legacy checker has checked each declaration, and code
/// that reads a declaration can ask for a state that the declaration has not reached.
/// The remastered front end has checked what the declaration describes, so we record
/// the last state.
///
static void markDeclAsChecked(Decl* decl)
{
    decl->setCheckState(DeclCheckState::CapabilityChecked);
}

/// Does the declaration of `binding` have generic parameters of its own?
///
static bool hasGenericParameters(const SlangRemastered::DeclBinding* binding)
{
    // The content of a generic declaration wraps the content of the declaration that
    // its parameters apply to, so the two differ for a generic declaration only.
    //
    return SlangRemastered::getLeafContent(binding) != binding->content;
}

static Type* tryGetASTTypeOfType(
    Module* module,
    CheckedModuleState* state,
    const SlangRemastered::Value* type,
    const char*& outUnsupportedPart);

/// Get the struct declaration of the AST that describes the struct of `binding`, a
/// struct of module scope of the module `module` without generic parameters, or null
/// when the shim cannot describe the struct.
///
/// The shim can describe a struct when it can describe the type of each of its fields,
/// as `tryGetASTTypeOfType()` decides, and when no such type leads back to the struct
/// itself. The first call for a struct that the shim can describe adds the struct
/// declaration to the module declaration of `module`, and records the fields in
/// `state`. For a struct that the shim cannot describe, the function sets
/// `outUnsupportedPart` as `tryGetASTTypeOfType()` does.
///
static StructDecl* tryGetDeclOfStruct(
    Module* module,
    CheckedModuleState* state,
    const SlangRemastered::DeclBinding* binding,
    const char*& outUnsupportedPart)
{
    if (DescriptionOfStruct* found = state->descriptionsOfStructs.tryGetValue(binding))
    {
        if (!found->structDecl)
            outUnsupportedPart = found->unsupportedPart;
        return found->structDecl;
    }

    // While we describe the fields, the struct has no declaration that the type of a
    // field could refer to. The shim therefore cannot describe a struct with a field
    // whose type leads back to the struct: neither a struct that holds itself, which
    // has no layout, nor a struct that holds a buffer of itself. The record of the
    // struct says so until the struct has its declaration.
    //
    DescriptionOfStruct description;
    description.unsupportedPart = "a struct with a field whose type leads back to the struct";
    state->descriptionsOfStructs.add(binding, description);

    // We find the type of each field before we create a declaration, so that the struct
    // declaration has every field of the struct from the start. When the shim cannot
    // describe the type of a field, the struct declarations that describe the types of
    // the fields before it stay in the module declaration.
    //
    List<const SlangRemastered::DeclBinding*> fieldBindings;
    List<Type*> fieldTypes;
    const SlangRemastered::Scope* memberScope =
        SlangRemastered::getLeafContent(binding)->memberScope;
    for (const SlangRemastered::DeclBinding* member : memberScope->bindings)
    {
        if (member->content->contentClass != SlangRemastered::DeclContentClass::Field)
            continue;
        const SlangRemastered::Value* typeOfField =
            getFact(state->compileScope, SlangRemastered::Analysis::Signature, member).value;
        const char* unsupportedPartOfField = nullptr;
        Type* fieldType = tryGetASTTypeOfType(module, state, typeOfField, unsupportedPartOfField);
        if (!fieldType)
        {
            state->descriptionsOfStructs[binding].unsupportedPart = unsupportedPartOfField;
            outUnsupportedPart = unsupportedPartOfField;
            return nullptr;
        }
        fieldBindings.add(member);
        fieldTypes.add(fieldType);
    }

    auto astBuilder = module->getASTBuilder();
    auto namePool = astBuilder->getNamePool();
    auto structDecl = astBuilder->create<StructDecl>();
    const SourceLoc loc = getLocOfName(binding);
    structDecl->nameAndLoc = NameLoc(namePool->getName(String(binding->name)), loc);
    structDecl->loc = loc;
    for (Index i = 0; i < fieldBindings.getCount(); i++)
    {
        const SourceLoc locOfField = getLocOfName(fieldBindings[i]);
        auto fieldDecl = astBuilder->create<VarDecl>();
        fieldDecl->nameAndLoc =
            NameLoc(namePool->getName(String(fieldBindings[i]->name)), locOfField);
        fieldDecl->loc = locOfField;
        fieldDecl->type.type = fieldTypes[i];
        markDeclAsChecked(fieldDecl);
        structDecl->addMember(fieldDecl);

        CheckedProgramParamOrField checkedField;
        checkedField.binding = fieldBindings[i];
        checkedField.varDecl = fieldDecl;
        state->programParamsAndFields.add(checkedField);
    }
    markDeclAsChecked(structDecl);
    module->getModuleDecl()->addMember(structDecl);

    description.structDecl = structDecl;
    description.unsupportedPart = nullptr;
    state->descriptionsOfStructs[binding] = description;
    return structDecl;
}

/// Get the type of the AST that describes `type`, a type of the remastered front end
/// that is no core type, or null when the shim cannot describe `type`.
///
/// The shim can describe such a type when it is a struct of module scope of `module`
/// that has no generic parameters, and that `tryGetDeclOfStruct()` can describe. For
/// any other type, the function sets `outUnsupportedPart` as `tryGetASTTypeOfType()`
/// does.
///
static Type* tryGetASTTypeOfStructType(
    Module* module,
    CheckedModuleState* state,
    const SlangRemastered::Value* type,
    const char*& outUnsupportedPart)
{
    // The shim describes no type but a core type and a struct yet. An enum, a tuple and
    // a function type are among the types that it cannot describe.
    //
    const char* const typeThatIsNeitherCoreTypeNorStruct =
        "a type that is neither a type of the core module nor a struct";
    if (!SlangRemastered::isNominalType(type))
    {
        outUnsupportedPart = typeThatIsNeitherCoreTypeNorStruct;
        return nullptr;
    }
    const SlangRemastered::DeclBinding* binding = SlangRemastered::getBindingOfPath(type);
    if (SlangRemastered::getLeafContent(binding)->contentClass !=
        SlangRemastered::DeclContentClass::Struct)
    {
        outUnsupportedPart = typeThatIsNeitherCoreTypeNorStruct;
        return nullptr;
    }

    // A struct with generic parameters is a type only at generic arguments, and the
    // shim cannot describe a generic parameter in the AST yet.
    //
    if (hasGenericParameters(binding))
    {
        outUnsupportedPart = "a struct with generic parameters";
        return nullptr;
    }

    // The shim adds each struct declaration to the module declaration. A struct that
    // another declaration holds would need its declaration inside the declaration of
    // the AST that stands for that other one, and a struct of another module would need
    // its declaration in the AST of that module. The shim adds neither yet.
    //
    if (binding->scope != state->checkedModule.binding->content->memberScope)
    {
        outUnsupportedPart = "a struct that is no declaration of module scope";
        return nullptr;
    }

    StructDecl* structDecl = tryGetDeclOfStruct(module, state, binding, outUnsupportedPart);
    if (!structDecl)
        return nullptr;
    return DeclRefType::create(module->getASTBuilder(), makeDeclRef(structDecl));
}

/// Get the type of the AST that describes `type` to the program layer, or null when the
/// shim cannot describe `type`.
///
/// `type` is a type of the remastered front end that the check of `module` produced,
/// and `state` is what `module` keeps of that check. The shim can describe these types:
///
/// - A scalar core type
/// - An array type or a vector type whose element type the shim can describe, and whose
///   element count is a constant; the element type of a vector type must be a scalar
///   core type
/// - A structured buffer type or a parameter group type whose element type the shim can
///   describe
/// - A byte address buffer type
/// - A struct that `tryGetASTTypeOfStructType()` can describe
///
/// For a struct, the function adds the declarations that describe the struct to the
/// module declaration of `module`, and records them in `state`. Those declarations stay
/// when the function then finds another part of `type` that the shim cannot describe.
///
/// For a type that the shim cannot describe, the function sets `outUnsupportedPart` to
/// a phrase for the first part of `type` that it found the shim unable to describe. The
/// phrase is a string literal that completes the sentence "the compiler does not
/// support ... in the type of a parameter yet".
///
static Type* tryGetASTTypeOfType(
    Module* module,
    CheckedModuleState* state,
    const SlangRemastered::Value* type,
    const char*& outUnsupportedPart)
{
    using SlangRemastered::CoreType;
    auto astBuilder = module->getASTBuilder();
    const SlangRemastered::CompileScope& compileScope = state->compileScope;

    CoreType coreType = CoreType::Count;
    if (!SlangRemastered::tryGetCoreTypeOfType(compileScope.coreModule, type, coreType))
        return tryGetASTTypeOfStructType(module, state, type, outUnsupportedPart);

    // A scalar core type stands for a base type of the inherited compiler.
    //
    if (SlangRemastered::isScalarCoreType(coreType))
    {
        return astBuilder->getBuiltinType(SlangRemastered::getBaseTypeOfScalarCoreType(coreType));
    }

    switch (coreType)
    {
    // A vector type has the form of an array type, so the functions that read an array
    // type give the element type and the element count of either.
    //
    case CoreType::Array:
    case CoreType::Vector:
        {
            Type* elementType = tryGetASTTypeOfType(
                module,
                state,
                SlangRemastered::getElementTypeOfArrayType(type),
                outUnsupportedPart);
            if (!elementType)
                return nullptr;

            // The element count of a type of the AST is a value of the AST, and the
            // shim can describe only a constant as such a value. The count of a type
            // that names a generic parameter, for example, is no constant.
            //
            const SlangRemastered::Value* elementCount =
                SlangRemastered::getElementCountOfArrayType(type);
            if (elementCount->valueClass != SlangRemastered::ValueClass::IntValue)
            {
                outUnsupportedPart = "an element count that is no constant";
                return nullptr;
            }
            IntVal* elementCountVal = astBuilder->getIntVal(
                astBuilder->getIntType(),
                SlangRemastered::getIntegerOfIntValue(elementCount));

            if (coreType == CoreType::Array)
                return astBuilder->getArrayType(elementType, elementCountVal);

            // The program layer lays out a vector from the base type of its elements.
            //
            if (!as<BasicExpressionType>(elementType))
            {
                outUnsupportedPart = "a vector whose elements are no scalars";
                return nullptr;
            }
            return astBuilder->getVectorType(elementType, elementCountVal);
        }

    case CoreType::RWStructuredBuffer:
    case CoreType::StructuredBuffer:
        {
            Type* elementType = tryGetASTTypeOfType(
                module,
                state,
                SlangRemastered::getElementTypeOfStructuredBufferType(type),
                outUnsupportedPart);
            if (!elementType)
                return nullptr;
            if (coreType == CoreType::RWStructuredBuffer)
                return astBuilder->getRWStructuredBufferType(elementType);
            return astBuilder->getStructuredBufferType(elementType);
        }

    // The byte address buffer types have no generic parameter, so we pass no generic
    // argument.
    //
    case CoreType::ByteAddressBuffer:
        return astBuilder->getSpecializedBuiltinType(nullptr, "HLSLSizedByteAddressBufferType");
    case CoreType::RWByteAddressBuffer:
        return astBuilder->getSpecializedBuiltinType(nullptr, "HLSLSizedRWByteAddressBufferType");

    case CoreType::ConstantBuffer:
    case CoreType::ParameterBlock:
        {
            Type* elementType = tryGetASTTypeOfType(
                module,
                state,
                SlangRemastered::getElementTypeOfParameterGroupType(type),
                outUnsupportedPart);
            if (!elementType)
                return nullptr;
            if (coreType == CoreType::ParameterBlock)
                return astBuilder->getParameterBlockType(elementType);

            // The remastered language has no way to state the rules by which the
            // element of a constant buffer is laid out, so every constant buffer states
            // the type that names the default rules. The generic declaration of the
            // base-language module takes the element type and that type.
            //
            Val* genericArguments[] = {elementType, astBuilder->getDefaultLayoutType()};
            return astBuilder->getSpecializedBuiltinType(
                makeArrayView(genericArguments),
                "ConstantBufferType");
        }

    default:
        break;
    }
    SLANG_UNREACHABLE("a core type that the shim does not know");
}

/// Does `type` hold a buffer or a parameter group: is it a structured buffer type, a
/// byte address buffer type or a parameter group type, an array of a type that holds
/// one, or a struct with a field whose type holds one? A *buffer* is a structured
/// buffer or a byte address buffer.
///
/// `type` must be a type of the remastered front end that the shim can describe, as
/// `tryGetASTTypeOfType()` decides.
///
static bool doesTypeHoldBufferOrParameterGroup(
    const SlangRemastered::CompileScope& compileScope,
    const SlangRemastered::Value* type)
{
    using SlangRemastered::CoreType;

    // A type that is no core type, and that the shim can describe, is a struct whose
    // fields lead to no struct twice, so the recursion over the fields ends.
    //
    CoreType coreType = CoreType::Count;
    if (!SlangRemastered::tryGetCoreTypeOfType(compileScope.coreModule, type, coreType))
    {
        const SlangRemastered::DeclBinding* binding = SlangRemastered::getBindingOfPath(type);
        const SlangRemastered::Scope* memberScope =
            SlangRemastered::getLeafContent(binding)->memberScope;
        for (const SlangRemastered::DeclBinding* member : memberScope->bindings)
        {
            if (member->content->contentClass != SlangRemastered::DeclContentClass::Field)
                continue;
            const SlangRemastered::Value* typeOfField =
                getFact(compileScope, SlangRemastered::Analysis::Signature, member).value;
            if (doesTypeHoldBufferOrParameterGroup(compileScope, typeOfField))
                return true;
        }
        return false;
    }

    // A scalar holds neither.
    //
    if (SlangRemastered::isScalarCoreType(coreType))
        return false;

    switch (coreType)
    {
    case CoreType::RWStructuredBuffer:
    case CoreType::StructuredBuffer:
    case CoreType::ConstantBuffer:
    case CoreType::ParameterBlock:
    case CoreType::ByteAddressBuffer:
    case CoreType::RWByteAddressBuffer:
        return true;

    case CoreType::Array:
        return doesTypeHoldBufferOrParameterGroup(
            compileScope,
            SlangRemastered::getElementTypeOfArrayType(type));

    // The elements of a vector that the shim can describe are scalars.
    //
    case CoreType::Vector:
        return false;

    default:
        break;
    }
    SLANG_UNREACHABLE("a core type that the shim does not know");
}

/// Report to `sink`, at `location`, that the shim cannot describe `unsupportedPart` in
/// the type of `ownerOfType`.
///
/// `unsupportedPart` must be a phrase that `tryGetASTTypeOfType()` gave, and
/// `ownerOfType` a phrase for the declaration that has the type, such as "a program
/// parameter".
///
static void diagnoseUnsupportedPartOfType(
    DiagnosticSink* sink,
    const char* unsupportedPart,
    const char* ownerOfType,
    SourceLoc location)
{
    StringBuilder construct;
    construct << unsupportedPart << " in the type of " << ownerOfType;
    diagnoseNotSupportedYet(sink, construct.getBuffer(), location);
}

/// Describe the program parameter of `binding` to the program layer: add a variable
/// declaration for it to the module declaration of `module`, and record the program
/// parameter with that declaration in `state`.
///
/// When the shim cannot describe the type of the program parameter, as
/// `tryGetASTTypeOfType()` decides, the function adds no variable declaration, and
/// reports the program parameter to `sink`.
///
static void addDeclOfProgramParamOrDiagnose(
    Module* module,
    CheckedModuleState* state,
    const SlangRemastered::DeclBinding* binding,
    DiagnosticSink* sink)
{
    auto astBuilder = module->getASTBuilder();
    const SourceLoc loc = getLocOfName(binding);

    const SlangRemastered::Value* typeOfParam =
        getFact(state->compileScope, SlangRemastered::Analysis::Signature, binding).value;
    const char* unsupportedPart = nullptr;
    Type* type = tryGetASTTypeOfType(module, state, typeOfParam, unsupportedPart);
    if (!type)
    {
        diagnoseUnsupportedPartOfType(sink, unsupportedPart, "a program parameter", loc);
        return;
    }

    auto varDecl = astBuilder->create<VarDecl>();
    varDecl->nameAndLoc = NameLoc(astBuilder->getNamePool()->getName(String(binding->name)), loc);
    varDecl->loc = loc;
    varDecl->type.type = type;

    // The program layer takes a variable of module scope as a shader parameter of the
    // module, which is what a program parameter is. It warns about such a variable that
    // does not have the modifier `uniform` of the legacy language. The legacy parser
    // gives a `param` declaration that modifier, with the keyword `param` as the name
    // that a diagnostic prints for it, and we give the variable declaration the same.
    //
    auto uniformModifier = astBuilder->create<HLSLUniformModifier>();
    uniformModifier->keywordName = astBuilder->getNamePool()->getName("param");
    uniformModifier->loc = loc;
    varDecl->modifiers.first = uniformModifier;

    markDeclAsChecked(varDecl);
    module->getModuleDecl()->addMember(varDecl);

    CheckedProgramParamOrField checkedProgramParam;
    checkedProgramParam.binding = binding;
    checkedProgramParam.varDecl = varDecl;
    state->programParamsAndFields.add(checkedProgramParam);
}

/// Find what the shim needs in order to declare the parameter of `paramBinding` in the
/// AST: a parameter of an entry point of the stage `stage`, which the function type of
/// the entry point gives as `param`.
///
/// Returns false, and reports the parameter to `sink`, when the shim cannot describe
/// the parameter. `tryDescribeEntryPointParams()` lists those cases.
///
static bool tryDescribeEntryPointParam(
    Module* module,
    CheckedModuleState* state,
    const SlangRemastered::DeclBinding* paramBinding,
    const SlangRemastered::Value* param,
    Stage stage,
    DiagnosticSink* sink,
    EntryPointParamDescription& outParam)
{
    const SourceLoc loc = getLocOfName(paramBinding);
    outParam.binding = paramBinding;

    // Lowering gives the IR function of an entry point a parameter of another mode than
    // `in` as an address, which the back end does not take from the function of an
    // entry point of this front end yet.
    //
    const SlangRemastered::PassingMode passingMode =
        SlangRemastered::getPassingModeOfFuncTypeParam(param);
    if (passingMode != SlangRemastered::PassingMode::In)
    {
        diagnoseNotSupportedYet(
            sink,
            "a parameter of an entry point with another passing mode than 'in'",
            loc);
        return false;
    }

    const SlangRemastered::Value* typeOfParam = SlangRemastered::getTypeOfFuncTypeParam(param);
    const char* unsupportedPart = nullptr;
    outParam.type = tryGetASTTypeOfType(module, state, typeOfParam, unsupportedPart);
    if (!outParam.type)
    {
        diagnoseUnsupportedPartOfType(sink, unsupportedPart, "a parameter of an entry point", loc);
        return false;
    }

    // The name of the system value is empty for an attribute whose arguments
    // `readSystemValueAttribute()` could not read. That function has reported the
    // attribute, so we report nothing more about the parameter.
    //
    outParam.systemValueAttribute = SlangRemastered::readSystemValueAttribute(paramBinding, sink);
    const bool hasSystemValue = outParam.systemValueAttribute.hasAttribute;
    if (hasSystemValue && outParam.systemValueAttribute.name.getLength() == 0)
        return false;

    // A parameter of an entry point is a uniform parameter, or a varying input of the
    // stage. A varying input is a system value, or an input that the program defines,
    // which the program layer lays out by its type alone. A uniform parameter stands
    // for no system value.
    //
    outParam.isUniform = SlangRemastered::hasUniformRate(paramBinding);
    if (outParam.isUniform && hasSystemValue)
    {
        diagnoseNotSupportedYet(
            sink,
            "a parameter of an entry point that has both the rate 'Uniform' and a "
            "'SystemValue' attribute",
            loc);
        return false;
    }
    if (outParam.isUniform)
        return true;

    // Neither a buffer nor a parameter group is a value that a stage takes as a varying
    // input, and the remastered language states no rule that makes a uniform parameter
    // of a parameter whose type holds one.
    //
    if (doesTypeHoldBufferOrParameterGroup(state->compileScope, typeOfParam))
    {
        diagnoseNotSupportedYet(
            sink,
            "a parameter of an entry point whose type holds a buffer or a parameter "
            "group, without the rate 'Uniform'",
            loc);
        return false;
    }

    // The compute stage has no varying input that a program defines, so a parameter of
    // a compute entry point that is no uniform parameter has to stand for a system
    // value. The legacy language takes any other parameter as a uniform parameter, and
    // the remastered language does not state such a rule.
    //
    if (stage == Stage::Compute && !hasSystemValue)
    {
        diagnoseNotSupportedYet(
            sink,
            "a parameter of a compute entry point that has neither the rate 'Uniform' "
            "nor a 'SystemValue' attribute",
            loc);
        return false;
    }
    return true;
}

/// Find what the shim needs in order to declare each parameter of the entry point of
/// `binding` in the AST, and report to `sink` each parameter that the shim cannot
/// describe.
///
/// `stage` must be the stage of the entry point. Returns true when the shim can
/// describe every parameter, and `outParams` then holds the description of each
/// parameter, in the order of the parameters. For a false result, `outParams` holds the
/// descriptions of some of the parameters, which a caller has no use for. The shim
/// cannot describe a parameter in these cases:
///
/// - The parameter has another passing mode than `in`.
/// - The shim cannot describe the type of the parameter, as `tryGetASTTypeOfType()`
///   decides.
/// - `readSystemValueAttribute()` could not read the attribute `[SystemValue(...)]` of
///   the parameter, which it has reported itself.
/// - The parameter has both the rate modifier `@Uniform` and the attribute
///   `[SystemValue(...)]`.
/// - The parameter has no rate modifier `@Uniform`, and its type holds a buffer or a
///   parameter group.
/// - The parameter is a parameter of a compute entry point, and has neither the rate
///   modifier `@Uniform` nor the attribute `[SystemValue(...)]`.
///
/// The function reports the first of these cases that holds for a parameter. Describing
/// the type of a parameter adds struct declarations to the module declaration of
/// `module`, as `tryGetASTTypeOfType()` says, and those stay when the result is false.
///
static bool tryDescribeEntryPointParams(
    Module* module,
    CheckedModuleState* state,
    const SlangRemastered::DeclBinding* binding,
    Stage stage,
    DiagnosticSink* sink,
    List<EntryPointParamDescription>& outParams)
{
    const SlangRemastered::Value* funcType =
        getFact(state->compileScope, SlangRemastered::Analysis::Signature, binding).value;
    const ConstArrayView<const SlangRemastered::Value*> params =
        SlangRemastered::getDeclaredParamsOfFuncType(funcType, binding);
    const ConstArrayView<const SlangRemastered::DeclBinding*> paramBindings =
        SlangRemastered::getLeafContent(binding)->parameterScope->bindings;
    SLANG_ASSERT(params.getCount() == paramBindings.getCount());

    bool canDescribeEveryParam = true;
    for (Index i = 0; i < params.getCount(); i++)
    {
        EntryPointParamDescription param;
        const bool canDescribeParam = tryDescribeEntryPointParam(
            module,
            state,
            paramBindings[i],
            params[i],
            stage,
            sink,
            param);
        if (!canDescribeParam)
        {
            canDescribeEveryParam = false;
            continue;
        }
        outParams.add(param);
    }
    return canDescribeEveryParam;
}

/// Find what the shim needs in order to declare the entry point of `binding` in the
/// AST, and report the entry point to `sink` when the shim cannot describe it.
///
/// `stageAttributes` must be the stage attributes of the entry point, as
/// `readStageAttributes()` read them. Returns true when the shim can describe the entry
/// point, and then sets `outStage` to the stage that the entry point states, and adds
/// to `outParams` the description of each parameter, in the order of the parameters.
/// For a false result, a caller has no use for either. The shim cannot describe an
/// entry point in these cases:
///
/// - The entry point has no attribute `[shader(...)]`.
/// - `readStageAttributes()` could not read the attribute, which it has reported itself.
/// - The attribute names no stage of the language.
/// - The stage is the geometry stage or the mesh stage.
/// - The entry point has generic parameters.
/// - The shim cannot describe a parameter of the entry point, as
///   `tryDescribeEntryPointParams()` decides.
///
/// Describing the parameters adds struct declarations to the module declaration of
/// `module`, as `tryDescribeEntryPointParams()` says.
///
static bool tryDescribeEntryPoint(
    Module* module,
    CheckedModuleState* state,
    const SlangRemastered::DeclBinding* binding,
    const SlangRemastered::StageAttributes& stageAttributes,
    DiagnosticSink* sink,
    Stage& outStage,
    List<EntryPointParamDescription>& outParams)
{
    const SourceLoc loc = getLocOfName(binding);

    // The program layer takes the stage of an entry point from an attribute of the
    // declaration of the entry point, or from the request that names the entry point.
    // The shim gives it the stage in the first way only, so it needs the entry point to
    // state a stage with the attribute `[shader(...)]`.
    //
    if (!stageAttributes.hasShaderAttribute)
    {
        diagnoseNotSupportedYet(sink, "an entry point without a 'shader' attribute", loc);
        return false;
    }

    // The stage name is empty for an attribute whose arguments `readStageAttributes()`
    // could not read. That function has reported the attribute, so we report nothing
    // more about the entry point.
    //
    if (stageAttributes.stageName.getLength() == 0)
        return false;

    const Stage stage = findStageByName(String(stageAttributes.stageName));
    if (stage == Stage::Unknown)
    {
        sink->diagnose(Diagnostics::UnknownStageName{
            .stageName = stageAttributes.stageName,
            .location = stageAttributes.rangeOfShaderAttribute.begin});
        return false;
    }

    // An entry point of the geometry stage must have an output stream parameter and the
    // attribute `[maxvertexcount(...)]`, and an entry point of the mesh stage must have
    // output parameters and the attribute `[outputtopology(...)]`. The shim describes
    // no output parameter and neither attribute, so it can describe no valid entry
    // point of either stage.
    //
    if (stage == Stage::Geometry || stage == Stage::Mesh)
    {
        diagnoseNotSupportedYet(
            sink,
            "an entry point of the 'geometry' stage or of the 'mesh' stage",
            stageAttributes.rangeOfShaderAttribute.begin);
        return false;
    }

    // A program can run an entry point with generic parameters only once it has
    // arguments for them. The program layer takes such arguments for the generic
    // parameters that the AST declares, and the shim cannot describe a generic parameter
    // of the remastered front end in the AST yet.
    //
    if (hasGenericParameters(binding))
    {
        diagnoseNotSupportedYet(sink, "an entry point with generic parameters", loc);
        return false;
    }

    if (!tryDescribeEntryPointParams(module, state, binding, stage, sink, outParams))
        return false;

    outStage = stage;
    return true;
}

/// Add to `funcDecl`, the function declaration that describes an entry point, a
/// parameter declaration that describes the parameter `param` of the entry point.
///
static void addDeclOfEntryPointParam(
    ASTBuilder* astBuilder,
    FuncDecl* funcDecl,
    const EntryPointParamDescription& param)
{
    const SourceLoc loc = getLocOfName(param.binding);
    auto namePool = astBuilder->getNamePool();

    auto paramDecl = astBuilder->create<ParamDecl>();
    paramDecl->nameAndLoc = NameLoc(namePool->getName(String(param.binding->name)), loc);
    paramDecl->loc = loc;
    paramDecl->type.type = param.type;

    // The program layer takes a parameter with the modifier `uniform` of the legacy
    // language as a uniform parameter, and every other parameter as a varying one.
    //
    Modifier** linkToNextModifier = &paramDecl->modifiers.first;
    if (param.isUniform)
    {
        auto uniformModifier = astBuilder->create<HLSLUniformModifier>();
        uniformModifier->loc = loc;
        *linkToNextModifier = uniformModifier;
        linkToNextModifier = &uniformModifier->next;
    }

    // The program layer reads the system value that a parameter stands for from a
    // semantic of the legacy language, whose name is `SV_`, then the name of the system
    // value, and then the index when the attribute states one. A semantic holds its
    // name as a token, which we make at the location of the attribute.
    //
    const SlangRemastered::SystemValueAttribute& systemValueAttribute = param.systemValueAttribute;
    if (systemValueAttribute.hasAttribute)
    {
        StringBuilder semanticName;
        semanticName << "SV_" << systemValueAttribute.name;
        if (systemValueAttribute.hasIndex)
            semanticName << systemValueAttribute.index;

        const SourceLoc locOfAttribute = systemValueAttribute.rangeOfAttribute.begin;
        auto semantic = astBuilder->create<HLSLSimpleSemantic>();
        semantic->loc = locOfAttribute;
        semantic->name = astBuilder->getTokenPool()->createToken(
            TokenType::Identifier,
            namePool->getName(semanticName.getUnownedSlice()),
            locOfAttribute);
        *linkToNextModifier = semantic;
    }

    markDeclAsChecked(paramDecl);
    funcDecl->addMember(paramDecl);
}

/// Add to the module declaration of `module` a function declaration that describes the
/// entry point of `binding` to the program layer, and record the entry point with that
/// declaration in `state`.
///
/// `stageAttributes` must be the stage attributes of the entry point, `stage` the stage
/// that they state, and `params` what the shim found out about the parameters of the
/// entry point, in their order, as `tryDescribeEntryPoint()` gave the two.
///
static void addDeclOfEntryPoint(
    Module* module,
    CheckedModuleState* state,
    const SlangRemastered::DeclBinding* binding,
    const SlangRemastered::StageAttributes& stageAttributes,
    Stage stage,
    const List<EntryPointParamDescription>& params)
{
    auto astBuilder = module->getASTBuilder();
    const SourceLoc loc = getLocOfName(binding);

    auto funcDecl = astBuilder->create<FuncDecl>();
    funcDecl->nameAndLoc = NameLoc(astBuilder->getNamePool()->getName(String(binding->name)), loc);
    funcDecl->loc = loc;
    funcDecl->returnType.type = astBuilder->getVoidType();
    for (const EntryPointParamDescription& param : params)
        addDeclOfEntryPointParam(astBuilder, funcDecl, param);

    // The program layer reads the stage of an entry point from this attribute, as a set
    // of capabilities that holds the capability of the stage.
    //
    auto entryPointAttribute = astBuilder->create<EntryPointAttribute>();
    entryPointAttribute->loc = stageAttributes.rangeOfShaderAttribute.begin;
    entryPointAttribute->capabilitySet = Profile(stage).getCapabilityName().freeze(astBuilder);
    funcDecl->modifiers.first = entryPointAttribute;

    // The program layer reads the size of a thread group from this attribute, when it
    // describes the entry point to a user. It reports a size of one thread for an entry
    // point without the attribute.
    //
    if (stageAttributes.hasThreadGroupSize)
    {
        auto numThreadsAttribute = astBuilder->create<NumThreadsAttribute>();
        numThreadsAttribute->loc = loc;
        for (Index axis = 0; axis < SlangRemastered::kThreadGroupAxisCount; axis++)
        {
            numThreadsAttribute->extents[axis] = astBuilder->getIntVal(
                astBuilder->getIntType(),
                stageAttributes.threadGroupSize[axis]);
        }
        entryPointAttribute->next = numThreadsAttribute;
    }

    // The remastered front end infers no capability requirements, and the program layer
    // expects a set, so the function requires the empty set.
    //
    funcDecl->inferredCapabilityRequirements = CapabilitySet().freeze(astBuilder);

    markDeclAsChecked(funcDecl);
    module->getModuleDecl()->addMember(funcDecl);

    CheckedEntryPoint checkedEntryPoint;
    checkedEntryPoint.binding = binding;
    checkedEntryPoint.funcDecl = funcDecl;
    checkedEntryPoint.stageAttributes = stageAttributes;
    state->entryPoints.add(checkedEntryPoint);
}

//
// ## Checking and Lowering
//
// The common objects compile a translation unit in two steps, and the remastered front
// end has a function for each:
//
// - `checkTranslationUnit()` runs `SlangRemastered::checkModule()`, which lexes, parses
//   and checks the source files of the translation unit, and then describes the module
//   to the program layer.
// - `generateIRForTranslationUnit()` runs `SlangRemastered::lowerModule()` on the
//   checked module, and then the per-module IR pipeline, which every front end runs.
//
// The module keeps what the check produced for as long as the module exists, as the
// state that a `Module` holds for its front end.
//

void checkTranslationUnit(TranslationUnitRequest* translationUnit, LoadedModuleDictionary&)
{
    //
    // The remastered front end reports each `import` declaration as not supported, so a
    // module needs none of the modules that the session has loaded, and we ignore the
    // dictionary of them.
    //

    auto compileRequest = translationUnit->compileRequest;
    auto sink = compileRequest->getSink();
    auto module = translationUnit->getModule();
    SLANG_AST_BUILDER_RAII(compileRequest->getLinkage()->getASTBuilder());

    RefPtr<CheckedModuleState> state = new CheckedModuleState();
    module->setFrontEndState(state);

    // The per-module IR pipeline takes the language version of the module, and judges
    // the code by the rules of that version. The remastered language follows every
    // version of the legacy language, so we have the pipeline apply its newest rules. The
    // version that an option of the request states is a version of the legacy language,
    // and does not apply to a module of this front end.
    //
    module->getModuleDecl()->languageVersion = SLANG_LANGUAGE_VERSION_NEXT;

    // Each source file of the translation unit is a source unit of the module.
    //
    auto sourceManager = translationUnit->getSourceManager();
    List<SlangRemastered::SourceUnit> sourceUnits;
    for (SourceFile* sourceFile : translationUnit->getSourceFiles())
    {
        SourceView* sourceView = sourceManager->createSourceView(sourceFile, nullptr, SourceLoc());

        // A literate source file is a document with code blocks in it, and the shim
        // cannot tell the front end where those blocks are yet. We report such a file
        // here, at its start, because the front end would read the prose of the document
        // as code.
        //
        if (hasLiterateFileExtension(sourceFile->getPathInfo().foundPath))
        {
            diagnoseNotSupportedYet(sink, "a literate source file", sourceView->getRange().begin);
            return;
        }
        sourceUnits.add(SlangRemastered::makePlainSourceUnit(sourceView));
    }

    // A translation unit without a source file has nothing to check, and `checkModule()`
    // requires at least one source unit. The module of such a translation unit has no
    // entry point.
    //
    if (sourceUnits.getCount() == 0)
    {
        state->hasEveryEntryPoint = true;
        return;
    }

    const Index errorCountBeforeCheck = sink->getErrorCount();
    state->checkedModule = SlangRemastered::checkModule(
        state->compileScope,
        makeConstArrayView(sourceUnits.getBuffer(), sourceUnits.getCount()),
        sink);

    // The facts about a module that has an error are incomplete, so we describe to the
    // program layer only a module that checked without one. We count the errors of this
    // check alone, because the sink also holds the errors of the translation units that
    // the request checked before this one.
    //
    if (sink->getErrorCount() != errorCountBeforeCheck)
        return;

    // We describe the program parameters of the module, and then its entry points. The
    // shim reports each of them that it cannot describe, and goes on with the next one.
    //
    const SlangRemastered::Scope* memberScope = state->checkedModule.binding->content->memberScope;
    for (const SlangRemastered::DeclBinding* binding : memberScope->bindings)
    {
        auto contentClass = SlangRemastered::getLeafContent(binding)->contentClass;
        if (contentClass != SlangRemastered::DeclContentClass::ProgramParam)
            continue;
        addDeclOfProgramParamOrDiagnose(module, state, binding, sink);
    }

    state->hasEveryEntryPoint = true;
    for (const SlangRemastered::DeclBinding* binding : memberScope->bindings)
    {
        auto contentClass = SlangRemastered::getLeafContent(binding)->contentClass;
        if (contentClass != SlangRemastered::DeclContentClass::EntryPoint)
            continue;

        const SlangRemastered::StageAttributes stageAttributes =
            SlangRemastered::readStageAttributes(binding, sink);
        Stage stage = Stage::Unknown;
        List<EntryPointParamDescription> params;
        const bool canDescribeEntryPoint =
            tryDescribeEntryPoint(module, state, binding, stageAttributes, sink, stage, params);
        if (!canDescribeEntryPoint)
        {
            state->hasEveryEntryPoint = false;
            continue;
        }
        addDeclOfEntryPoint(module, state, binding, stageAttributes, stage, params);
    }

    // The program layer requires that a module has collected its shader parameters
    // before it uses the module. For a module that the shim has described, those are
    // the variable declarations that the shim added for the program parameters.
    //
    module->_collectShaderParams(sink);
}

RefPtr<IRModule> generateIRForTranslationUnit(
    ASTBuilder* astBuilder,
    TranslationUnitRequest* translationUnit)
{
    SLANG_AST_BUILDER_RAII(astBuilder);

    auto compileRequest = translationUnit->compileRequest;
    auto sink = compileRequest->getSink();
    auto module = translationUnit->getModule();

    // The common objects generate IR only for a translation unit that they have had
    // checked, so the module has the state that `checkTranslationUnit()` gave it.
    //
    auto state = findCheckedModuleState(module);
    SLANG_ASSERT(state);

    RefPtr<IRModule> irModule = IRModule::create(translationUnit->getSession());
    irModule->setName(translationUnit->getModuleDecl()->getName());

    // A translation unit without a source file has no checked module to lower, and its
    // IR module is empty. IR linking looks up the instructions of every module by their
    // mangled names, so the empty module needs its map from those names as well.
    //
    if (!state->checkedModule.binding)
    {
        irModule->buildMangledNameToGlobalInstMap();
        return irModule;
    }

    // The back end reports the name of the first source file, without its extension, as
    // the name of the module of an entry point. A module that was checked has at least
    // one source file.
    //
    SLANG_ASSERT(translationUnit->getSourceFiles().getCount() != 0);
    SourceFile* firstSourceFile = translationUnit->getSourceFiles()[0];
    const String moduleName =
        Path::getFileNameWithoutExt(firstSourceFile->getPathInfo().getMostUniqueIdentity());

    // We have lowering decorate the IR function of each entry point of the translation
    // unit. Those are the entry points that the compile request names or, for a request
    // that names none, all the entry points that have a declaration in the AST. Lowering
    // exports no other entry point of the module, so IR linking finds no other.
    //
    List<SlangRemastered::EntryPointDecorations> decorationsOfEntryPoints;
    List<const CheckedEntryPoint*> decoratedEntryPoints;
    for (EntryPoint* entryPoint : translationUnit->getEntryPoints())
    {
        // Every entry point of the translation unit has a declaration that the shim
        // added, because the search for an entry point looks at no other declaration.
        //
        const CheckedEntryPoint* checkedEntryPoint =
            findCheckedEntryPoint(state, entryPoint->getFuncDecl());
        SLANG_ASSERT(checkedEntryPoint);

        // A request can name one entry point twice, and lowering takes one record for
        // each entry point.
        //
        if (decoratedEntryPoints.contains(checkedEntryPoint))
            continue;
        decoratedEntryPoints.add(checkedEntryPoint);

        const SlangRemastered::StageAttributes& stageAttributes =
            checkedEntryPoint->stageAttributes;
        SlangRemastered::EntryPointDecorations decorations;
        decorations.binding = checkedEntryPoint->binding;
        decorations.exportedName =
            getMangledName(astBuilder, makeDeclRef(checkedEntryPoint->funcDecl));
        decorations.profile = entryPoint->getProfile();
        decorations.name = entryPoint->getName()->text;
        decorations.moduleName = moduleName;
        decorations.hasThreadGroupSize = stageAttributes.hasThreadGroupSize;
        for (Index axis = 0; axis < SlangRemastered::kThreadGroupAxisCount; axis++)
            decorations.threadGroupSize[axis] = stageAttributes.threadGroupSize[axis];
        decorationsOfEntryPoints.add(decorations);
    }

    // We have lowering export the IR global parameter of each program parameter, and
    // the IR key of each field that the shim described, under the mangled name of the
    // variable declaration that stands for it in the AST. The IR module of the layout
    // imports that name for the instruction that carries the layout of the declaration,
    // so IR linking gives the layout to the instruction that lowering made.
    //
    List<SlangRemastered::ExportOfDeclaration> exportsOfDeclarations;
    for (const CheckedProgramParamOrField& checked : state->programParamsAndFields)
    {
        SlangRemastered::ExportOfDeclaration exportOfDeclaration;
        exportOfDeclaration.binding = checked.binding;
        exportOfDeclaration.exportedName = getMangledName(astBuilder, makeDeclRef(checked.varDecl));
        exportsOfDeclarations.add(exportOfDeclaration);
    }

    const Index errorCountBeforeLowering = sink->getErrorCount();
    SlangRemastered::lowerModule(
        state->compileScope,
        state->checkedModule,
        makeConstArrayView(
            decorationsOfEntryPoints.getBuffer(),
            decorationsOfEntryPoints.getCount()),
        makeConstArrayView(exportsOfDeclarations.getBuffer(), exportsOfDeclarations.getCount()),
        irModule,
        sink);

    // The IR of a module that lowering reported an error for is incomplete, and the
    // per-module IR pipeline requires complete IR. The request fails with that error,
    // and nothing links the module that we return.
    //
    if (sink->getErrorCount() != errorCountBeforeLowering)
        return irModule;

    validateIRModuleIfEnabled(compileRequest, irModule);

    // The pipeline leaves two steps to the front end that lowered a module, and the
    // remastered front end has no work for either yet, so we pass the steps that do
    // nothing.
    //
    ModuleIRPipelineFrontEndSteps frontEndSteps;
    runModuleIRPipelineForTranslationUnit(translationUnit, irModule, frontEndSteps);
    return irModule;
}

//
// ## Finding and Validating Entry Points
//

RefPtr<EntryPoint> findAndValidateEntryPoint(FrontEndEntryPointRequest* entryPointReq)
{
    auto compileRequest = entryPointReq->getCompileRequest();
    auto translationUnit = entryPointReq->getTranslationUnit();
    auto linkage = compileRequest->getLinkage();
    auto sink = compileRequest->getSink();
    Name* name = entryPointReq->getName();
    const SourceLoc locOfModule = translationUnit->getModuleDecl()->loc;

    // A user of the API can ask for an entry point of any module, and a module that
    // the library loaded from its serialized form has no state of this front end. The
    // shim finds an entry point only among the declarations that it added to a module.
    // Such a module has no source code that a report could point at.
    //
    auto state = findCheckedModuleState(translationUnit->getModule());
    if (!state)
    {
        diagnoseNotSupportedYetWithoutLocation(
            sink,
            "finding an entry point in a module that was not compiled from source code");
        return nullptr;
    }

    // An entry point is a declaration of module scope, and the language has no
    // overloaded entry points, so the name finds at most one.
    //
    FuncDecl* funcDecl = nullptr;
    for (const CheckedEntryPoint& checkedEntryPoint : state->entryPoints)
    {
        if (checkedEntryPoint.funcDecl->getName() == name)
            funcDecl = checkedEntryPoint.funcDecl;
    }
    if (!funcDecl)
    {
        // When the shim has not described every entry point of the module, an error
        // that has been reported says why, and the entry point that the request names
        // may be one of those that are missing. We can say that the module has no entry
        // point of the name only when we know all of its entry points.
        //
        if (state->hasEveryEntryPoint)
        {
            sink->diagnose(Diagnostics::EntryPointFunctionNotFound{
                .name = name->text,
                .location = locOfModule});
        }
        return nullptr;
    }

    // The request can name a stage as well as the entry point. When it names none, the
    // call below gives the profile the stage that the attribute of the entry point
    // states. When it names another stage than the attribute does, the call warns, and
    // the stage of the request stands.
    //
    const Index errorCountBeforeValidation = sink->getErrorCount();
    Profile profile = entryPointReq->getProfile();
    resolveStageOfProfileWithEntryPoint(
        profile,
        linkage->m_optionSet,
        linkage->targets,
        funcDecl,
        sink);

    RefPtr<EntryPoint> entryPoint = EntryPoint::create(linkage, makeDeclRef(funcDecl), profile);
    validateEntryPoint(entryPoint, sink);

    // An entry point that is not valid is no entry point of the module. An option can
    // make an error of the warning above.
    //
    if (sink->getErrorCount() != errorCountBeforeValidation)
        return nullptr;
    return entryPoint;
}

void validateEntryPoint(EntryPoint* entryPoint, DiagnosticSink*)
{
    //
    // The shim validates less than the declaration of this function promises. An entry
    // point has a declaration only when `tryDescribeEntryPoint()` found that the shim
    // can describe it, which rules out the stages whose entry points the shim cannot
    // declare in a valid form. The shim does not judge what else a stage requires of an
    // entry point. In particular, it does not judge whether the stage has the system
    // value that a parameter names, because the remastered front end declares no system
    // values that it could look the name up among. The back end reports a system value
    // that it does not know when it generates code for a target, and that report has no
    // location in the source code.
    //
    SLANG_ASSERT(entryPoint->getStage() != Stage::Unknown);
    SLANG_UNUSED(entryPoint);
}

//
// ## Assembling the Program of a Compile Request
//

RefPtr<ComponentType> createSpecializedGlobalComponentType(EndToEndCompileRequest* endToEndReq)
{
    auto unspecializedProgram = endToEndReq->getUnspecializedGlobalComponentType();

    // A specialization argument is a piece of source code that names a type, and a module
    // of the remastered front end has no specialization parameter that could take one.
    //
    if (endToEndReq->m_globalSpecializationArgStrings.getCount() != 0)
    {
        diagnoseNotSupportedYetWithoutLocation(
            endToEndReq->getSink(),
            "a specialization argument for a global parameter");
        return nullptr;
    }

    // A request that names no entry point compiles every entry point that the front end
    // found. The request holds what a user says about each entry point in a list with
    // one element for each, and we give that list a default element for each entry point
    // that was found.
    //
    if (endToEndReq->m_entryPoints.getCount() == 0)
        endToEndReq->m_entryPoints.setCount(unspecializedProgram->getEntryPointCount());

    return unspecializedProgram;
}

/// Does the request `endToEndReq` state a specialization argument for the entry point at
/// `entryPointIndex` of its program?
///
static bool hasSpecializationArgsForEntryPoint(
    EndToEndCompileRequest* endToEndReq,
    Index entryPointIndex)
{
    // The request holds what a user said about each entry point that the user named, in
    // the order of the entry points of the program. The program can have further entry
    // points, which the front end found and about which the user said nothing.
    //
    if (entryPointIndex >= endToEndReq->m_entryPoints.getCount())
        return false;
    return endToEndReq->m_entryPoints[entryPointIndex].specializationArgStrings.getCount() != 0;
}

RefPtr<ComponentType> createSpecializedGlobalAndEntryPointsComponentType(
    EndToEndCompileRequest* endToEndReq,
    List<RefPtr<ComponentType>>& outSpecializedEntryPoints)
{
    auto sink = endToEndReq->getSink();
    auto unspecializedProgram = endToEndReq->getUnspecializedGlobalAndEntryPointsComponentType();

    List<RefPtr<ComponentType>> allComponentTypes;
    allComponentTypes.add(endToEndReq->getSpecializedGlobalComponentType());

    // No entry point of the remastered front end has a specialization parameter, so
    // each entry point of the program is its own specialization, and no entry point can
    // take a specialization argument.
    //
    const Index errorCountBefore = sink->getErrorCount();
    const Index entryPointCount = unspecializedProgram->getEntryPointCount();
    for (Index i = 0; i < entryPointCount; i++)
    {
        if (hasSpecializationArgsForEntryPoint(endToEndReq, i))
        {
            diagnoseNotSupportedYetWithoutLocation(
                sink,
                "a specialization argument for an entry point");
            continue;
        }
        RefPtr<ComponentType> entryPointComponentType = unspecializedProgram->getEntryPoint(i);
        allComponentTypes.add(entryPointComponentType);
        outSpecializedEntryPoints.add(entryPointComponentType);
    }
    if (sink->getErrorCount() != errorCountBefore)
        return nullptr;

    return CompositeComponentType::create(endToEndReq->getLinkage(), allComponentTypes);
}

//
// ## Lowering the Layout of a Program
//
// The back end reads the layout of a program from IR: the linker merges into the program
// a module in which the module instruction carries the layout of the global scope, and
// in which a declaration of each entry point, imported by its mangled name, carries the
// layout of the entry point. `lowerProgramLayoutToIR()` of the common objects builds
// that IR, and asks the front end for the instructions that stand for the declarations
// that the layout names.
//

namespace
{

/// The remastered front end's part in lowering the layout of a program to IR.
///
/// The layout names the declarations that the shim added to the AST. For such a
/// declaration, this class gives an instruction that imports the mangled name of the
/// declaration. Lowering exported, under that name, the instruction that it made for
/// the program parameter, the field or the entry point that the declaration stands for.
/// The linker keeps the exported instruction, and gives it the decorations of the one
/// that imports its name. The instruction that this class gives therefore only carries
/// the layout to the other one, and its own type says nothing.
///
/// The class gives one instruction for each declaration, also when the lowering asks
/// for a declaration more than once.
///
class ShimLayoutLoweringFrontEnd final : public LayoutLoweringFrontEnd
{
public:
    ShimLayoutLoweringFrontEnd(IRBuilder* builder, ASTBuilder* astBuilder)
        : m_builder(builder), m_astBuilder(astBuilder)
    {
    }

    IRInst* getInstOfGlobalShaderParam(Decl* varDecl) override
    {
        if (IRInst** found = m_instsOfDecls.tryGetValue(varDecl))
            return *found;

        // The linker takes the type of a global parameter from the instruction that it
        // keeps, so the type of this one says nothing, and we give it `void`.
        //
        IRInst* globalParam = m_builder->createGlobalParam(m_builder->getVoidType());
        addImportOfMangledName(globalParam, varDecl);
        return globalParam;
    }

    IRInst* getKeyOfField(Decl* fieldDecl) override
    {
        if (IRInst** found = m_instsOfDecls.tryGetValue(fieldDecl))
            return *found;
        IRInst* key = m_builder->createStructKey();
        addImportOfMangledName(key, fieldDecl);
        return key;
    }

    IRInst* getKeyOfFieldWithoutDecl(Type*, Index) override
    {
        // The shim describes a field of a type only by a declaration of the AST, so a
        // layout of a program of this front end names every field by its declaration.
        //
        SLANG_UNEXPECTED("a layout of the remastered front end with a field without a declaration");
    }

    IRInst* getFuncOfEntryPoint(DeclRef<FuncDecl> funcDeclRef) override
    {
        FuncDecl* funcDecl = funcDeclRef.getDecl();
        if (IRInst** found = m_instsOfDecls.tryGetValue(funcDecl))
            return *found;

        // The linker takes the type of the function from the instruction that it keeps,
        // so we give this one the type of a function without parameters and without a
        // result.
        //
        IRFunc* irFunc = m_builder->createFunc();
        m_builder->setDataType(
            irFunc,
            m_builder->getFuncType(0, nullptr, m_builder->getVoidType()));
        addImportOfMangledName(irFunc, funcDecl);
        return irFunc;
    }

private:
    /// Make `inst` a declaration that imports the mangled name of `decl`, and record it
    /// as the instruction that stands for `decl`.
    ///
    void addImportOfMangledName(IRInst* inst, Decl* decl)
    {
        m_builder->addImportDecoration(
            inst,
            getMangledName(m_astBuilder, makeDeclRef(decl)).getUnownedSlice());
        m_instsOfDecls.add(decl, inst);
    }

    /// The builder of the IR module of the layout.
    ///
    IRBuilder* m_builder;

    /// The AST builder of the linkage of the program.
    ///
    ASTBuilder* m_astBuilder;

    /// The instruction that stands for each global shader parameter, for each field and
    /// for each entry point that the lowering has asked for.
    ///
    Dictionary<Decl*, IRInst*> m_instsOfDecls;
};

} // namespace

RefPtr<IRModule> TargetProgram::createIRModuleForLayout(DiagnosticSink* sink)
{
    auto programLayout = m_layout;
    SLANG_ASSERT(programLayout);

    auto linkage = getProgram()->getLinkage();
    auto astBuilder = linkage->getASTBuilder();
    SLANG_AST_BUILDER_RAII(astBuilder);

    RefPtr<IRModule> irModule = IRModule::create(linkage->getSessionImpl());
    IRBuilder builder(irModule);
    builder.setInsertInto(irModule);

    // The lowering gives no layout to an entry point that has no declaration in the
    // AST, which an entry point of a module that the library loaded from its serialized
    // form is. The shim describes no such module, so a program with such an entry point
    // ends here in an internal error, and gets no IR module that lacks a layout.
    //
    for (auto entryPointLayout : programLayout->entryPoints)
        SLANG_RELEASE_ASSERT(entryPointLayout->entryPoint);

    ShimLayoutLoweringFrontEnd frontEnd(&builder, astBuilder);
    lowerProgramLayoutToIR(programLayout, &builder, frontEnd, sink);

    irModule->buildMangledNameToGlobalInstMap();
    return irModule;
}

} // namespace Slang
