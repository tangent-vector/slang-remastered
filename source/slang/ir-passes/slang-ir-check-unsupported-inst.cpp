#include "slang-ir-check-unsupported-inst.h"

#include "slang/ir/slang-ir-util.h"
#include "slang/ir/slang-ir.h"
#include "slang/slang-rich-diagnostics.h"
#include "slang/slang-target.h"

namespace Slang
{

// Find an opaque handle type that cannot live in a function-local variable:
// a type for which `isImageSamplerOrAccelerationStructureType` holds, since
// SPIR-V forbids storing or loading those types
// (VUID-StandaloneSpirv-OpTypeImage-06924). We also search the element/field
// types of aggregates (arrays, structs, tuples), since storing an aggregate
// that contains such a handle has the same problem. Returns the leaf handle type if found (for
// diagnostics), or null otherwise. `visited` guards against cycles in
// (potentially self-referential) aggregate types, mirroring the peer helper
// `isOpaqueTypeImpl` in slang-legalize-types.cpp.
//
// Note: this is deliberately narrower than `isOpaqueType`. Buffer-backed
// resources (structured / byte-address buffers) and pointers lower to
// pointers and *can* be selected through control flow using SPIR-V variable
// pointers, so they must not be rejected here. `RayQuery`/`HitObject` are also
// excluded as they are legitimately declared as locals.
static IRType* findUnstorableOpaqueHandleType(IRType* type, HashSet<IRType*>& visited)
{
    if (!type)
        return nullptr;

    if (isImageSamplerOrAccelerationStructureType(type))
        return type;

    // Only recurse once per aggregate type to avoid cycling on self-referential
    // types.
    if (!visited.add(type))
        return nullptr;

    if (auto arrayType = as<IRArrayTypeBase>(type))
        return findUnstorableOpaqueHandleType(arrayType->getElementType(), visited);

    if (auto structType = as<IRStructType>(type))
    {
        for (auto field : structType->getFields())
        {
            if (auto found = findUnstorableOpaqueHandleType(field->getFieldType(), visited))
                return found;
        }
    }

    if (auto tupleType = as<IRTupleTypeBase>(type))
    {
        for (UInt i = 0; i < tupleType->getOperandCount(); i++)
        {
            if (auto elementType = as<IRType>(tupleType->getOperand(i)))
            {
                if (auto found = findUnstorableOpaqueHandleType(elementType, visited))
                    return found;
            }
        }
    }

    return nullptr;
}

static IRType* findUnstorableOpaqueHandleType(IRType* type)
{
    HashSet<IRType*> visited;
    return findUnstorableOpaqueHandleType(type, visited);
}

/// Report E40012 for `inst` if it is a `constexpr*TargetDefined` instruction. Lowering and SCCP
/// create these instructions only for an operation whose operands are all constants, so the
/// instruction is where constant folding failed, and the constant expressions that use it are not
/// reported separately.
static void checkUnevaluableConstExprInst(IRInst* inst, DiagnosticSink* sink)
{
    switch (inst->getOp())
    {
    case kIROp_ConstexprShlTargetDefined:
    case kIROp_ConstexprShrTargetDefined:
    case kIROp_ConstexprDivTargetDefined:
    case kIROp_ConstexprIRemTargetDefined:
        break;
    default:
        return;
    }

    for (UInt i = 0; i < inst->getOperandCount(); i++)
        SLANG_ASSERT(as<IRIntLit>(inst->getOperand(i)));

    sink->diagnose(Diagnostics::NeedCompileTimeConstant{.location = inst->sourceLoc});
}

void checkUnevaluableConstExprInsts(IRModule* module, DiagnosticSink* sink)
{
    // The instructions are hoistable, so they are usually at module scope, but we also check
    // function bodies so that the check does not depend on where the instructions are placed.
    for (auto globalInst : module->getGlobalInsts())
        checkUnevaluableConstExprInst(globalInst, sink);

    overAllBlocks(
        module,
        [&](IRBlock* block)
        {
            for (auto inst : block->getChildren())
                checkUnevaluableConstExprInst(inst, sink);
        });
}

// Return true if `inst` is a `Constexpr*` instruction that constant folding did not evaluate.
// Specialization-constant-rate instructions also use the `Constexpr*` ops, but they are evaluated
// by the target when the pipeline is created, so they do not count as unevaluated.
static bool isUnevaluatedConstExprInst(IRInst* inst)
{
    switch (inst->getOp())
    {
    case kIROp_ConstexprAdd:
    case kIROp_ConstexprSub:
    case kIROp_ConstexprMul:
    case kIROp_ConstexprDiv:
    case kIROp_ConstexprIRem:
    case kIROp_ConstexprNeg:
    case kIROp_ConstexprShl:
    case kIROp_ConstexprShr:
    case kIROp_ConstexprBitAnd:
    case kIROp_ConstexprBitOr:
    case kIROp_ConstexprBitXor:
    case kIROp_ConstexprBitNot:
    case kIROp_ConstexprNot:
    case kIROp_ConstexprEql:
    case kIROp_ConstexprNeq:
    case kIROp_ConstexprGreater:
    case kIROp_ConstexprLess:
    case kIROp_ConstexprGeq:
    case kIROp_ConstexprLeq:
    case kIROp_ConstexprAnd:
    case kIROp_ConstexprOr:
    case kIROp_ConstexprSelect:
    case kIROp_ConstexprIntCast:
    case kIROp_ConstexprCastIntToFloat:
    case kIROp_ConstexprCastFloatToInt:
    case kIROp_ConstexprFloatCast:
    case kIROp_ConstexprCastIntToEnum:
    case kIROp_ConstexprCastEnumToInt:
    case kIROp_ConstexprEnumCast:
    case kIROp_ConstexprShlTargetDefined:
    case kIROp_ConstexprShrTargetDefined:
    case kIROp_ConstexprDivTargetDefined:
    case kIROp_ConstexprIRemTargetDefined:
        if (auto rateQualifiedType = as<IRRateQualifiedType>(inst->getFullType()))
        {
            if (as<IRSpecConstRate>(rateQualifiedType->getRate()))
                return false;
        }
        return true;

    default:
        return false;
    }
}

// Diagnose `inst` if it is an unevaluated constant expression instruction. A failed fold also
// leaves every constant expression that uses the result unevaluated, for example the comparison
// and the select in `int a[(1 << 40) == 0 ? 1 : 2]`. We report only the instruction whose
// operands were all evaluated, which is where folding failed, so that each failure is reported
// once.
void checkUnevaluatedConstExprInst(IRInst* inst, DiagnosticSink* sink)
{
    if (!isUnevaluatedConstExprInst(inst))
        return;

    for (UInt i = 0; i < inst->getOperandCount(); i++)
    {
        if (isUnevaluatedConstExprInst(inst->getOperand(i)))
            return;
    }

    sink->diagnose(Diagnostics::NeedCompileTimeConstant{.location = inst->sourceLoc});
}

void checkUnsupportedInst(TargetRequest* target, IRFunc* func, DiagnosticSink* sink)
{
    // We diagnose these instructions of the function:
    //
    // - A `GetArrayLength` that is still here, which queries the size of an unsized array
    // - On Khronos targets, a local variable that holds an opaque handle
    // - On Khronos targets, a default-constructed value that holds an opaque handle
    // - Any other instruction that is a constant expression that constant folding did not
    //   evaluate
    //
    // Resource specialization and SSA simplification run before this check. A resource value may
    // remain as an SSA instruction, which needs no local storage, or phi elimination may place it
    // in an `IRVar`. SPIR-V cannot store an image, a sampler or an acceleration structure in such
    // a variable.
    const bool shouldDiagnoseStoredOpaqueHandles = isKhronosTarget(target);

    for (auto block : func->getBlocks())
    {
        for (auto inst : block->getChildren())
        {
            switch (inst->getOp())
            {
            case kIROp_GetArrayLength:
                sink->diagnose(
                    Diagnostics::AttemptToQuerySizeOfUnsizedArray{.location = inst->sourceLoc});
                break;
            case kIROp_Var:
                if (shouldDiagnoseStoredOpaqueHandles)
                {
                    auto pointerType = as<IRPtrTypeBase>(unwrapAttributedType(inst->getDataType()));
                    SLANG_RELEASE_ASSERT(pointerType);
                    auto valueType = pointerType->getValueType();
                    SLANG_RELEASE_ASSERT(valueType);
                    if (auto opaqueType = findUnstorableOpaqueHandleType(valueType))
                    {
                        // A synthesized variable, such as one created by phi elimination, may have
                        // no source location. In that case we report the first operation that uses
                        // the storage so that the diagnostic still identifies relevant user code.
                        auto loc =
                            inst->sourceLoc.isValid() ? inst->sourceLoc : findFirstUseLoc(inst);
                        sink->diagnose(Diagnostics::OpaqueTypeInLocalVariableNotAllowedOnKhronos{
                            .type = opaqueType,
                            .location = loc});
                    }
                }
                break;
            case kIROp_DefaultConstruct:
                if (shouldDiagnoseStoredOpaqueHandles)
                {
                    // There is no default/zero value for an opaque handle (an
                    // image/sampler/subpass/acceleration-structure has no bit
                    // pattern we can materialize), so a `defaultConstruct` of such
                    // a type is invalid output for SPIR-V. This typically
                    // arises from `Optional<Texture2D>` being lowered when a
                    // generic wrapper is instantiated with a resource type and a
                    // `none` payload is default-constructed (issue #7878); the
                    // front-end `Optional<T>` check does not fire because `T` is
                    // only known after specialization. Diagnose instead of letting
                    // the unhandled inst reach spirv-emit and abort.
                    if (auto handleType = findUnstorableOpaqueHandleType(inst->getDataType()))
                    {
                        auto loc =
                            inst->sourceLoc.isValid() ? inst->sourceLoc : findFirstUseLoc(inst);
                        sink->diagnose(Diagnostics::OpaqueTypeInLocalVariableNotAllowedOnKhronos{
                            .type = handleType,
                            .location = loc});
                    }
                }
                break;

            default:
                checkUnevaluatedConstExprInst(inst, sink);
                break;
            }
        }
    }
}

/// Return the location of the nearest instruction that uses `type`, directly or as a part of
/// another type, and has a location.
static SourceLoc findNearestUseLoc(IRInst* type)
{
    // A type that the core module or a precompiled module declares has no location, and neither
    // do the types that are built from it, so the nearest location can be several uses away.
    // For a field of type `ArrayList<int>` in a struct of the program, the way leads from
    // `RuntimeArrayObject<int>` over `Optional<RuntimeArrayObject<int>>` and the struct
    // `ArrayList<int>` to that field.
    List<IRInst*> workList;
    HashSet<IRInst*> visited;
    workList.add(type);
    visited.add(type);
    for (Index i = 0; i < workList.getCount(); i++)
    {
        for (auto use = workList[i]->firstUse; use; use = use->nextUse)
        {
            auto user = use->getUser();
            // Nothing uses a field. When the field has no location itself, as a field of a
            // struct in a precompiled module, the walk goes on from the struct that the field
            // belongs to, because the type of the field is a part of that struct.
            if (as<IRStructField>(user) && !user->sourceLoc.isValid())
                user = user->getParent();
            if (user->sourceLoc.isValid())
                return user->sourceLoc;
            if (visited.add(user))
                workList.add(user);
        }
    }
    return SourceLoc();
}

// The capability system rejects a class on an unsupported target in the front end (see
// `getDeclaredCapabilitySet`), so this check is only a backstop: it reports the classes that
// reach a back end that cannot represent them because the front-end check was turned off with
// `-ignore-capabilities`, or let the use through. The capability check lets through a class that
// a program reaches only through a struct field.
void checkUnsupportedClassTypes(IRModule* module, TargetRequest* target, DiagnosticSink* sink)
{
    if (doesTargetSupportClassInstances(target))
        return;

    for (auto globalInst : module->getGlobalInsts())
    {
        // `RuntimeArrayObject<T>` is a class without a `class` instruction: its values have a
        // type of their own.
        if (!as<IRClassDataType>(globalInst) && !as<IRRuntimeArrayObjectType>(globalInst))
            continue;
        auto loc =
            globalInst->sourceLoc.isValid() ? globalInst->sourceLoc : findNearestUseLoc(globalInst);
        sink->diagnose(Diagnostics::ClassTypeNotSupportedOnTarget{
            .type = globalInst,
            .target = target->getTarget(),
            .location = loc});
    }
}

void checkIsUniquelyReferencedOperands(IRModule* module, DiagnosticSink* sink)
{
    for (auto globalInst : module->getGlobalInsts())
    {
        // The emitter receives the functions and the initializers of global variables. A generic
        // that remains in the module is not emitted, and the types in it are not concrete.
        if (!as<IRFunc>(globalInst) && !as<IRGlobalVar>(globalInst))
            continue;
        for (auto block : cast<IRGlobalValueWithCode>(globalInst)->getBlocks())
        {
            for (auto inst : block->getChildren())
            {
                auto query = as<IRIsUniquelyReferenced>(inst);
                if (!query)
                    continue;
                auto addressType = cast<IRPtrTypeBase>(query->getAddress()->getDataType());
                auto referenceType = unwrapAttributedType(addressType->getValueType());
                if (isCountedReferenceType(referenceType))
                    continue;
                sink->diagnose(Diagnostics::IsUniquelyReferencedRequiresCountedReference{
                    .type = referenceType,
                    .location = query->sourceLoc});
            }
        }
    }
}

void checkUnsupportedInst(IRModule* module, TargetRequest* target, DiagnosticSink* sink)
{
    for (auto globalInst : module->getGlobalInsts())
    {
        switch (globalInst->getOp())
        {
        case kIROp_VectorType:
        case kIROp_MatrixType:
            {
                if (!as<IRBasicType>(globalInst->getOperand(0)) &&
                    !as<IRPackedFloatType>(globalInst->getOperand(0)))
                {
                    sink->diagnose(Diagnostics::UnsupportedBuiltinType{
                        .type = globalInst,
                        .location = findFirstUseLoc(globalInst)});
                }
                break;
            }
        case kIROp_Func:
            checkUnsupportedInst(target, as<IRFunc>(globalInst), sink);
            break;
        case kIROp_Generic:
            {
                auto generic = as<IRGeneric>(globalInst);
                auto innerFunc = as<IRFunc>(findGenericReturnVal(generic));
                if (innerFunc)
                    checkUnsupportedInst(target, innerFunc, sink);
                break;
            }
        default:
            checkUnevaluatedConstExprInst(globalInst, sink);
            break;
        }
    }
}

} // namespace Slang
