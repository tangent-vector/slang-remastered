// unit-test-builtin-arithmetic.cpp
//
// Check that looking up builtin arithmetic interfaces keeps the core module's
// direct members lazy. A fresh session ensures cached results from other tests
// cannot hide eager deserialization.

#include "slang/slang-compiler-api.h"
#include "slang/slang-global-session.h"
#include "slang/slang-module.h"
#include "unit-test/slang-unit-test.h"

using namespace Slang;

SLANG_UNIT_TEST(builtinArithmeticInterfaceLookup, NoRenderApi)
{
    if (!slang_getEmbeddedCoreModule())
    {
        SLANG_IGNORE_TEST;
    }

    // The checks below read the core module's AST, which `slang::IGlobalSession` does not expose,
    // so we convert the global session to the `Session` that implements it.
    SlangGlobalSessionDesc desc = {};
    ComPtr<slang::IGlobalSession> global;
    SLANG_CHECK_ABORT(SLANG_SUCCEEDED(slang_createGlobalSession2(&desc, global.writeRef())));
    ComPtr<Session> session = asInternal(global.get());
    auto core = session->getBuiltinModule(slang::BuiltinModuleName::Core);
    SLANG_CHECK_ABORT(core);
    auto moduleDecl = core->getModuleDecl();
    SLANG_CHECK_ABORT(moduleDecl->isUsingOnDemandDeserializationForDirectMembers());

    // Checking arithmetic on a generic type queries all three interfaces.
    // After these lookups, the core module should still load its direct members on demand.
    auto builder = session->getSharedASTBuilder();
    SLANG_CHECK(builder->getBuiltinIntegerInterfaceType());
    SLANG_CHECK(builder->getBuiltinFloatingPointInterfaceType());
    SLANG_CHECK(builder->getBuiltinLogicalInterfaceType());
    SLANG_CHECK(moduleDecl->isUsingOnDemandDeserializationForDirectMembers());
}
