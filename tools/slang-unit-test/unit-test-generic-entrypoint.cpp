// unit-test-generic-entrypoint.cpp

#include "core/slang-io.h"
#include "core/slang-process.h"
#include "core/slang-string-util.h"
#include "slang-com-ptr.h"
#include "slang.h"
#include "unit-test/slang-unit-test.h"

#include <condition_variable>
#include <mutex>
#include <stdio.h>
#include <stdlib.h>
#include <thread>

using namespace Slang;

namespace
{

static int _getParallelGenericEntryPointIterationCount()
{
    // Keep the default below the Windows Debug test-server RPC timeout on slower CI machines.
    // Developers can raise this with SLANG_PARALLEL_GENERIC_ENTRYPOINT_ITERATIONS when they need a
    // longer local stress run.
    static constexpr int kDefaultIterationCount = 10;

    const char* envValue = getenv("SLANG_PARALLEL_GENERIC_ENTRYPOINT_ITERATIONS");
    if (!envValue || !envValue[0])
        return kDefaultIterationCount;

    int iterationCount = atoi(envValue);
    return iterationCount > 0 ? iterationCount : kDefaultIterationCount;
}

struct ParallelThreadGate
{
    void arriveAndWait(int threadCount)
    {
        // Start every worker from the same point so the test reliably hits the backend race
        // window that the production locks are meant to cover.
        std::unique_lock<std::mutex> lock(mutex);
        readyCount++;
        if (readyCount == threadCount)
            condition.notify_all();
        condition.wait(lock, [&]() { return shouldStart; });
    }

    void releaseWhenReady(int threadCount)
    {
        // Do not release the workers until every thread is queued, or the contention window for
        // getEntryPointCode() becomes too small to exercise the fix.
        std::unique_lock<std::mutex> lock(mutex);
        condition.wait(lock, [&]() { return readyCount == threadCount; });
        shouldStart = true;
        condition.notify_all();
    }

    std::mutex mutex;
    std::condition_variable condition;
    int readyCount = 0;
    bool shouldStart = false;
};

static String _blobToString(slang::IBlob* blob)
{
    if (!blob)
        return String();
    return String(UnownedStringSlice((const char*)blob->getBufferPointer(), blob->getBufferSize()));
}

struct ParallelThreadResult
{
    SlangResult specializeResult = SLANG_OK;
    SlangResult composeResult = SLANG_OK;
    SlangResult linkResult = SLANG_OK;
    SlangResult codeResult = SLANG_OK;
    String diagnostics;
    String code;
};

enum class ParallelGenericEntryPointBackend
{
    SPIRV,
};

struct ParallelGenericEntryPointTarget
{
    const char* name;
    ParallelGenericEntryPointBackend backend;
    SlangCompileTarget format;
    const char* profileName;
};

static void _initializeTargetDesc(
    slang::IGlobalSession* globalSession,
    const ParallelGenericEntryPointTarget& target,
    slang::TargetDesc& outTargetDesc)
{
    outTargetDesc = {};
    outTargetDesc.format = target.format;
    if (target.profileName)
        outTargetDesc.profile = globalSession->findProfile(target.profileName);
}

static void _verifyParallelGenericEntryPointCode(
    const ParallelGenericEntryPointTarget& target,
    const String& code,
    int specializationValue)
{
    const int emittedValue = specializationValue * 100 + 7;

    UnownedStringSlice codeSlice(code.getUnownedSlice());

    StringBuilder expectedLiteral;
    expectedLiteral << emittedValue;
    SLANG_CHECK_ABORT(codeSlice.indexOf(expectedLiteral.getUnownedSlice()) != -1);

    switch (target.backend)
    {
    case ParallelGenericEntryPointBackend::SPIRV:
        {
            StringBuilder expectedExecutionMode;
            expectedExecutionMode << "OpExecutionMode %computeMain LocalSize "
                                  << specializationValue << " 1 1";
            SLANG_CHECK_ABORT(
                codeSlice.indexOf(toSlice("OpEntryPoint GLCompute %computeMain")) != -1);
            SLANG_CHECK_ABORT(codeSlice.indexOf(expectedExecutionMode.getUnownedSlice()) != -1);
            SLANG_CHECK_ABORT(codeSlice.indexOf(toSlice("OpConstant %int")) != -1);
            break;
        }
    }
}

static void _runParallelGenericEntryPointCompileForTarget(
    slang::IGlobalSession* globalSession,
    const ParallelGenericEntryPointTarget& target,
    int iterationCount)
{
    static constexpr int kThreadCount = 20;

    const char* userSourceBody = R"(
        RWStructuredBuffer<int> outputBuffer;

        [shader("compute")]
        [numthreads(x, 1, 1)]
        void computeMain<int x>(uint3 tid : SV_DispatchThreadID)
        {
            outputBuffer[tid.x] = x * 100 + 7;
        }
        )";

    slang::TargetDesc targetDesc = {};
    _initializeTargetDesc(globalSession, target, targetDesc);

    slang::SessionDesc sessionDesc = {};
    sessionDesc.targetCount = 1;
    sessionDesc.targets = &targetDesc;

    ComPtr<slang::ISession> session;
    SLANG_CHECK_ABORT(globalSession->createSession(sessionDesc, session.writeRef()) == SLANG_OK);

    ComPtr<slang::IBlob> diagnosticBlob;
    auto module = session->loadModuleFromSourceString(
        "m",
        "m.slang",
        userSourceBody,
        diagnosticBlob.writeRef());
    if (!module && diagnosticBlob)
    {
        fprintf(
            stderr,
            "parallelGenericEntryPointCompile target %s module diagnostics:\n%s\n",
            target.name,
            (const char*)diagnosticBlob->getBufferPointer());
    }
    SLANG_CHECK_ABORT(module != nullptr);

    ComPtr<slang::IEntryPoint> entryPoint;
    module->findAndCheckEntryPoint(
        "computeMain",
        SLANG_STAGE_COMPUTE,
        entryPoint.writeRef(),
        diagnosticBlob.writeRef());
    if (!entryPoint && diagnosticBlob)
    {
        fprintf(
            stderr,
            "parallelGenericEntryPointCompile target %s entry point diagnostics:\n%s\n",
            target.name,
            (const char*)diagnosticBlob->getBufferPointer());
    }
    SLANG_CHECK_ABORT(entryPoint != nullptr);

    for (int iterationIndex = 0; iterationIndex < iterationCount; ++iterationIndex)
    {
        ParallelThreadGate gate;
        ParallelThreadResult results[kThreadCount];
        std::thread threads[kThreadCount];

        for (int threadIndex = 0; threadIndex < kThreadCount; ++threadIndex)
        {
            threads[threadIndex] = std::thread(
                [&, threadIndex]()
                {
                    const int specializationValue = threadIndex + 1;

                    ComPtr<slang::IBlob> diagnostics;
                    StringBuilder specializationExprBuilder;
                    specializationExprBuilder << specializationValue;
                    String specializationExpr = specializationExprBuilder;
                    slang::SpecializationArg arg =
                        slang::SpecializationArg::fromExpr(specializationExpr.getBuffer());

                    ComPtr<slang::IComponentType> specializedEntryPoint;
                    results[threadIndex].specializeResult = entryPoint->specialize(
                        &arg,
                        1,
                        specializedEntryPoint.writeRef(),
                        diagnostics.writeRef());
                    if (SLANG_FAILED(results[threadIndex].specializeResult))
                        results[threadIndex].diagnostics = _blobToString(diagnostics);

                    ComPtr<slang::IComponentType> composedProgram;
                    if (SLANG_SUCCEEDED(results[threadIndex].specializeResult))
                    {
                        slang::IComponentType* componentTypes[] = {
                            module,
                            specializedEntryPoint.get()};
                        results[threadIndex].composeResult = session->createCompositeComponentType(
                            componentTypes,
                            2,
                            composedProgram.writeRef(),
                            diagnostics.writeRef());
                        if (SLANG_FAILED(results[threadIndex].composeResult))
                            results[threadIndex].diagnostics = _blobToString(diagnostics);
                    }

                    ComPtr<slang::IComponentType> linkedProgram;
                    if (SLANG_SUCCEEDED(results[threadIndex].composeResult))
                    {
                        results[threadIndex].linkResult =
                            composedProgram->link(linkedProgram.writeRef(), diagnostics.writeRef());
                        if (SLANG_FAILED(results[threadIndex].linkResult))
                            results[threadIndex].diagnostics = _blobToString(diagnostics);
                    }

                    gate.arriveAndWait(kThreadCount);

                    if (SLANG_SUCCEEDED(results[threadIndex].linkResult))
                    {
                        ComPtr<slang::IBlob> codeBlob;
                        results[threadIndex].codeResult = linkedProgram->getEntryPointCode(
                            0,
                            0,
                            codeBlob.writeRef(),
                            diagnostics.writeRef());
                        if (SLANG_FAILED(results[threadIndex].codeResult))
                        {
                            results[threadIndex].diagnostics = _blobToString(diagnostics);
                        }
                        else
                        {
                            results[threadIndex].code = _blobToString(codeBlob);
                        }
                    }
                });
        }

        gate.releaseWhenReady(kThreadCount);

        for (auto& thread : threads)
            thread.join();

        for (int threadIndex = 0; threadIndex < kThreadCount; ++threadIndex)
        {
            if (results[threadIndex].diagnostics.getLength())
            {
                fprintf(
                    stderr,
                    "parallelGenericEntryPointCompile target %s iteration %d thread %d "
                    "diagnostics:\n%s\n",
                    target.name,
                    iterationIndex,
                    threadIndex,
                    results[threadIndex].diagnostics.getBuffer());
            }

            SLANG_CHECK_ABORT(SLANG_SUCCEEDED(results[threadIndex].specializeResult));
            SLANG_CHECK_ABORT(SLANG_SUCCEEDED(results[threadIndex].composeResult));
            SLANG_CHECK_ABORT(SLANG_SUCCEEDED(results[threadIndex].linkResult));
            SLANG_CHECK_ABORT(SLANG_SUCCEEDED(results[threadIndex].codeResult));
            SLANG_CHECK_ABORT(results[threadIndex].code.getLength() != 0);

            _verifyParallelGenericEntryPointCode(
                target,
                results[threadIndex].code,
                threadIndex + 1);
        }

        for (int ii = 0; ii < kThreadCount; ++ii)
        {
            for (int jj = ii + 1; jj < kThreadCount; ++jj)
            {
                SLANG_CHECK_ABORT(results[ii].code != results[jj].code);
            }
        }
    }
}

} // namespace

// Test that the requirements of one specialization of a generic entry point do not appear among
// the execution modes of another specialization.

SLANG_UNIT_TEST(genericEntryPointSpecializationExecutionModes, NoRenderApi)
{
    const char* source = R"(
        [require(spvShader64BitIndexingEXT)]
        struct NeedsIndexing { uint value; }
        struct Plain { uint value; }

        [shader("compute")]
        [numthreads(1, 1, 1)]
        void genericMain<T>() {}
        )";

    ComPtr<slang::IGlobalSession> globalSession;
    SLANG_CHECK_ABORT(
        slang_createGlobalSession(SLANG_API_VERSION, globalSession.writeRef()) == SLANG_OK);

    const char* selections[] = {"genericMain<NeedsIndexing>", "genericMain<Plain>"};
    const char* exportedNames[] = {"indexingMain", "plainMain"};
    for (Index firstSelection = 0; firstSelection < 2; firstSelection++)
    {
        slang::TargetDesc targetDesc = {};
        targetDesc.format = SLANG_SPIRV_ASM;
        targetDesc.profile = globalSession->findProfile("spirv_1_5");
        slang::SessionDesc sessionDesc = {};
        sessionDesc.targetCount = 1;
        sessionDesc.targets = &targetDesc;
        ComPtr<slang::ISession> session;
        SLANG_CHECK_ABORT(
            globalSession->createSession(sessionDesc, session.writeRef()) == SLANG_OK);

        // Select both specializations before lowering the shared generic function body, as
        // slangc does. Loading a module first would miss capability leakage during source lowering.
        ComPtr<slang::ICompileRequest> request;
        SLANG_ALLOW_DEPRECATED_BEGIN
        SLANG_CHECK_ABORT(SLANG_SUCCEEDED(session->createCompileRequest(request.writeRef())));
        int translationUnit = request->addTranslationUnit(
            SLANG_SOURCE_LANGUAGE_SLANG,
            "specializationExecutionModes");
        request->addTranslationUnitSourceString(
            translationUnit,
            "specializationExecutionModes.slang",
            source);
        for (Index i = 0; i < 2; i++)
        {
            Index selectionIndex = (firstSelection + i) % 2;
            SLANG_CHECK_ABORT(
                request->addEntryPoint(
                    translationUnit,
                    selections[selectionIndex],
                    SLANG_STAGE_COMPUTE) == i);
        }
        request->setCompileFlags(SLANG_COMPILE_FLAG_NO_CODEGEN);
        SLANG_CHECK_ABORT(SLANG_SUCCEEDED(request->compile()));
        SLANG_ALLOW_DEPRECATED_END

        // SPIR-V requires distinct exported names for entry points with the same stage. Rename
        // the selected components before emitting them together, preserving their original order.
        ComPtr<slang::IModule> module;
        SLANG_CHECK_ABORT(SLANG_SUCCEEDED(request->getModule(translationUnit, module.writeRef())));
        ComPtr<slang::IComponentType> entries[2];
        for (Index i = 0; i < 2; i++)
        {
            Index selectionIndex = (firstSelection + i) % 2;
            ComPtr<slang::IComponentType> entry;
            SLANG_CHECK_ABORT(SLANG_SUCCEEDED(request->getEntryPoint(i, entry.writeRef())));
            SLANG_CHECK_ABORT(SLANG_SUCCEEDED(
                entry->renameEntryPoint(exportedNames[selectionIndex], entries[i].writeRef())));
        }

        ComPtr<slang::IBlob> diagnostics;
        slang::IComponentType* components[] = {module.get(), entries[0].get(), entries[1].get()};
        ComPtr<slang::IComponentType> composite;
        SLANG_CHECK_ABORT(SLANG_SUCCEEDED(session->createCompositeComponentType(
            components,
            SLANG_COUNT_OF(components),
            composite.writeRef(),
            diagnostics.writeRef())));
        ComPtr<slang::IComponentType> program;
        SLANG_CHECK_ABORT(
            SLANG_SUCCEEDED(composite->link(program.writeRef(), diagnostics.writeRef())));
        ComPtr<slang::IBlob> code;
        SLANG_CHECK_ABORT(
            SLANG_SUCCEEDED(program->getTargetCode(0, code.writeRef(), diagnostics.writeRef())));
        SLANG_CHECK_ABORT(code != nullptr);

        // Find the emitted function IDs by exported name, independently of disassembler naming.
        String output = _blobToString(code);
        List<UnownedStringSlice> lines;
        StringUtil::calcLines(output.getUnownedSlice(), lines);
        String indexingId;
        String plainId;
        Index entryCount = 0;
        for (auto line : lines)
        {
            List<UnownedStringSlice> operands;
            StringUtil::splitOnWhitespace(line, operands);
            if (operands.getCount() < 4 || operands[0] != toSlice("OpEntryPoint"))
                continue;
            SLANG_CHECK(operands[1] == toSlice("GLCompute"));
            if (operands[3] == toSlice("\"indexingMain\""))
                indexingId = operands[2];
            if (operands[3] == toSlice("\"plainMain\""))
                plainId = operands[2];
            entryCount++;
        }
        SLANG_CHECK(entryCount == 2);
        SLANG_CHECK_ABORT(indexingId.getLength() != 0);
        SLANG_CHECK_ABORT(plainId.getLength() != 0);
        SLANG_CHECK(indexingId != plainId);

        StringBuilder indexingMode;
        indexingMode << "OpExecutionMode " << indexingId << " Shader64BitIndexingEXT";
        StringBuilder plainMode;
        plainMode << "OpExecutionMode " << plainId << " Shader64BitIndexingEXT";
        SLANG_CHECK(output.getUnownedSlice().indexOf(indexingMode.getUnownedSlice()) != -1);
        SLANG_CHECK(output.getUnownedSlice().indexOf(plainMode.getUnownedSlice()) == -1);
    }
}

SLANG_UNIT_TEST(parallelGenericEntryPointCompile, NoRenderApi)
{
    const int iterationCount = _getParallelGenericEntryPointIterationCount();

    ComPtr<slang::IGlobalSession> globalSession;
    SLANG_CHECK_ABORT(
        slang_createGlobalSession(SLANG_API_VERSION, globalSession.writeRef()) == SLANG_OK);

    const ParallelGenericEntryPointTarget targets[] = {
        {"spirv", ParallelGenericEntryPointBackend::SPIRV, SLANG_SPIRV_ASM, "spirv_1_5"},
    };

    for (const auto& target : targets)
    {
        _runParallelGenericEntryPointCompileForTarget(globalSession, target, iterationCount);
    }
}
