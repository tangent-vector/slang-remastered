#ifndef SLANG_INTERNAL_H_INCLUDED
#define SLANG_INTERNAL_H_INCLUDED

#include "slang.h"

namespace Slang
{
struct GlobalSessionInternalDesc
{
    bool isBootstrap = false;
};
} // namespace Slang

SLANG_API SlangResult slang_createGlobalSessionImpl(
    const SlangGlobalSessionDesc* desc,
    const Slang::GlobalSessionInternalDesc* internalDesc,
    slang::IGlobalSession** outGlobalSession);

SLANG_API void spSetCommandLineCompilerMode(SlangCompileRequest* request);

/// Get the name of the front end that this library holds.
///
/// Libraries that hold different front ends, in the sense that `slang-front-end.h` defines,
/// can have the same file name. A tool can call this function to find out which of them it
/// has loaded.
///
/// Returns the `name` of the library's `Slang::FrontEndDesc`, such as `legacy`.
///
SLANG_API const char* slang_getFrontEndName();

#endif
