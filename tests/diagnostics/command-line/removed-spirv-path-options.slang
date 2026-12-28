// removed-spirv-path-options.slang

// The compiler always emits SPIR-V directly, so it no longer has the options that chose between
// that path and the path through GLSL. This test establishes that the compiler reports each of
// those options as an unknown command-line option, as `unknown-option.slang` establishes for a
// name that was never an option:

//TEST:SIMPLE(diag=VIA_GLSL,exit-code=1):-emit-spirv-via-glsl
//VIA_GLSL: unknown command-line option '-emit-spirv-via-glsl'

//TEST:SIMPLE(diag=DIRECTLY,exit-code=1):-emit-spirv-directly
//DIRECTLY: unknown command-line option '-emit-spirv-directly'
