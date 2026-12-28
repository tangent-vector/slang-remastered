// slang-ir-ray-tracing-legalize.cpp
//
// Empty logical payloads may disappear from ordinary code, but native ray-tracing interfaces
// can still require storage. After specialization, replace only these interface uses with a
// one-field struct. Keep the original empty values and copies intact for type legalization to
// erase normally; neither source types nor ordinary helper signatures acquire padding.
//
// GLSL and SPIR-V use payload globals: GLSL queries their locations, while SPIR-V dispatches
// reference the globals directly.
#include "slang-ir-ray-tracing-legalize.h"

#include "slang/ir/slang-ir-insts.h"
#include "slang/ir/slang-ir-util.h"
#include "slang/ir/slang-ir.h"
#include "slang/slang-compiler.h"
#include "slang/slang-target-program.h"
#include "slang/slang-target.h"

#include <spirv/unified1/spirv.h>

namespace Slang
{

// Return the required payload operand's index, counting the opcode as operand zero, or -1 for
// an unrelated instruction. On success, isRayPayload distinguishes ray from callable data.
// Classify the actual instruction, not its containing function: helpers can do other work.
// These positions follow the operand order in external/spirv-headers/include/spirv/unified1/
// spirv.core.grammar.json. IRSPIRVAsmInst stores generic operands, not a named payload operand;
// their common IdRef kind cannot distinguish the payload from the other arguments. The opcode
// determines that role. None of these opcodes has result-type/result-ID operands to skip.
static Index getSPIRVRayTracingPayloadOperandIndex(IRSPIRVAsmInst* inst, bool& isRayPayload)
{
    // __truncate is an assembly pseudo-instruction with no numeric SPIR-V opcode.
    if (inst->getOpcodeOperand()->getOp() == kIROp_SPIRVAsmOperandTruncate)
        return -1;

    Index payloadIndex;
    isRayPayload = true;
    switch (inst->getOpcodeOperandWord())
    {
    case SpvOpTraceRayKHR:
        // Accel, RayFlags, CullMask, SBTOffset, SBTStride, MissIndex, Origin, TMin, Direction,
        // TMax, Payload: ten arguments precede Payload, plus operand zero for the opcode.
        payloadIndex = 11;
        break;
    case SpvOpExecuteCallableKHR:
        // SBTIndex, CallableData: the callable data follows the shader index.
        isRayPayload = false;
        payloadIndex = 2;
        break;
    case SpvOpTraceRayMotionNV:
    case SpvOpHitObjectTraceRayNV:
    case SpvOpHitObjectTraceRayEXT:
    case SpvOpHitObjectTraceReorderExecuteEXT:
        // TraceRayMotionNV adds Time before Payload in the TraceRayKHR sequence. The hit-object
        // forms instead prepend HitObject before Accel. Either adds one operand before Payload.
        payloadIndex = 12;
        break;
    case SpvOpHitObjectTraceRayMotionNV:
    case SpvOpHitObjectTraceRayMotionEXT:
    case SpvOpHitObjectTraceMotionReorderExecuteEXT:
        // These forms add both HitObject before Accel and Time before Payload.
        payloadIndex = 13;
        break;
    case SpvOpHitObjectExecuteShaderNV:
    case SpvOpHitObjectExecuteShaderEXT:
    case SpvOpHitObjectReorderExecuteShaderEXT:
        // HitObject, Payload: shader execution takes the payload immediately after HitObject.
        payloadIndex = 2;
        break;
    default:
        return -1;
    }

    // The three EXT reorder forms allow optional Hint/Bits operands after Payload. Its fixed
    // position still applies when they are present; getOperandCount() - 1 would select a hint.
    SLANG_RELEASE_ASSERT(inst->getOperandCount() >= UInt(payloadIndex + 1));
    return payloadIndex;
}


// State shared by one boundary-legalization pass. Physical types are canonical per payload
// role; globals retain their own identities/locations even when their physical type is shared.
struct RayTracingPayloadLegalizationContext
{
    IRModule* module;
    IRStructType* dummyRayPayloadType = nullptr;
    IRStructType* dummyCallablePayloadType = nullptr;
    Dictionary<IRGlobalVar*, IRGlobalVar*> physicalGlobals;

    // Return the cached dummy struct for this payload role, creating it on first use. Its single
    // uint field provides physical storage without changing the original empty source type.
    // Even direct SPIR-V uses a real field so ordinary empty-type legalization preserves it.
    IRStructType* getOrCreateDummyPayloadType(bool isRayPayload)
    {
        auto& type = isRayPayload ? dummyRayPayloadType : dummyCallablePayloadType;
        if (type)
            return type;
        IRBuilder builder(module);
        builder.setInsertInto(module);
        type = builder.createStructType();
        builder.addNameHintDecoration(
            type,
            UnownedStringSlice(isRayPayload ? "DummyRayPayload" : "DummyCallablePayload"));
        auto key = builder.createStructKey();
        builder.addNameHintDecoration(key, UnownedStringSlice("_slang_dummy"));
        builder.createStructField(type, key, builder.getUIntType());
        return type;
    }

    // Prepare a decorated empty global's physical interface before instruction rewriting.
    // Transfer its decorations and DependsOn references to dummy storage and record the
    // logical-to-physical mapping. Leave ordinary loads/stores using the logical global so
    // their types stay consistent. The logical global is not replaced or retyped here; only
    // interface uses are redirected to the physical global. Ordinary type legalization later
    // erases the empty logical storage and copies. See legalizeKhronosInstruction for an example.
    void separateEmptyGlobal(IRGlobalVar* logical)
    {
        auto rayDecor = logical->findDecoration<IRVulkanRayPayloadDecoration>();
        auto rayInDecor = logical->findDecoration<IRVulkanRayPayloadInDecoration>();
        bool isRayPayload = rayDecor || rayInDecor;
        if (!isRayPayload && !logical->findDecoration<IRVulkanCallablePayloadDecoration>() &&
            !logical->findDecoration<IRVulkanCallablePayloadInDecoration>())
            return;
        auto ptrType = logical->getDataType();
        if (!isEmptyType(ptrType->getValueType()))
            return;

        auto type = getOrCreateDummyPayloadType(isRayPayload);
        IRBuilder builder(module);
        builder.setInsertBefore(logical);
        auto physical = builder.createGlobalVar(type);
        physical->setFullType(builder.getPtrTypeWithAddressSpace(type, ptrType));
        logical->transferDecorationsTo(physical);
        physicalGlobals.add(logical, physical);

        // Entry-point dependencies describe the interface, not the vanished logical data.
        traverseUses(
            logical,
            [&](IRUse* use)
            {
                if (use->getUser()->getOp() == kIROp_DependsOnDecoration)
                    use->set(physical);
            });
    }

    // Reuse an explicitly bound global when present. A raw dispatch inside a user helper may
    // instead reference an empty parameter/local, which needs only fresh outgoing ABI storage.
    IRGlobalVar* getPhysicalGlobal(IRInst* logical, bool isRayPayload)
    {
        if (auto global = as<IRGlobalVar>(logical))
        {
            if (auto found = physicalGlobals.tryGetValue(global))
                return *found;
        }
        IRBuilder builder(module);
        builder.setInsertInto(module);
        auto physical = builder.createGlobalVar(getOrCreateDummyPayloadType(isRayPayload));
        if (isRayPayload)
            builder.addVulkanRayPayloadDecoration(physical, -1);
        else
            builder.addVulkanCallablePayloadDecoration(physical, -1);
        return physical;
    }

    // Adapt the payload operands of native Khronos ray-tracing instructions. In GLSL the native
    // dispatch takes an integer location, so its associated query must reference a surviving
    // payload global. In direct SPIR-V the dispatch instead references the payload storage
    // itself. Either reference would lose its storage if an empty logical value were erased.
    //
    // Consider a CallShader(0, payload) call, where payload is storage for an Empty value. The
    // standard library's GLSL arm stages that value through a global. Before this pass, its IR
    // is schematically as follows. The -1 decoration operand requests automatic location
    // assignment, which assignRayPayloadHitObjectAttributeLocations performs later:
    //
    //     [VulkanCallablePayload(-1)] logical = globalVar Empty;
    //     store(logical, load(payload));
    //     location = getVulkanRayTracingPayloadLocation(logical);
    //     executeCallable(0, location);
    //     store(payload, load(logical));
    //
    // The pass driver first calls separateEmptyGlobal to create physical storage, move binding
    // decorations and DependsOn references to it, and record logical -> physical. This instruction
    // visit then redirects the location query using that mapping. Together these steps produce:
    //
    //     logical = globalVar Empty;
    //     [VulkanCallablePayload(-1)] physical = globalVar DummyCallablePayload;
    //     store(logical, load(payload));
    //     location = getVulkanRayTracingPayloadLocation(physical);
    //     executeCallable(0, location);
    //     store(payload, load(logical));
    //
    // Both copies remain correctly typed Empty-to-Empty until normal type legalization erases
    // them and logical. The nonempty physical global and its location query survive. Replacing
    // every use of logical would instead make those copies mix Empty and DummyCallablePayload.
    // Ray payloads use the same separation. For a direct SPIR-V dispatch, this function replaces
    // its payload operand with a prepared global or fresh outgoing dummy storage. It does not
    // change the containing helper's signature; receiving entry points are adapted separately.
    void legalizeKhronosInstruction(IRInst* inst)
    {
        if (inst->getOp() == kIROp_GetVulkanRayTracingPayloadLocation)
        {
            auto global = cast<IRGlobalVar>(inst->getOperand(0));
            if (auto found = physicalGlobals.tryGetValue(global))
                inst->setOperand(0, *found);
            return;
        }

        auto asmInst = as<IRSPIRVAsmInst>(inst);
        if (!asmInst)
            return;
        bool isRayPayload = false;
        auto index = getSPIRVRayTracingPayloadOperandIndex(asmInst, isRayPayload);
        if (index < 0)
            return;
        auto operand = as<IRSPIRVAsmOperandInst>(asmInst->getOperand(index));
        // Location-based assembly operands (__rayPayloadFromLocation and
        // __rayCallableFromLocation) are resolved later against the decorated globals. Their
        // bindings already belong to physical storage after separateEmptyGlobal, so only direct
        // value operands need rewriting here.
        if (!operand)
            return;
        auto logical = operand->getValue();
        auto ptrType = as<IRPtrTypeBase>(logical->getDataType());
        if (!ptrType || !isEmptyType(ptrType->getValueType()))
            return;
        auto physical = getPhysicalGlobal(logical, isRayPayload);
        IRBuilder builder(asmInst);
        builder.setInsertBefore(asmInst);
        asmInst->setOperand(index, builder.emitSPIRVAsmOperandInst(physical));
    }

    // Visit function bodies to adapt native dispatches and their payload-location queries.
    // legalizeKhronosInstruction may create storage, but leaves ordinary helper signatures and
    // bodies otherwise intact. Receiving shader interfaces are handled separately by
    // legalizeEntryPoint.
    void legalizeInstructions(IRInst* parent)
    {
        for (auto inst : parent->getChildren())
        {
            legalizeKhronosInstruction(inst);
            legalizeInstructions(inst);
        }
    }

    // Give a receiving shader interface the physical payload storage its target requires: an
    // all-empty interface gets dummy storage while its body stays logically empty. Adapting
    // senders cannot cover a receiver compiled without them. Consider this all-empty example:
    //
    //     struct Empty {};
    //     void helper(inout Empty p) { /* ordinary shader work */ }
    //     [shader("miss")] void missMain(inout Empty p) { helper(p); }
    //
    // On Khronos targets, the receiving interface is a global. This function leaves p and its
    // uses unchanged and adds the following IR, schematically:
    //
    //     [VulkanRayPayloadIn(0)] physical = globalVar DummyRayPayload;
    //     [DependsOn(physical)] [shader("miss")]
    //     void missMain(inout Empty p) { helper(p); }
    //
    // Normal type legalization can then erase p and helper's empty argument; the DependsOn
    // decoration retains physical as an entry-point interface even without executable uses.
    // Callable receivers use DummyCallablePayload and VulkanCallablePayloadIn instead.
    // For callable data, retaining this unused incoming storage is a policy choice to keep the
    // same physical representation as outgoing dispatches; an unused callable input could be
    // omitted. Vulkan ray-payload declarations, however, must survive even without shader uses.
    // Multiple Khronos out/inout parameters are later consolidated into one incoming object by
    // consolidateRayTracingParameters. If any of them is nonempty, that existing lowering already
    // has data to preserve; do not introduce an extra physical interface beside it.
    void legalizeEntryPoint(IRFunc* func)
    {
        auto entryPoint = func->findDecoration<IREntryPointDecoration>();
        if (!entryPoint)
            return;
        bool isRayPayload;
        switch (entryPoint->getProfile().getStage())
        {
        case Stage::AnyHit:
        case Stage::ClosestHit:
        case Stage::Miss:
            isRayPayload = true;
            break;
        case Stage::Callable:
            isRayPayload = false;
            break;
        default:
            return;
        }

        // We give storage to the payload of a function only when the function has payload
        // parameters and every one of them is empty.
        //
        bool hasPayloadParam = false;
        bool allEmpty = true;
        for (auto param : func->getParams())
        {
            auto ptrType = as<IROutParamTypeBase>(param->getDataType());
            if (!ptrType)
                continue;
            hasPayloadParam = true;
            allEmpty &= isEmptyType(ptrType->getValueType());
        }
        if (!hasPayloadParam || !allEmpty)
            return;

        auto type = getOrCreateDummyPayloadType(isRayPayload);
        IRBuilder builder(module);
        builder.setInsertBefore(func);
        auto physical = builder.createGlobalVar(type);
        builder.addNameHintDecoration(physical, UnownedStringSlice("incomingDummyPayload"));
        if (isRayPayload)
            builder.addVulkanRayPayloadInDecoration(physical, 0);
        else
            builder.addDecoration(
                physical,
                kIROp_VulkanCallablePayloadInDecoration,
                builder.getIntValue(builder.getIntType(), 0));
        builder.addDependsOnDecoration(func, physical);
    }
};

void legalizeRayTracingPayloads(IRModule* module, TargetProgram* targetProgram)
{
    auto target = targetProgram->getTargetReq();
    if (!isKhronosTarget(target))
        return;

    RayTracingPayloadLegalizationContext context;
    context.module = module;

    // We prepare Khronos bindings before rewriting location queries. We walk the globals directly
    // instead of collecting every global/function into temporary lists, because this pass creates
    // types/globals but never removes or reorders existing globals/functions. We advance before
    // transforming; physical globals inserted before the current logical global do not need
    // another visit, and appended types/keys are ignored by the global-variable test.
    for (auto inst = module->getModuleInst()->getFirstChild(); inst;)
    {
        auto current = inst;
        inst = inst->getNextInst();
        if (auto global = as<IRGlobalVar>(current))
            context.separateEmptyGlobal(global);
    }

    // Every defined function can contain a native dispatch, including ordinary nested helpers
    // with no payload-related decoration or parameter. Skip declarations without blocks, but
    // do not filter to entry points or builtins. No transformation here creates new functions.
    for (auto inst = module->getModuleInst()->getFirstChild(); inst;)
    {
        auto current = inst;
        inst = inst->getNextInst();
        if (auto func = as<IRFunc>(current))
        {
            if (!func->isDefinition())
                continue;
            context.legalizeInstructions(func);
            context.legalizeEntryPoint(func);
        }
    }
}

} // namespace Slang
