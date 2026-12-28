#include "slang-ir-entry-point-decorations.h"

#include "compiler-core/slang-diagnostic-sink.h"
#include "core/slang-signal.h"
#include "core/slang-string.h"
#include "core/slang-type-text-util.h"
#include "slang/ir/slang-ir-insts.h"
#include "slang/ir/slang-ir.h"
#include "slang/slang-compiler.h"
#include "slang/slang-options.h"
#include "slang/slang-profile.h"
#include "slang/slang-rich-diagnostics.h"

namespace Slang
{

class CheckEntryPointDecorationsContext
{
public:
    CheckEntryPointDecorationsContext(IRModule* module, CodeGenTarget target, DiagnosticSink* sink)
        : m_module(module), m_target(target), m_sink(sink)
    {
    }

    void check()
    {
        for (auto inst : m_module->getGlobalInsts())
        {
            const auto func = as<IRFunc>(inst);
            if (!func)
                continue;
            const auto entryPointDecoration = func->findDecoration<IREntryPointDecoration>();
            if (!entryPointDecoration)
                continue;

            checkEntryPoint(func, entryPointDecoration->getProfile().getStage());
        }
    }

private:
    void checkEntryPoint(IRFunc* entryPoint, Stage stage)
    {
        for (auto decoration : entryPoint->getDecorations())
        {
            if (auto outputTopologyDecoration = as<IROutputTopologyDecoration>(decoration))
            {
                checkOutputTopologyDecoration(outputTopologyDecoration, stage);
            }
            else if (auto postDepthCoverage = as<IRPostDepthCoverageDecoration>(decoration))
            {
                checkPostDepthCoverageDecoration(postDepthCoverage);
            }
        }
    }

    // `[postdepthcoverage]` only lowers to an execution mode on the Khronos targets (SPIR-V and
    // GLSL). On any other target the decoration is silently dropped, which would leave a shader
    // that reads `SV_Coverage` running with ordinary pre-depth coverage — a different result with
    // no compile-time signal. Warn so that mismatch is visible rather than silent.
    void checkPostDepthCoverageDecoration(IRPostDepthCoverageDecoration* decoration)
    {
        if (isKhronosTarget(m_target))
            return;
        m_sink->diagnose(Diagnostics::PostDepthCoverageTargetNotSupported{
            .target = String(TypeTextUtil::getCompileTargetName(SlangCompileTarget(m_target))),
            .location = decoration->sourceLoc});
    }

    void checkOutputTopologyDecoration(IROutputTopologyDecoration* decoration, Stage stage)
    {
        const auto outputTopologyType = OutputTopologyType(decoration->getTopologyType());
        if (stage == Stage::Domain || stage == Stage::Hull)
        {
            if (outputTopologyType != OutputTopologyType::Point &&
                outputTopologyType != OutputTopologyType::Line &&
                outputTopologyType != OutputTopologyType::TriangleCW &&
                outputTopologyType != OutputTopologyType::TriangleCCW)
            {
                diagnoseInvalidStageOutputTopology(
                    decoration,
                    stage,
                    "'point', 'line', 'triangle_cw', 'triangle_ccw'");
            }
            return;
        }

        if (stage == Stage::Mesh)
        {
            if (isTargetSPIRV())
            {
                if (outputTopologyType != OutputTopologyType::Point &&
                    outputTopologyType != OutputTopologyType::Line &&
                    outputTopologyType != OutputTopologyType::Triangle)
                {
                    diagnoseInvalidMeshStageOutputTopology(
                        decoration,
                        "'point', 'line', 'triangle'");
                }
            }
            else
            {
                SLANG_UNEXPECTED("Invalid compilation target for mesh stage");
            }
        }
    }

    void diagnoseInvalidStageOutputTopology(
        IROutputTopologyDecoration* decoration,
        Stage stage,
        String validTopologies)
    {
        auto stageName = getStageName(stage);
        m_sink->diagnose(Diagnostics::InvalidStageOutputTopology{
            .topology = String(decoration->getTopology()->getStringSlice()),
            .stage = String(stageName ? stageName : "unknown"),
            .validTopologies = validTopologies,
            .location = decoration->sourceLoc});
    }

    void diagnoseInvalidMeshStageOutputTopology(
        IROutputTopologyDecoration* decoration,
        String validTopologies)
    {
        m_sink->diagnose(Diagnostics::InvalidMeshStageOutputTopology{
            .topology = String(decoration->getTopology()->getStringSlice()),
            .target = String(TypeTextUtil::getCompileTargetName(SlangCompileTarget(m_target))),
            .validTopologies = validTopologies,
            .location = decoration->sourceLoc});
    }

    bool isTargetSPIRV() const
    {
        return m_target == CodeGenTarget::SPIRV || m_target == CodeGenTarget::SPIRVAssembly;
    }

    IRModule* m_module;
    const CodeGenTarget m_target;
    DiagnosticSink* m_sink;
};

void checkEntryPointDecorations(IRModule* module, CodeGenTarget target, DiagnosticSink* sink)
{
    CheckEntryPointDecorationsContext(module, target, sink).check();
}

OutputTopologyType convertOutputTopologyStringToEnum(String rawOutputTopology)
{
    auto name = rawOutputTopology.toLower();

    OutputTopologyType outputTopologyType = OutputTopologyType::Unknown;

#define CASE(ID, NAME)                               \
    if (name == String(#NAME).toLower())             \
    {                                                \
        outputTopologyType = OutputTopologyType::ID; \
    }                                                \
    else

    OUTPUT_TOPOLOGY_TYPES(CASE)
#undef CASE
    {
        outputTopologyType = OutputTopologyType::Unknown;
        // no match
    }
    return outputTopologyType;
}

} // namespace Slang
