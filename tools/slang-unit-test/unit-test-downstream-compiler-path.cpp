#include "core/slang-platform.h"
#include "slang-com-ptr.h"
#include "slang.h"
#include "unit-test/slang-unit-test.h"

using namespace Slang;

// Recovering the loaded compiler's path is a pure metadata query, so this runs without a GPU: it
// only needs the downstream shared library to load, not a device. Availability of any given
// pass-through varies by machine, so the glslang case below is gated the same way the codegen
// tests gate their pass-throughs.
SLANG_UNIT_TEST(getDownstreamCompilerPath, NoRenderApi)
{
    slang::IGlobalSession* globalSession = unitTestContext->slangGlobalSession;

    // NONE is not a real compiler, so it is rejected before any discovery.
    {
        ComPtr<ISlangBlob> path;
        SLANG_CHECK(
            globalSession->getDownstreamCompilerPath(SLANG_PASS_THROUGH_NONE, path.writeRef()) ==
            SLANG_E_NOT_FOUND);
    }

    // An out-of-range pass-through value must be rejected at the boundary, not used to index the
    // per-type compiler arrays.
    {
        ComPtr<ISlangBlob> path;
        SLANG_CHECK(
            globalSession->getDownstreamCompilerPath(
                SlangPassThrough(SLANG_PASS_THROUGH_COUNT_OF),
                path.writeRef()) == SLANG_E_NOT_FOUND);
    }

    // glslang is a bundled, GPU-independent shared library that loads on CI runners without a
    // device. When loadable, its path must be recoverable (SLANG_OK + non-empty), exercising the
    // shared-library recovery path for a compiler that reports no numeric version. We also
    // reload the returned path and confirm a glslang compile entry point resolves from it,
    // proving it is the real loadable library and not just a string.
    if (SLANG_SUCCEEDED(globalSession->checkPassThroughSupport(SLANG_PASS_THROUGH_GLSLANG)))
    {
        ComPtr<ISlangBlob> glslangPath;
        SLANG_CHECK(
            globalSession->getDownstreamCompilerPath(
                SLANG_PASS_THROUGH_GLSLANG,
                glslangPath.writeRef()) == SLANG_OK);
        SLANG_CHECK_ABORT(
            glslangPath != nullptr); // abort rather than deref null below on regression
        SLANG_CHECK(glslangPath->getBufferSize() > 0);

        const char* glslangPathStr = static_cast<const char*>(glslangPath->getBufferPointer());
        SharedLibrary::Handle handle = nullptr;
        SLANG_CHECK(SLANG_SUCCEEDED(SharedLibrary::loadWithPlatformPath(glslangPathStr, handle)));
        if (handle)
        {
            // The glslang downstream binds to whichever compile entry point the library exposes,
            // trying glslang_compile then the versioned glslang_compile_1_1/_1_2/_1_3
            // (slang-glslang-compiler.cpp init). At least one must resolve from the returned
            // library; requiring the unversioned name alone would wrongly reject a versioned-only
            // build, so accept any of them.
            const bool anyCompileSymbol =
                SharedLibrary::findSymbolAddressByName(handle, "glslang_compile") != nullptr ||
                SharedLibrary::findSymbolAddressByName(handle, "glslang_compile_1_1") != nullptr ||
                SharedLibrary::findSymbolAddressByName(handle, "glslang_compile_1_2") != nullptr ||
                SharedLibrary::findSymbolAddressByName(handle, "glslang_compile_1_3") != nullptr;
            SLANG_CHECK(anyCompileSymbol);
            // Both link callers treat a missing `glslang_freeLinkResult` as an older library and
            // skip the free, so dropping the export would silently bring back the link-result leak.
            SLANG_CHECK(
                SharedLibrary::findSymbolAddressByName(handle, "glslang_linkSPIRV") != nullptr);
            SLANG_CHECK(
                SharedLibrary::findSymbolAddressByName(handle, "glslang_freeLinkResult") !=
                nullptr);
            SharedLibrary::unload(handle);
        }
    }
}
