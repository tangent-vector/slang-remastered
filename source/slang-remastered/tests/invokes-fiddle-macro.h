// invokes-fiddle-macro.h
#pragma once

//
// This file is the input of the test `slang-remastered-fiddle-rejects-macro`, which
// `../CMakeLists.txt` registers, and no target compiles it.
//
// The declaration below is marked with the macro that the `slang-fiddle` tool looks for
// when it parses C++ declarations. The test checks that the tool reports an error for
// the macro when the tool runs with `--templates-only`, the option with which the build
// generates code for the remastered front end.
//

FIDDLE()
struct MarkedStruct
{
};
