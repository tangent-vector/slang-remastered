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
// The file has four parts:
//
// - Checking a translation unit, and lowering it to IR
// - Finding and validating entry points
// - Assembling the program of a compile request
// - Lowering the layout of a program
//
// ## Checking and Lowering
//
// The common objects compile a translation unit in two steps, and the remastered front
// end has a function for each:
//
// - `checkTranslationUnit()` runs `SlangRemastered::checkModule()`, which lexes, parses
//   and checks the source files of the translation unit.
// - `generateIRForTranslationUnit()` runs `SlangRemastered::lowerModule()` on the checked
//   module, and then the per-module IR pipeline, which every front end runs.
//
// The module keeps what the check produced for as long as the module exists, as the
// state that a `Module` holds for its front end.
//
// ## What the Program Layer Sees of a Module
//
// The *program layer* is the part of the common objects that assembles a program from
// modules, lays out its parameters, and describes it to a user. It reads the
// declarations of a module from the compiler's AST, which the remastered front end does
// not produce. The shim therefore adds to the module declaration a declaration of the
// AST for each declaration that the program layer has to see. For now those are the
// entry points of the module, each of which becomes a function declaration with no
// parameters and the result type `void`. The shim cannot describe every entry point in
// that way, and `checkThatShimCanDescribeEntryPoint()` reports the ones that it cannot.
//

#include "compiler-core/slang-name.h"
#include "core/slang-io.h"
#include "slang-remastered/front-end/checker/slang-remastered-module.h"
#include "slang-remastered/front-end/checker/slang-remastered-stage-attributes.h"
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

    /// Whether `entryPoints` holds every entry point of the module.
    ///
    /// The list lacks an entry point in two cases, and an error has been reported in
    /// each: the check of the module reported an error, after which the shim describes no
    /// entry point of the module, or the shim cannot describe the entry point.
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

/// Get the name by which IR linking joins the IR function of an entry point to the
/// layout of the entry point: the mangled name of `funcDecl`, the function declaration
/// that stands for the entry point in the AST.
///
static String getLinkNameOfEntryPoint(ASTBuilder* astBuilder, FuncDecl* funcDecl)
{
    return getMangledName(astBuilder, makeDeclRef(funcDecl));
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

/// Decide whether the shim can describe the entry point of `binding` to the program
/// layer, and report the entry point to `sink` when it cannot.
///
/// `stageAttributes` must be the stage attributes of the entry point, as
/// `readStageAttributes()` read them. Returns true, and sets `outStage` to the stage
/// that the entry point states, when the shim can describe the entry point. The shim
/// cannot describe an entry point in these cases:
///
/// - The entry point has no attribute `[shader(...)]`.
/// - `readStageAttributes()` could not read the attribute, which it has reported itself.
/// - The attribute names no stage of the language.
/// - The stage is the geometry stage or the mesh stage.
/// - The entry point has parameters.
/// - The entry point has generic parameters.
///
static bool checkThatShimCanDescribeEntryPoint(
    const SlangRemastered::DeclBinding* binding,
    const SlangRemastered::StageAttributes& stageAttributes,
    DiagnosticSink* sink,
    Stage& outStage)
{
    const SourceLoc loc =
        SlangRemastered::getRangeOfToken(*binding->tree, binding->nameToken).begin;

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
    // more about it.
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
    // output parameters and the attribute `[outputtopology(...)]`. The shim describes no
    // parameter and neither attribute, so it can describe no valid entry point of
    // either stage.
    //
    if (stage == Stage::Geometry || stage == Stage::Mesh)
    {
        diagnoseNotSupportedYet(
            sink,
            "an entry point of the 'geometry' stage or of the 'mesh' stage",
            stageAttributes.rangeOfShaderAttribute.begin);
        return false;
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

    outStage = stage;
    return true;
}

/// Add to the module declaration of `module` a function declaration that describes the
/// entry point of `binding` to the program layer, and record the entry point with that
/// declaration in `state`.
///
/// `stageAttributes` must be the stage attributes of the entry point, and `stage` the
/// stage that they state. The shim must be able to describe the entry point, as
/// `checkThatShimCanDescribeEntryPoint()` decides.
///
static void addDeclOfEntryPoint(
    Module* module,
    CheckedModuleState* state,
    const SlangRemastered::DeclBinding* binding,
    const SlangRemastered::StageAttributes& stageAttributes,
    Stage stage)
{
    auto astBuilder = module->getASTBuilder();
    const SourceLoc loc =
        SlangRemastered::getRangeOfToken(*binding->tree, binding->nameToken).begin;

    auto funcDecl = astBuilder->create<FuncDecl>();
    funcDecl->nameAndLoc = NameLoc(astBuilder->getNamePool()->getName(String(binding->name)), loc);
    funcDecl->loc = loc;
    funcDecl->returnType.type = astBuilder->getVoidType();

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

    // The AST records how far the legacy checker has checked each declaration, and code
    // that reads a declaration can ask for a state that the declaration has not reached.
    // The remastered front end has checked the entry point that this declaration
    // describes, and nothing remains for a checker of the AST to do, so we record the
    // last state.
    //
    funcDecl->setCheckState(DeclCheckState::CapabilityChecked);
    module->getModuleDecl()->addMember(funcDecl);

    CheckedEntryPoint checkedEntryPoint;
    checkedEntryPoint.binding = binding;
    checkedEntryPoint.funcDecl = funcDecl;
    checkedEntryPoint.stageAttributes = stageAttributes;
    state->entryPoints.add(checkedEntryPoint);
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

    state->hasEveryEntryPoint = true;
    const SlangRemastered::Scope* memberScope = state->checkedModule.binding->content->memberScope;
    for (const SlangRemastered::DeclBinding* binding : memberScope->bindings)
    {
        auto contentClass = SlangRemastered::getLeafContent(binding)->contentClass;
        if (contentClass != SlangRemastered::DeclContentClass::EntryPoint)
            continue;

        const SlangRemastered::StageAttributes stageAttributes =
            SlangRemastered::readStageAttributes(binding, sink);
        Stage stage = Stage::Unknown;
        if (!checkThatShimCanDescribeEntryPoint(binding, stageAttributes, sink, stage))
        {
            state->hasEveryEntryPoint = false;
            continue;
        }
        addDeclOfEntryPoint(module, state, binding, stageAttributes, stage);
    }

    // Every module collects its shader parameters once, before the program layer uses
    // the module. The module declaration holds no variable, so the module has no shader
    // parameter, and the call records that.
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
        decorations.exportedName = getLinkNameOfEntryPoint(astBuilder, checkedEntryPoint->funcDecl);
        decorations.profile = entryPoint->getProfile();
        decorations.name = entryPoint->getName()->text;
        decorations.moduleName = moduleName;
        decorations.hasThreadGroupSize = stageAttributes.hasThreadGroupSize;
        for (Index axis = 0; axis < SlangRemastered::kThreadGroupAxisCount; axis++)
            decorations.threadGroupSize[axis] = stageAttributes.threadGroupSize[axis];
        decorationsOfEntryPoints.add(decorations);
    }

    const Index errorCountBeforeLowering = sink->getErrorCount();
    SlangRemastered::lowerModule(
        state->compileScope,
        state->checkedModule,
        makeConstArrayView(
            decorationsOfEntryPoints.getBuffer(),
            decorationsOfEntryPoints.getCount()),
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
    // The declaration of an entry point exists only because
    // `checkThatShimCanDescribeEntryPoint()` found that the entry point can be part of a
    // program: it names a stage that requires no parameter and no further attribute, and
    // it has no parameters whose types or system values could be wrong for that stage.
    // So nothing remains to validate, and nothing to report.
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
/// The layout names the declarations that the shim added to the AST. The instruction
/// that stands for such a declaration imports the mangled name of the declaration,
/// which is the name under which lowering exports the instruction of what the
/// declaration describes. The linker keeps the exported instruction, and gives it the
/// decorations of the one that imports its name, so the instruction that this class
/// gives needs nothing but that name.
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
        // The shim builds the layout module only for a program whose every entry point
        // has a declaration that the shim added. The linker takes the type of the
        // function from the instruction that it keeps, so we give this one the type of
        // a function without parameters and without a result.
        //
        IRFunc* irFunc = m_builder->createFunc();
        m_builder->setDataType(
            irFunc,
            m_builder->getFuncType(0, nullptr, m_builder->getVoidType()));
        m_builder->addImportDecoration(
            irFunc,
            getLinkNameOfEntryPoint(m_astBuilder, funcDeclRef.getDecl()).getUnownedSlice());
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

    /// The instruction that stands for each global shader parameter and for each field
    /// that the lowering has asked for.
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

    ShimLayoutLoweringFrontEnd frontEnd(&builder, astBuilder);
    lowerProgramLayoutToIR(programLayout, &builder, frontEnd, sink);

    irModule->buildMangledNameToGlobalInstMap();
    return irModule;
}

} // namespace Slang
