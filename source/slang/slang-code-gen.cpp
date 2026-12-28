// slang-code-gen.cpp
#include "slang-code-gen.h"

#include "compiler-core/slang-slice-allocator.h"
#include "core/slang-type-convert-util.h"
#include "core/slang-type-text-util.h"
#include "slang-compiler.h"
#include "slang-rich-diagnostics.h"

// TODO: The "artifact" system is a scourge.
#include "compiler-core/slang-artifact-desc-util.h"
#include "compiler-core/slang-artifact-impl.h"
#include "compiler-core/slang-artifact-util.h"
#include "slang-artifact-output-util.h"

namespace Slang
{

SlangResult CodeGenContext::emitPrecompiledDownstreamIR(ComPtr<IArtifact>& outArtifact)
{
    return _emitEntryPoints(outArtifact);
}

SlangResult emitSPIRVForEntryPointsDirectly(
    CodeGenContext* codeGenContext,
    ComPtr<IArtifact>& outArtifact);

SlangResult emitLLVMForEntryPoints(CodeGenContext* codeGenContext, ComPtr<IArtifact>& outArtifact);

IArtifact* getSeparateDbgArtifact(IArtifact* artifact)
{
    if (!artifact)
        return nullptr;

    // The first associated artifact of kind ObjectCode and SPIRV payload should be the debug
    // artifact.
    for (auto* associated : artifact->getAssociated())
    {
        auto desc = associated->getDesc();
        if (desc.kind == ArtifactKind::ObjectCode && desc.payload == ArtifactPayload::SPIRV)
            return associated;
    }

    return nullptr;
}

/// Function to simplify the logic around emitting, and dissassembling
SlangResult CodeGenContext::_emitEntryPoints(ComPtr<IArtifact>& outArtifact)
{
    auto target = getTargetFormat();
    switch (target)
    {
    case CodeGenTarget::SPIRVAssembly:
        {
            // First compile to the binary format that the assembly spells out.
            CodeGenContext intermediateContext(this, CodeGenTarget::SPIRV);

            ComPtr<IArtifact> intermediateArtifact;

            SLANG_RETURN_ON_FAIL(intermediateContext._emitEntryPoints(intermediateArtifact));
            intermediateContext.maybeDumpIntermediate(intermediateArtifact);

            // Then disassemble the intermediate binary result to get the desired output
            // Output the disassemble
            ComPtr<IArtifact> disassemblyArtifact;
            SLANG_RETURN_ON_FAIL(ArtifactOutputUtil::dissassembleWithDownstream(
                getSession(),
                intermediateArtifact,
                getSink(),
                disassemblyArtifact.writeRef()));

            auto debugArtifact = getSeparateDbgArtifact(intermediateArtifact);
            auto coverageMetadata =
                findAssociatedRepresentation<slang::ICoverageTracingMetadata>(intermediateArtifact);
            if (debugArtifact || coverageMetadata)
            {
                // Preserve metadata sidecars when disassembly output still needs
                // them: separate debug info historically used this association,
                // and coverage manifests need the coverage metadata on the
                // final disassembly artifact. Keep separate-debug-only behavior
                // to the historical first metadata artifact; copy all metadata
                // only when coverage needs the coverage-specific association.
                for (auto associated : intermediateArtifact->getAssociated())
                {
                    if (associated->getDesc().payload == ArtifactPayload::Metadata ||
                        associated->getDesc().payload == ArtifactPayload::PostEmitMetadata)
                    {
                        disassemblyArtifact->addAssociated(associated);
                        if (!coverageMetadata)
                            break;
                    }
                }
            }

            // Also disassemble the debug artifact if one exists.
            ComPtr<IArtifact> disassemblyDebugArtifact;
            if (debugArtifact)
            {
                SLANG_RETURN_ON_FAIL(ArtifactOutputUtil::dissassembleWithDownstream(
                    getSession(),
                    debugArtifact,
                    getSink(),
                    disassemblyDebugArtifact.writeRef()));
                disassemblyDebugArtifact->setName(debugArtifact->getName());

                // Attach the disassembled debug artifact alongside the primary disassembly.
                disassemblyArtifact->addAssociated(disassemblyDebugArtifact);
            }

            outArtifact.swap(disassemblyArtifact);
            return SLANG_OK;
        }
    case CodeGenTarget::SPIRV:
        SLANG_RETURN_ON_FAIL(emitSPIRVForEntryPointsDirectly(this, outArtifact));
        return SLANG_OK;
    case CodeGenTarget::HostHostCallable:
    case CodeGenTarget::HostLLVMIR:
    case CodeGenTarget::HostObjectCode:
        SLANG_RETURN_ON_FAIL(emitLLVMForEntryPoints(this, outArtifact));
        return SLANG_OK;
    default:
        break;
    }

    return SLANG_FAIL;
}

// Helper class for recording compile time.
struct CompileTimerRAII
{
    std::chrono::high_resolution_clock::time_point startTime;
    Session* session;
    CompileTimerRAII(Session* inSession)
    {
        startTime = std::chrono::high_resolution_clock::now();
        session = inSession;
    }
    ~CompileTimerRAII()
    {
        double elapsedTime = std::chrono::duration_cast<std::chrono::microseconds>(
                                 std::chrono::high_resolution_clock::now() - startTime)
                                 .count() /
                             1e6;
        session->addTotalCompileTime(elapsedTime);
    }
};

// Do emit logic for a zero or more entry points
SlangResult CodeGenContext::emitEntryPoints(ComPtr<IArtifact>& outArtifact)
{
    CompileTimerRAII recordCompileTime(getSession());

    auto target = getTargetFormat();

    switch (target)
    {
    case CodeGenTarget::SPIRVAssembly:
    case CodeGenTarget::SPIRV:
    case CodeGenTarget::HostHostCallable:
    case CodeGenTarget::HostObjectCode:
    case CodeGenTarget::HostLLVMIR:
        {
            SLANG_RETURN_ON_FAIL(_emitEntryPoints(outArtifact));

            maybeDumpIntermediate(outArtifact);
            return SLANG_OK;
        }
        break;

    case CodeGenTarget::None:
        // The user requested no output
        return SLANG_OK;

        // Note(tfoley): We currently hit this case when compiling the core module
    case CodeGenTarget::Unknown:
        return SLANG_OK;

    default:
        SLANG_UNEXPECTED("unhandled code generation target");
        break;
    }
    return SLANG_FAIL;
}

void CodeGenContext::_dumpIntermediateMaybeWithAssembly(IArtifact* artifact)
{
    _dumpIntermediate(artifact);

    ComPtr<IArtifact> assembly;
    ArtifactOutputUtil::maybeDisassemble(getSession(), artifact, nullptr, assembly);

    if (assembly)
    {
        _dumpIntermediate(assembly);
    }
}

void CodeGenContext::_dumpIntermediate(IArtifact* artifact)
{
    ComPtr<ISlangBlob> blob;
    if (SLANG_FAILED(artifact->loadBlob(ArtifactKeep::No, blob.writeRef())))
    {
        return;
    }
    _dumpIntermediate(artifact->getDesc(), blob->getBufferPointer(), blob->getBufferSize());
}

void CodeGenContext::_dumpIntermediate(const ArtifactDesc& desc, void const* data, size_t size)
{
    // Try to generate a unique ID for the file to dump,
    // even in cases where there might be multiple threads
    // doing compilation.
    //
    // This is primarily a debugging aid, so we don't
    // really need/want to do anything too elaborate

    static std::atomic<uint32_t> counter(0);

    const uint32_t id = ++counter;

    // Just use the counter for the 'base name'
    StringBuilder basename;

    // Add the prefix
    basename << getIntermediateDumpPrefix();

    // Add the id
    basename << int(id);

    // Work out the filename based on the desc and the basename
    StringBuilder filename;
    ArtifactDescUtil::calcNameForDesc(desc, basename.getUnownedSlice(), filename);

    // If didn't produce a filename, use basename with .unknown extension
    if (filename.getLength() == 0)
    {
        filename = basename;
        filename << ".unknown";
    }

    // Write to a file
    ArtifactOutputUtil::writeToFile(desc, data, size, filename);
}

void CodeGenContext::maybeDumpIntermediate(IArtifact* artifact)
{
    if (!shouldDumpIntermediates())
        return;


    _dumpIntermediateMaybeWithAssembly(artifact);
}

IRDumpOptions CodeGenContext::getIRDumpOptions()
{
    if (auto endToEndReq = isEndToEndCompile())
    {
        return endToEndReq->getFrontEndReq()->m_irDumpOptions;
    }
    return IRDumpOptions();
}

bool CodeGenContext::shouldValidateIR()
{
    return getTargetProgram()->getOptionSet().getBoolOption(CompilerOptionName::ValidateIr);
}

bool CodeGenContext::shouldSkipSPIRVValidation()
{
    return getTargetProgram()->getOptionSet().getBoolOption(
        CompilerOptionName::SkipSPIRVValidation);
}

bool CodeGenContext::shouldDumpIR()
{
    return getTargetProgram()->getOptionSet().shouldDumpIR();
}

bool CodeGenContext::shouldSkipDownstreamLinking()
{
    return getTargetProgram()->getOptionSet().getBoolOption(
        CompilerOptionName::SkipDownstreamLinking);
}

bool CodeGenContext::shouldReportCheckpointIntermediates()
{
    return getTargetProgram()->getOptionSet().getBoolOption(
        CompilerOptionName::ReportCheckpointIntermediates);
}

bool CodeGenContext::shouldReportDynamicDispatchSites()
{
    return getTargetProgram()->getOptionSet().getBoolOption(
        CompilerOptionName::ReportDynamicDispatchSites);
}

bool CodeGenContext::shouldTraceCoverage()
{
    return getTargetProgram()->getOptionSet().getBoolOption(CompilerOptionName::TraceCoverage);
}

bool CodeGenContext::shouldTraceAnyCoverage()
{
    auto& optionSet = getTargetProgram()->getOptionSet();
    return optionSet.getBoolOption(CompilerOptionName::TraceCoverage) ||
           optionSet.getBoolOption(CompilerOptionName::TraceFunctionCoverage) ||
           optionSet.getBoolOption(CompilerOptionName::TraceBranchCoverage);
}

bool CodeGenContext::shouldDumpIntermediates()
{
    return getTargetProgram()->getOptionSet().shouldDumpIntermediates();
}

bool CodeGenContext::shouldTrackLiveness()
{
    return getTargetProgram()->getOptionSet().getBoolOption(CompilerOptionName::TrackLiveness);
}

String CodeGenContext::getIntermediateDumpPrefix()
{
    return getTargetProgram()->getOptionSet().getStringOption(
        CompilerOptionName::DumpIntermediatePrefix);
}

bool CodeGenContext::getUseUnknownImageFormatAsDefault()
{
    return getTargetProgram()->getOptionSet().getBoolOption(
        CompilerOptionName::DefaultImageFormatUnknown);
}

bool CodeGenContext::isSpecializationDisabled()
{
    return getTargetProgram()->getOptionSet().getBoolOption(
        CompilerOptionName::DisableSpecialization);
}

} // namespace Slang
