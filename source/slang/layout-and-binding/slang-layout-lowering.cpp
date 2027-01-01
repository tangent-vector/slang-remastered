// slang-layout-lowering.cpp
#include "slang/layout-and-binding/slang-layout-lowering.h"

//
// This file lowers the layout of a program to IR, as its header describes.
//
// The layout of a program is a tree of type layouts and variable layouts, and the
// lowering walks that tree: `lowerTypeLayout()` and `lowerVarLayout()` build the IR for
// one layout of each kind, and `lowerProgramLayoutToIR()` starts the walk at the global
// scope and at each entry point.
//

#include "slang/ir/slang-ir-insts.h"
#include "slang/layout-and-binding/slang-type-layout.h"
#include "slang/slang-rich-diagnostics.h"

namespace Slang
{

// Preserve the execution mode required by an entry point's checked capabilities.
// Consider a generic entry point specialized with a type that requires
// `spvShader64BitIndexingEXT`. Its requirement is known only after specialization, so the
// selected program's layout IR must carry the decoration. The source-module producer also
// uses this helper so serialized entry points retain requirements known before specialization.
void lowerEntryPointShader64BitIndexingRequirement(
    IRBuilder* builder,
    IRInst* entryPointInst,
    CapabilitySet const& caps)
{
    // Membership in any target alternative is sufficient. `implies()` would require the atom
    // in every alternative and miss functions that support other targets as well as SPIR-V.
    for (const auto& atomSet : caps.getAtomSets())
    {
        for (auto atomVal : atomSet)
        {
            if (asAtom(atomVal) == CapabilityAtom::spvShader64BitIndexingEXT)
            {
                builder->addSimpleDecoration<IRShader64BitIndexingDecoration>(entryPointInst);
                return;
            }
        }
    }
}

namespace
{

/// The state of one lowering of the layout of a program to IR.
///
struct LayoutLoweringContext
{
    /// The builder of the IR module of the layout, which inserts into the module
    /// instruction.
    ///
    IRBuilder* irBuilder = nullptr;

    /// The front end that compiled the program.
    ///
    LayoutLoweringFrontEnd* frontEnd = nullptr;

    /// The sink that the lowering reports to, which can be null.
    ///
    DiagnosticSink* sink = nullptr;

    /// Cache for custom key instructions used for entry-point parameter layout information.
    Dictionary<ParamDecl*, IRInst*> mapEntryPointParamToKey;

    /// The number of calls of `lowerTypeLayout()` that are in progress.
    ///
    UInt layoutLoweringRecursionDepth = 0;
};

} // namespace

/// Lower an AST-level type layout to an IR-level type layout.
static IRTypeLayout* lowerTypeLayout(LayoutLoweringContext* context, TypeLayout* typeLayout);

/// Lower an AST-level variable layout to an IR-level variable layout.
static IRVarLayout* lowerVarLayout(LayoutLoweringContext* context, VarLayout* varLayout);

/// Shared code for most `lowerTypeLayout` cases.
///
/// Handles copying of resource usage from the AST `typeLayout` to the
/// specified `builder`.
///
static IRTypeLayout* _lowerTypeLayoutCommon(IRTypeLayout::Builder* builder, TypeLayout* typeLayout)
{
    for (auto resInfo : typeLayout->resourceInfos)
    {
        builder->addResourceUsage(resInfo.kind, resInfo.count);
    }

    // Preserve the byte alignment the front-end computed (the `uniformAlignment`
    // field, whose historical name uses "uniform" to mean bytes). We record it
    // for any layout that occupies the byte unit at all; the builder decides
    // whether an attribute is actually emitted (it drops the default alignment of
    // 1 and any unit with zero size), so this side only needs to supply the
    // value when the byte unit is present.
    if (typeLayout->FindResourceInfo(LayoutResourceKind::Uniform))
    {
        builder->addAlignment(
            LayoutResourceKind::Uniform,
            IRIntegerValue(typeLayout->uniformAlignment.getValidValue()));
    }

    return builder->build();
}

static SourceLoc _getTypeNestingDiagnosticPos(TypeLayout* typeLayout)
{
    if (!typeLayout)
        return SourceLoc();

    if (auto type = typeLayout->getType())
    {
        if (auto declRefType = as<DeclRefType>(type))
            return declRefType->getDeclRef().getLoc();
    }

    return SourceLoc();
}

static IRTypeLayout* lowerTypeLayout(LayoutLoweringContext* context, TypeLayout* typeLayout)
{
    static constexpr UInt kMaxIRLayoutLoweringRecursionDepth = 128;
    if (context->layoutLoweringRecursionDepth >= kMaxIRLayoutLoweringRecursionDepth)
    {
        if (context->sink)
        {
            Diagnostics::MaximumTypeNestingLevelExceeded diag = {};
            diag.location = _getTypeNestingDiagnosticPos(typeLayout);
            context->sink->diagnose(diag);
        }

        IRTypeLayout::Builder builder(context->irBuilder);
        return builder.build();
    }

    context->layoutLoweringRecursionDepth++;
    SLANG_DEFER(context->layoutLoweringRecursionDepth--);

    // TODO: We chould consider caching the layouts we create based on `typeLayout`
    // and re-using them. This isn't strictly necessary because we emit the
    // instructions as "hoistable" which should give us de-duplication, and it wouldn't
    // help much until/unless the AST level gets less wasteful about how it computes layout.

    // We will use casting to detect if `typeLayout` is
    // one of the cases that requires a dedicated sub-type
    // of IR type layout.
    //
    if (auto paramGroupTypeLayout = as<ParameterGroupTypeLayout>(typeLayout))
    {
        IRParameterGroupTypeLayout::Builder builder(context->irBuilder);

        builder.setContainerVarLayout(
            lowerVarLayout(context, paramGroupTypeLayout->containerVarLayout));
        builder.setElementVarLayout(
            lowerVarLayout(context, paramGroupTypeLayout->elementVarLayout));
        builder.setOffsetElementTypeLayout(
            lowerTypeLayout(context, paramGroupTypeLayout->offsetElementTypeLayout));

        return _lowerTypeLayoutCommon(&builder, paramGroupTypeLayout);
    }
    else if (auto structuredBufferTypeLayout = as<StructuredBufferTypeLayout>(typeLayout))
    {
        auto irElementTypeLayout =
            lowerTypeLayout(context, structuredBufferTypeLayout->elementTypeLayout);
        IRStructuredBufferTypeLayout::Builder builder(context->irBuilder, irElementTypeLayout);
        return _lowerTypeLayoutCommon(&builder, structuredBufferTypeLayout);
    }
    else if (auto structTypeLayout = as<StructTypeLayout>(typeLayout))
    {
        IRStructTypeLayout::Builder builder(context->irBuilder);
        int fieldIndex = 0;
        for (auto fieldLayout : structTypeLayout->fields)
        {
            auto fieldDecl = fieldLayout->varDecl;

            IRInst* irFieldKey = nullptr;
            if (auto paramDecl = as<ParamDecl>(fieldDecl))
            {
                // There is a subtle special case here.
                //
                // A `StructTypeLayout` might be used to represent
                // the parameters of an entry point, and this is the
                // one and only case where the "fields" being used
                // might actually be `ParamDecl`s.
                //
                // The IR encoding of structure type layouts relies
                // on using field "key" instructions to identify
                // the fields, but these don't exist (by default)
                // for function parameters.
                //
                // To get around this problem we will create key
                // instructions to stand in for the entry-point parameters
                // as needed when generating layout.
                //
                // We need to cache the generated keys on the context,
                // so that if we run into another type layout for the
                // same entry point we will re-use the same keys.
                //
                if (!context->mapEntryPointParamToKey.tryGetValue(paramDecl.getDecl(), irFieldKey))
                {
                    irFieldKey = context->irBuilder->createStructKey();

                    // TODO: It might eventually be a good idea to attach a mangled
                    // name to the key we just generated (derived from the entry point
                    // and parameter name), even though parameters don't usually have
                    // linkage.
                    //
                    // Doing so would ensure that if we ever combined partial layout
                    // information from different modules they would agree on the key
                    // to use for entry-point parameters.
                    //
                    // For now this is a non-issue because both the creation and use
                    // of these keys will be local to a single `IREntryPointLayout`,
                    // and we don't support combination at a finer granularity than that.

                    context->mapEntryPointParamToKey.add(paramDecl.getDecl(), irFieldKey);
                }
            }
            else if (fieldDecl.getDecl())
            {
                irFieldKey = context->frontEnd->getKeyOfField(fieldDecl.getDecl());
            }
            else
            {
                // If we don't have a concrete field decl for the field in the layout,
                // it could be that the field in the layout is for a member of a tuple
                // type that hasn't been materialized into a struct decl yet.
                // The front end gives a placeholder for the field key, which can be
                // replaced with the actual field key when the tuple type is
                // materialized into a struct type.
                irFieldKey =
                    context->frontEnd->getKeyOfFieldWithoutDecl(typeLayout->getType(), fieldIndex);
            }
            fieldIndex++;
            SLANG_ASSERT(irFieldKey);

            auto irFieldLayout = lowerVarLayout(context, fieldLayout);
            builder.addField(irFieldKey, irFieldLayout);
        }

        return _lowerTypeLayoutCommon(&builder, structTypeLayout);
    }
    else if (auto arrayTypeLayout = as<ArrayTypeLayout>(typeLayout))
    {
        auto irElementTypeLayout = lowerTypeLayout(context, arrayTypeLayout->elementTypeLayout);
        IRArrayTypeLayout::Builder builder(context->irBuilder, irElementTypeLayout);
        return _lowerTypeLayoutCommon(&builder, arrayTypeLayout);
    }
    else if (auto ptrTypeLayout = as<PointerTypeLayout>(typeLayout))
    {
        // TODO(JS):
        // For now we don't lower the value/target type because this could lead to inifinte
        // recursion in the way this is currently implemented.

        // auto irValueTypeLayout = lowerTypeLayout(context, ptrTypeLayout->valueTypeLayout);
        IRPointerTypeLayout::Builder builder(context->irBuilder);
        return _lowerTypeLayoutCommon(&builder, ptrTypeLayout);
    }
    else if (auto streamOutputTypeLayout = as<StreamOutputTypeLayout>(typeLayout))
    {
        auto irElementTypeLayout =
            lowerTypeLayout(context, streamOutputTypeLayout->elementTypeLayout);

        IRStreamOutputTypeLayout::Builder builder(context->irBuilder, irElementTypeLayout);
        return _lowerTypeLayoutCommon(&builder, streamOutputTypeLayout);
    }
    else if (auto matrixTypeLayout = as<MatrixTypeLayout>(typeLayout))
    {
        // TODO: Our support for explicit layouts on matrix types is minimal, so whether
        // or not we even include `IRMatrixTypeLayout` doesn't impact any behavior we
        // currently test.
        //
        // Our handling of matrix types and their layout needs a complete overhaul, but
        // that isn't something we can get to right away, so we'll just try to pass
        // along this data as best we can for now.

        IRMatrixTypeLayout::Builder builder(context->irBuilder, matrixTypeLayout->mode);
        return _lowerTypeLayoutCommon(&builder, matrixTypeLayout);
    }
    else if (auto existentialTypeLayout = as<ExistentialTypeLayout>(typeLayout))
    {
        IRExistentialTypeLayout::Builder builder(context->irBuilder);
        return _lowerTypeLayoutCommon(&builder, existentialTypeLayout);
    }
    else
    {
        // If no special case applies we will build a generic `IRTypeLayout`.
        //
        IRTypeLayout::Builder builder(context->irBuilder);
        return _lowerTypeLayoutCommon(&builder, typeLayout);
    }
}

static IRVarLayout* lowerVarLayout(
    LayoutLoweringContext* context,
    VarLayout* varLayout,
    IRTypeLayout* irTypeLayout)
{
    IRVarLayout::Builder irLayoutBuilder(context->irBuilder, irTypeLayout);

    for (auto resInfo : varLayout->resourceInfos)
    {
        auto irResInfo = irLayoutBuilder.findOrAddResourceInfo(resInfo.kind);
        irResInfo->offset = resInfo.index;
        irResInfo->space = resInfo.space;
    }


    // We will only generate layout information with *either* a system-value
    // semantic or a user-defined semantic, and we will always check for
    // the system-value semantic first because the AST-level representation
    // seems to encode both when a system-value semantic is present.
    //
    if (varLayout->systemValueSemantic.getLength())
    {
        irLayoutBuilder.setSystemValueSemantic(
            varLayout->systemValueSemantic,
            varLayout->systemValueSemanticIndex);
    }
    else if (varLayout->semanticName.getLength())
    {
        irLayoutBuilder.setUserSemantic(varLayout->semanticName, varLayout->semanticIndex);
    }

    if (varLayout->stage != Stage::Unknown)
    {
        irLayoutBuilder.setStage(varLayout->stage);
    }

    return irLayoutBuilder.build();
}

static IRVarLayout* lowerVarLayout(LayoutLoweringContext* context, VarLayout* varLayout)
{
    auto irTypeLayout = lowerTypeLayout(context, varLayout->typeLayout);
    return lowerVarLayout(context, varLayout, irTypeLayout);
}

/// Handle the lowering of an entry-point result layout to the IR
static IRVarLayout* lowerEntryPointResultLayout(LayoutLoweringContext* context, VarLayout* layout)
{
    // The easy case is when there is a non-null `layout`, because we
    // can handle it like any other var layout.
    //
    if (layout)
        return lowerVarLayout(context, layout);

    // Right now the AST-level layout logic will leave a null layout
    // for the result when an entry point has a `void` result type.
    //
    // TODO: We should fix this at the AST level instead of the IR,
    // but doing so would impact reflection, where clients could
    // be using a null check to test for a `void` result.
    //
    // As a workaround, we will create an empty type layout and
    // an empty var layout that represents it, consistent with the
    // way that a `void` value consumes no resources.
    //
    IRTypeLayout::Builder typeLayoutBuilder(context->irBuilder);
    auto irTypeLayout = typeLayoutBuilder.build();
    IRVarLayout::Builder varLayoutBuilder(context->irBuilder, irTypeLayout);
    return varLayoutBuilder.build();
}

/// Lower AST-level layout information for an entry point to the IR
static IREntryPointLayout* lowerEntryPointLayout(
    LayoutLoweringContext* context,
    EntryPointLayout* entryPointLayout)
{
    auto irParamsLayout = lowerVarLayout(context, entryPointLayout->parametersLayout);
    auto irResultLayout = lowerEntryPointResultLayout(context, entryPointLayout->resultLayout);

    return context->irBuilder->getEntryPointLayout(irParamsLayout, irResultLayout);
}

void lowerProgramLayoutToIR(
    ProgramLayout* programLayout,
    IRBuilder* builder,
    LayoutLoweringFrontEnd& frontEnd,
    DiagnosticSink* sink)
{
    LayoutLoweringContext contextStorage;
    auto context = &contextStorage;
    context->irBuilder = builder;
    context->frontEnd = &frontEnd;
    context->sink = sink;

    auto irModule = builder->getModule();

    // Okay, now we need to walk through and decorate everything.
    auto globalStructLayout = getScopeStructLayout(programLayout);

    IRStructTypeLayout::Builder globalStructTypeLayoutBuilder(builder);

    for (auto varLayout : globalStructLayout->fields)
    {
        auto varDecl = varLayout->varDecl;

        // The front end gives the instruction that stands for the variable in this
        // module, so that we will have something to decorate.
        //
        auto irVar = frontEnd.getInstOfGlobalShaderParam(varDecl.getDecl());
        SLANG_ASSERT(irVar);

        auto irLayout = lowerVarLayout(context, varLayout);

        // Now attach the decoration to the variable.
        //
        builder->addLayoutDecoration(irVar, irLayout);

        // Also add this to our mapping for the global-scope structure type
        globalStructTypeLayoutBuilder.addField(irVar, irLayout);
    }
    auto irGlobalStructTypeLayout =
        _lowerTypeLayoutCommon(&globalStructTypeLayoutBuilder, globalStructLayout);

    auto globalScopeVarLayout = programLayout->parametersLayout;
    auto globalScopeTypeLayout = globalScopeVarLayout->typeLayout;
    IRTypeLayout* irGlobalScopeTypeLayout = irGlobalStructTypeLayout;
    if (auto paramGroupTypeLayout = as<ParameterGroupTypeLayout>(globalScopeTypeLayout))
    {
        IRParameterGroupTypeLayout::Builder globalParameterGroupTypeLayoutBuilder(builder);

        auto irElementTypeLayout = irGlobalStructTypeLayout;
        auto irElementVarLayout =
            lowerVarLayout(context, paramGroupTypeLayout->elementVarLayout, irElementTypeLayout);

        globalParameterGroupTypeLayoutBuilder.setContainerVarLayout(
            lowerVarLayout(context, paramGroupTypeLayout->containerVarLayout));
        globalParameterGroupTypeLayoutBuilder.setElementVarLayout(irElementVarLayout);
        globalParameterGroupTypeLayoutBuilder.setOffsetElementTypeLayout(
            lowerTypeLayout(context, paramGroupTypeLayout->offsetElementTypeLayout));

        auto irParamGroupTypeLayout =
            _lowerTypeLayoutCommon(&globalParameterGroupTypeLayoutBuilder, paramGroupTypeLayout);

        irGlobalScopeTypeLayout = irParamGroupTypeLayout;
    }

    auto irGlobalScopeVarLayout =
        lowerVarLayout(context, globalScopeVarLayout, irGlobalScopeTypeLayout);

    builder->addLayoutDecoration(irModule->getModuleInst(), irGlobalScopeVarLayout);

    auto latestSpirvAtom = getLatestSpirvAtom();
    auto latestMetalAtom = getLatestMetalAtom();

    for (auto entryPointLayout : programLayout->entryPoints)
    {
        auto funcDeclRef = entryPointLayout->entryPoint;

        // HACK: skip over entry points that came from deserialization,
        // and thus don't have AST-level information for us to work with.
        //
        if (!funcDeclRef)
            continue;

        // Skip an entry point for which the front end has no instruction, because
        // we have nothing to decorate for it.
        auto irFunc = frontEnd.getFuncOfEntryPoint(funcDeclRef);
        if (!irFunc)
            continue;

        // The layout retains the requirements of this selection. The base EntryPoint can be
        // shared by several specializations with different capability requirements.
        SLANG_RELEASE_ASSERT(entryPointLayout->inferredCapabilityRequirements);
        CapabilitySet set{entryPointLayout->inferredCapabilityRequirements};
        lowerEntryPointShader64BitIndexingRequirement(builder, irFunc, set);
        for (const auto& atomSet : set.getAtomSets())
        {
            for (auto atomVal : atomSet)
            {
                auto atom = asAtom(atomVal);
                if (atom >= CapabilityAtom::_spirv_1_0 && atom <= latestSpirvAtom ||
                    atom >= CapabilityAtom::metallib_2_3 && atom <= latestMetalAtom)
                {
                    builder->addRequireCapabilityAtomDecoration(irFunc, (CapabilityName)atom);
                }
            }
        }

        auto irEntryPointLayout = lowerEntryPointLayout(context, entryPointLayout);

        builder->addLayoutDecoration(irFunc, irEntryPointLayout);
    }
}

} // namespace Slang
