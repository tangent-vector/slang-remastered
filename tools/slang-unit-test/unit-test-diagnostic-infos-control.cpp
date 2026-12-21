// unit-test-diagnostic-infos-control.cpp
//
// `unit-test-diagnostic-infos.cpp` checks that it does not include
// `slang/ast/slang-ast-support-types.h`. It does so by testing that the macro
// `SLANG_AST_NODE_VIRTUAL_CALL`, which that header defines, is not defined.
// That check would hold in every file, and so would check nothing, if the
// header stopped defining the macro.
//
// This file is the control for that check. It includes the header, and it
// fails to compile when the macro is then not defined. A change that makes
// this file fail to compile must give both files another macro to test for.

#include "slang/ast/slang-ast-support-types.h"

#ifndef SLANG_AST_NODE_VIRTUAL_CALL
#error "slang/ast/slang-ast-support-types.h does not define SLANG_AST_NODE_VIRTUAL_CALL"
#endif
