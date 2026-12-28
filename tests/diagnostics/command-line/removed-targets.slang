// removed-targets.slang

// The compiler generates code for SPIR-V and, through LLVM, for the host. This test establishes
// that the compiler reports the name of a code generation target that it no longer has as
// unknown, as `unknown-codegen-target.slang` establishes for a name that was never a target.
// The names below include one for each kind of target that the compiler had:

//TEST:SIMPLE(diag=HLSL,exit-code=1):-target hlsl
//HLSL: unknown code generation target 'hlsl'

//TEST:SIMPLE(diag=DXBC,exit-code=1):-target dxbc
//DXBC: unknown code generation target 'dxbc'

//TEST:SIMPLE(diag=DXIL,exit-code=1):-target dxil
//DXIL: unknown code generation target 'dxil'

//TEST:SIMPLE(diag=GLSL,exit-code=1):-target glsl
//GLSL: unknown code generation target 'glsl'

//TEST:SIMPLE(diag=METAL,exit-code=1):-target metal
//METAL: unknown code generation target 'metal'

//TEST:SIMPLE(diag=METALLIB,exit-code=1):-target metallib
//METALLIB: unknown code generation target 'metallib'

//TEST:SIMPLE(diag=WGSL,exit-code=1):-target wgsl
//WGSL: unknown code generation target 'wgsl'

//TEST:SIMPLE(diag=C,exit-code=1):-target c
//C: unknown code generation target 'c'

//TEST:SIMPLE(diag=CPP,exit-code=1):-target cpp
//CPP: unknown code generation target 'cpp'

//TEST:SIMPLE(diag=EXE,exit-code=1):-target exe
//EXE: unknown code generation target 'exe'

//TEST:SIMPLE(diag=SHAREDLIB,exit-code=1):-target sharedlib
//SHAREDLIB: unknown code generation target 'sharedlib'

//TEST:SIMPLE(diag=CALLABLE,exit-code=1):-target callable
//CALLABLE: unknown code generation target 'callable'

//TEST:SIMPLE(diag=CUDA,exit-code=1):-target cuda
//CUDA: unknown code generation target 'cuda'

//TEST:SIMPLE(diag=PTX,exit-code=1):-target ptx
//PTX: unknown code generation target 'ptx'
