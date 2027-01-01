// slang-remastered-shim-compile.cpp

//
// # Compiling a Module with the Remastered Front End
//
// This file defines the functions through which the compiler's common objects have the
// front end of this library compile the source code of a translation unit, and find the
// entry points of the module that results. `source/slang/slang-front-end.h` and the
// headers of the legacy front end declare those functions, and `shim.md` says why the
// shim defines them.
//
// The common objects compile a translation unit in two steps, and the remastered front
// end has a function for each:
//
// - `checkTranslationUnit()` runs `SlangRemastered::checkModule()`, which lexes, parses
//   and checks the source files of the translation unit.
// - `generateIRForTranslationUnit()` runs `SlangRemastered::lowerModule()` on the checked
//   module, and then the per-module IR pipeline, which every front end runs.
//
// Between the two steps, and for as long as the module exists, the module keeps what the
// check produced, as the state that a `Module` holds for its front end.
//
// ## What the Program Layer Sees of a Module
//
// The part of the common objects that assembles a program from modules, lays out its
// parameters and describes it to a user reads the declarations of a module from the
// compiler's AST, which the remastered front end does not produce. The shim therefore
// adds to the module declaration a declaration of the AST for each declaration that the
// program layer has to see. For now those are the entry points of the module, each of
// which becomes a function declaration with no parameters and the result type `void`.
// An entry point that has parameters is reported as not supported.
//

#include "compiler-core/slang-name.h"
#include "core/slang-io.h"
#include "slang-remastered/front-end/checker/slang-remastered-module.h"
#include "slang-remastered/front-end/checker/slang-remastered-stage-attributes.h"
#include "slang-remastered/lowering/slang-remastered-lowering.h"
#include "slang/ir/slang-ir-insts.h"
#include "slang/ir/slang-ir-validate.h"
#include "slang/layout-and-binding/slang-type-layout.h"
#include "slang/lower-to-ir/slang-lower-to-ir.h"
#include "slang/semantic-checking/slang-check-impl.h"
#include "slang/slang-compiler.h"
#include "slang/slang-mangle.h"
#include "slang/slang-module-ir-pipeline.h"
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

/// What a module keeps of its check by the remastered front end.
///
struct CheckedModuleState : RefObject
{
    /// The compile scope of the check, which owns the syntax and the facts of the module.
    ///
    SlangRemastered::CompileScope compileScope;

    /// The checked module. Its binding is null when the check did not run, because the
    /// translation unit has no source file.
    ///
    SlangRemastered::CheckedModule checkedModule;

    /// The entry points of the module that have a declaration in the AST.
    ///
    List<CheckedEntryPoint> entryPoints;
};

} // namespace

/// Get what `module` keeps of its check by the remastered front end.
///
/// `module` must be a module that `checkTranslationUnit()` has checked.
///
static CheckedModuleState* getCheckedModuleState(Module* module)
{
    auto state = static_cast<CheckedModuleState*>(module->getFrontEndState());
    SLANG_ASSERT(state);
    return state;
}

/// Report that the compiler does not support `construct` yet, at `location`.
///
/// `construct` completes the sentence "the compiler does not support ... yet".
///
static void diagnoseNotSupportedYet(DiagnosticSink* sink, const char* construct, SourceLoc location)
{
    sink->diagnose(Diagnostics::NotSupportedYet{.construct = construct, .location = location});
}

/// Add to the module declaration of `module` a function declaration for the entry point
/// of `binding`, and record the pair in `state`.
///
/// Reports an entry point that the program layer cannot take yet, and adds no
/// declaration for it.
///
static void addDeclOfEntryPoint(
    Module* module,
    CheckedModuleState* state,
    const SlangRemastered::DeclBinding* binding,
    DiagnosticSink* sink)
{
    auto astBuilder = module->getASTBuilder();
    const SourceLoc loc =
        SlangRemastered::getRangeOfToken(*binding->tree, binding->nameToken).begin;

    // The language requires the attribute `[shader(...)]` on every entry point, because
    // it has no other way to state the stage. We also need the attribute to name a
    // stage that the compiler knows.
    //
    const SlangRemastered::StageAttributes stageAttributes =
        SlangRemastered::readStageAttributes(binding, sink);
    if (stageAttributes.stageName.getLength() == 0)
    {
        diagnoseNotSupportedYet(sink, "an entry point without a 'shader' attribute", loc);
        return;
    }
    const Stage stage = findStageByName(String(stageAttributes.stageName));
    if (stage == Stage::Unknown)
    {
        sink->diagnose(Diagnostics::UnknownStageName{
            .stageName = stageAttributes.stageName,
            .location = stageAttributes.rangeOfStageAttribute.begin});
        return;
    }

    // A parameter of an entry point is a varying input or output of its stage, or a
    // uniform parameter of the program, and the AST would have to describe its type for
    // the layout of the program. The shim cannot describe a type of the remastered
    // front end yet.
    //
    auto leafContent = SlangRemastered::getLeafContent(binding);
    if (leafContent->parameterScope->bindings.getCount() != 0)
    {
        diagnoseNotSupportedYet(sink, "an entry point with parameters", loc);
        return;
    }

    // An entry point with generic parameters would need arguments for them before a
    // program could run it, and the program layer has no way to supply them.
    //
    if (leafContent != binding->content)
    {
        diagnoseNotSupportedYet(sink, "an entry point with generic parameters", loc);
        return;
    }

    auto funcDecl = astBuilder->create<FuncDecl>();
    funcDecl->nameAndLoc = NameLoc(astBuilder->getNamePool()->getName(String(binding->name)), loc);
    funcDecl->loc = loc;
    funcDecl->returnType.type = astBuilder->getVoidType();

    // The program layer reads the stage of an entry point from this attribute, as a set
    // of capabilities that holds the capability of the stage.
    //
    auto entryPointAttribute = astBuilder->create<EntryPointAttribute>();
    entryPointAttribute->loc = stageAttributes.rangeOfStageAttribute.begin;
    entryPointAttribute->capabilitySet = Profile(stage).getCapabilityName().freeze(astBuilder);
    funcDecl->modifiers.first = entryPointAttribute;

    // The remastered front end infers no capability requirements, and the program layer
    // expects a set, so the function requires the empty set.
    //
    funcDecl->inferredCapabilityRequirements = CapabilitySet().freeze(astBuilder);

    // Nothing of the legacy front end checks the declaration: it describes a declaration
    // that the remastered front end has checked already.
    //
    funcDecl->setCheckState(DeclCheckState::CapabilityChecked);
    module->getModuleDecl()->addMember(funcDecl);

    CheckedEntryPoint entryPoint;
    entryPoint.binding = binding;
    entryPoint.funcDecl = funcDecl;
    entryPoint.stageAttributes = stageAttributes;
    state->entryPoints.add(entryPoint);
}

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

    // The remastered language is the version of the language that follows every version
    // of the legacy language, and the per-module IR pipeline judges the code by the rules
    // of the newest version that it knows.
    //
    module->getModuleDecl()->languageVersion = SLANG_LANGUAGE_VERSION_NEXT;

    // Each source file of the translation unit is a source unit of the module. A
    // translation unit without a source file has nothing to check, and `checkModule()`
    // requires at least one source unit.
    //
    auto sourceManager = translationUnit->getSourceManager();
    List<SlangRemastered::SourceUnit> sourceUnits;
    for (SourceFile* sourceFile : translationUnit->getSourceFiles())
    {
        SourceView* sourceView = sourceManager->createSourceView(sourceFile, nullptr, SourceLoc());
        sourceUnits.add(SlangRemastered::makePlainSourceUnit(sourceView));
    }
    if (sourceUnits.getCount() == 0)
        return;

    state->checkedModule = SlangRemastered::checkModule(
        state->compileScope,
        makeConstArrayView(sourceUnits.getBuffer(), sourceUnits.getCount()),
        sink);

    // The facts about a module that has an error are incomplete, so we describe to the
    // program layer only a module that checked without one.
    //
    if (sink->getErrorCount() != 0)
        return;

    const SlangRemastered::Scope* memberScope = state->checkedModule.binding->content->memberScope;
    for (const SlangRemastered::DeclBinding* binding : memberScope->bindings)
    {
        auto contentClass = SlangRemastered::getLeafContent(binding)->contentClass;
        if (contentClass != SlangRemastered::DeclContentClass::EntryPoint)
            continue;
        addDeclOfEntryPoint(module, state, binding, sink);
    }

    module->_collectShaderParams(sink);
}

RefPtr<IRModule> generateIRForTranslationUnit(
    ASTBuilder* astBuilder,
    TranslationUnitRequest* translationUnit)
{
    SLANG_AST_BUILDER_RAII(astBuilder);

    auto compileRequest = translationUnit->compileRequest;
    auto linkage = compileRequest->getLinkage();
    auto sink = compileRequest->getSink();
    auto module = translationUnit->getModule();
    auto state = getCheckedModuleState(module);

    RefPtr<IRModule> irModule = IRModule::create(translationUnit->getSession());
    irModule->setName(translationUnit->getModuleDecl()->getName());

    // A translation unit without a source file has no checked module to lower.
    //
    if (!state->checkedModule.binding)
    {
        irModule->buildMangledNameToGlobalInstMap();
        return irModule;
    }

    // A program finds the IR function of an entry point by the mangled name of the
    // declaration that stands for the entry point in the AST. We have lowering export
    // the function under that name, for each entry point that the program layer found.
    // The back end reports the name of the source file, without its extension, as the
    // name of the module of an entry point, as it does for the legacy front end.
    //
    String moduleName;
    if (translationUnit->getSourceFiles().getCount() != 0)
    {
        SourceFile* firstSourceFile = translationUnit->getSourceFiles()[0];
        moduleName =
            Path::getFileNameWithoutExt(firstSourceFile->getPathInfo().getMostUniqueIdentity());
    }
    List<SlangRemastered::EntryPointLinkage> entryPointLinkages;
    for (EntryPoint* entryPoint : translationUnit->getEntryPoints())
    {
        for (const CheckedEntryPoint& checkedEntryPoint : state->entryPoints)
        {
            if (checkedEntryPoint.funcDecl != entryPoint->getFuncDecl())
                continue;
            SlangRemastered::EntryPointLinkage entryPointLinkage;
            entryPointLinkage.binding = checkedEntryPoint.binding;
            entryPointLinkage.exportedName = entryPoint->getEntryPointMangledName(0);
            entryPointLinkage.profile = entryPoint->getProfile();
            entryPointLinkage.name = entryPoint->getName()->text;
            entryPointLinkage.moduleName = moduleName;
            entryPointLinkage.stageAttributes = checkedEntryPoint.stageAttributes;
            entryPointLinkages.add(entryPointLinkage);
        }
    }

    SlangRemastered::lowerModule(
        state->compileScope,
        state->checkedModule,
        makeConstArrayView(entryPointLinkages.getBuffer(), entryPointLinkages.getCount()),
        irModule,
        sink);

    // The IR of a module that lowering reported an error for is incomplete, and the
    // passes of the pipeline expect complete IR.
    //
    if (sink->getErrorCount() != 0)
        return irModule;

    validateIRModuleIfEnabled(compileRequest, irModule);

    // The remastered lowering has nothing to add to the pipeline: it emits no marker
    // that waits for the lowering of `defer`, and no debug information yet.
    //
    ModuleIRPipelineFrontEndSteps frontEndSteps;
    const bool didPipelineFinish = runModuleIRPipeline(
        irModule,
        linkage->m_optionSet,
        translationUnit->getModuleDecl()->languageVersion,
        frontEndSteps,
        sink);
    if (!didPipelineFinish)
        return irModule;

    validateIRModuleIfEnabled(compileRequest, irModule);

    if (compileRequest->optionSet.shouldDumpIR())
    {
        DiagnosticSinkWriter writer(sink);
        dumpIR(
            irModule,
            compileRequest->m_irDumpOptions,
            "LOWER-TO-IR",
            compileRequest->getSourceManager(),
            &writer);
    }

    irModule->buildMangledNameToGlobalInstMap();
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
    auto state = getCheckedModuleState(translationUnit->getModule());

    // An entry point is a declaration of module scope, and the language has no
    // overloaded entry points, so the name finds at most one.
    //
    Name* name = entryPointReq->getName();
    FuncDecl* funcDecl = nullptr;
    for (const CheckedEntryPoint& checkedEntryPoint : state->entryPoints)
    {
        if (checkedEntryPoint.funcDecl->getName() == name)
            funcDecl = checkedEntryPoint.funcDecl;
    }
    if (!funcDecl)
    {
        sink->diagnose(Diagnostics::EntryPointFunctionNotFound{
            .name = name->text,
            .location = translationUnit->getModuleDecl()->loc});
        return nullptr;
    }

    // The request can name a stage as well, which must then be the stage that the
    // attribute of the entry point states.
    //
    Profile profile = entryPointReq->getProfile();
    resolveStageOfProfileWithEntryPoint(
        profile,
        linkage->m_optionSet,
        linkage->targets,
        funcDecl,
        sink);

    RefPtr<EntryPoint> entryPoint = EntryPoint::create(linkage, makeDeclRef(funcDecl), profile);
    validateEntryPoint(entryPoint, sink);
    if (sink->getErrorCount() != 0)
        return nullptr;
    return entryPoint;
}

void validateEntryPoint(EntryPoint* entryPoint, DiagnosticSink*)
{
    //
    // The declaration of an entry point exists only because `checkTranslationUnit()`
    // found that the entry point can be part of a program: it names a known stage, and it
    // has no parameters whose types or system values could be wrong for that stage. So
    // nothing remains to validate, and nothing to report.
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
        diagnoseNotSupportedYet(
            endToEndReq->getSink(),
            "a specialization argument for a global parameter",
            SourceLoc());
        return nullptr;
    }

    // A request that names no entry point compiles every entry point that the front end
    // found, so we give the request one entry for each of them.
    //
    if (endToEndReq->m_entryPoints.getCount() == 0)
        endToEndReq->m_entryPoints.setCount(unspecializedProgram->getEntryPointCount());

    return unspecializedProgram;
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
    // each entry point of the program is its own specialization.
    //
    const Index entryPointCount = unspecializedProgram->getEntryPointCount();
    for (Index i = 0; i < entryPointCount; i++)
    {
        const bool hasSpecializationArgs =
            i < endToEndReq->m_entryPoints.getCount() &&
            endToEndReq->m_entryPoints[i].specializationArgStrings.getCount() != 0;
        if (hasSpecializationArgs)
        {
            diagnoseNotSupportedYet(
                sink,
                "a specialization argument for an entry point",
                SourceLoc());
            continue;
        }
        RefPtr<ComponentType> entryPoint = unspecializedProgram->getEntryPoint(i);
        allComponentTypes.add(entryPoint);
        outSpecializedEntryPoints.add(entryPoint);
    }
    if (sink->getErrorCount() != 0)
        return nullptr;

    return CompositeComponentType::create(endToEndReq->getLinkage(), allComponentTypes);
}

//
// ## Lowering the Layout of a Program
//
// The back end reads the layout of a program from IR: the linker merges into the program
// a module in which the module instruction carries the layout of the global scope, and
// in which a declaration of each entry point, imported by its mangled name, carries the
// layout of the entry point.
//
// A program of the remastered front end has no shader parameter at the global scope and
// no parameter of an entry point, so each of those layouts is the layout of an empty
// struct, and we build the IR for them without reading the types of any declaration.
//

/// Build the IR layout of a variable whose type is the struct with no fields, from
/// `varLayout`, the layout that the program layer computed for the variable.
///
static IRVarLayout* lowerLayoutOfEmptyStructVar(IRBuilder* builder, VarLayout* varLayout)
{
    auto structTypeLayout = as<StructTypeLayout>(varLayout->typeLayout);
    SLANG_RELEASE_ASSERT(structTypeLayout && structTypeLayout->fields.getCount() == 0);

    IRStructTypeLayout::Builder typeLayoutBuilder(builder);
    for (auto resourceInfo : structTypeLayout->resourceInfos)
        typeLayoutBuilder.addResourceUsage(resourceInfo.kind, resourceInfo.count);
    IRTypeLayout* irTypeLayout = typeLayoutBuilder.build();

    IRVarLayout::Builder varLayoutBuilder(builder, irTypeLayout);
    for (auto resourceInfo : varLayout->resourceInfos)
    {
        auto irResourceInfo = varLayoutBuilder.findOrAddResourceInfo(resourceInfo.kind);
        irResourceInfo->offset = resourceInfo.index;
        irResourceInfo->space = resourceInfo.space;
    }
    if (varLayout->stage != Stage::Unknown)
        varLayoutBuilder.setStage(varLayout->stage);
    return varLayoutBuilder.build();
}

RefPtr<IRModule> TargetProgram::createIRModuleForLayout(DiagnosticSink*)
{
    if (m_irModuleForLayout)
        return m_irModuleForLayout;

    // `getOrCreateIRModuleForLayout()` creates the layout before it calls this function.
    //
    auto programLayout = m_layout;
    SLANG_ASSERT(programLayout);

    auto linkage = getProgram()->getLinkage();
    auto astBuilder = linkage->getASTBuilder();
    SLANG_AST_BUILDER_RAII(astBuilder);

    RefPtr<IRModule> irModule = IRModule::create(linkage->getSessionImpl());
    IRBuilder builderStorage(irModule);
    auto builder = &builderStorage;
    builder->setInsertInto(irModule);

    // The layout of the global scope is a decoration of the module instruction.
    //
    builder->addLayoutDecoration(
        irModule->getModuleInst(),
        lowerLayoutOfEmptyStructVar(builder, programLayout->parametersLayout));

    for (auto entryPointLayout : programLayout->entryPoints)
    {
        // The linker finds the function of an entry point by its mangled name, and gives
        // the function the decorations of every declaration with that name. This
        // declaration has the type of a function without parameters and without a result,
        // which is the type of every entry point that the shim describes.
        //
        auto funcDeclRef = entryPointLayout->entryPoint;
        SLANG_ASSERT(funcDeclRef);
        IRFunc* irFunc = builder->createFunc();
        builder->setDataType(irFunc, builder->getFuncType(0, nullptr, builder->getVoidType()));
        builder->addImportDecoration(
            irFunc,
            getMangledName(astBuilder, funcDeclRef).getUnownedSlice());

        // An entry point without a result has no layout for its result at the level of
        // the AST, and the back end expects a layout that takes up nothing.
        //
        SLANG_RELEASE_ASSERT(!entryPointLayout->resultLayout);
        IRTypeLayout::Builder resultTypeLayoutBuilder(builder);
        IRVarLayout::Builder resultLayoutBuilder(builder, resultTypeLayoutBuilder.build());

        builder->addLayoutDecoration(
            irFunc,
            builder->getEntryPointLayout(
                lowerLayoutOfEmptyStructVar(builder, entryPointLayout->parametersLayout),
                resultLayoutBuilder.build()));
    }

    irModule->buildMangledNameToGlobalInstMap();
    m_irModuleForLayout = irModule;
    return irModule;
}

} // namespace Slang
