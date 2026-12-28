// removed-cpu-emit-options.slang

// The compiler generates the code of a host target through LLVM only, so it no longer has the
// options that chose between LLVM and a C++ compiler. This test establishes that the compiler
// reports each of those options as an unknown command-line option, as `unknown-option.slang`
// establishes for a name that was never an option:

//TEST:SIMPLE(diag=VIA_CPP,exit-code=1):-emit-cpu-via-cpp
//VIA_CPP: unknown command-line option '-emit-cpu-via-cpp'

//TEST:SIMPLE(diag=VIA_LLVM,exit-code=1):-emit-cpu-via-llvm
//VIA_LLVM: unknown command-line option '-emit-cpu-via-llvm'
