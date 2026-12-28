// removed-dx-layout-option.slang

// The compiler lays out a buffer for SPIR-V by the std140 and std430 rules, the scalar rules or
// the rules of C, so it no longer has the option that chose the member packing rules of FXC.
// This test establishes that the compiler reports that option as an unknown command-line
// option, as `unknown-option.slang` establishes for a name that was never an option:

//TEST:SIMPLE(diag=CHECK,exit-code=1):-fvk-use-dx-layout
//CHECK: unknown command-line option '-fvk-use-dx-layout'
