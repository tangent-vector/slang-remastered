// slang-ir-strip.cpp
#include "slang-ir-strip.h"

#include "slang/ir/slang-ir-insts.h"
#include "slang/ir/slang-ir.h"

namespace Slang
{

/// Should `inst` be stripped?
static bool _shouldStripInst(IRInst* inst)
{
    switch (inst->getOp())
    {
    default:
        return false;

    case kIROp_HighLevelDeclDecoration:
    case kIROp_InParamProxyVarDecoration:
        return true;
    }
}

/// Recursively strip `inst` and its children.
static void _stripFrontEndOnlyInstructionsRec(IRInst* inst)
{
    if (_shouldStripInst(inst))
    {
        inst->removeAndDeallocate();
        return;
    }

    IRInst* nextChild = nullptr;
    for (IRInst* child = inst->getFirstDecorationOrChild(); child; child = nextChild)
    {
        nextChild = child->getNextInst();

        _stripFrontEndOnlyInstructionsRec(child);
    }
}

void stripFrontEndOnlyInstructions(IRModule* module)
{
    _stripFrontEndOnlyInstructionsRec(module->getModuleInst());
}

void stripImportedWitnessTable(IRModule* module)
{
    for (auto globalInst : module->getGlobalInsts())
    {
        auto inst = globalInst;
        switch (globalInst->getOp())
        {
        case kIROp_Generic:
            inst = findInnerMostGenericReturnVal(as<IRGeneric>(globalInst));
            break;
        case kIROp_WitnessTable:
            break;
        default:
            continue;
        }
        if (!inst || inst->getOp() != kIROp_WitnessTable)
            continue;
        if (!globalInst->findDecoration<IRImportDecoration>())
            continue;
        IRInst* nextChild = nullptr;
        for (auto child = inst->getFirstChild(); child;)
        {
            nextChild = child->getNextInst();
            if (child->getOp() == kIROp_WitnessTable)
                child->removeAndDeallocate();
            child = nextChild;
        }
    }
}

} // namespace Slang
