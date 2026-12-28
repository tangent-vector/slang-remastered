// removed-pass-through-option.slang

// The compiler no longer has pass-through mode, which handed the input to a downstream compiler
// in place of compiling it. This test establishes that the compiler reports the option of that
// mode as an unknown command-line option, as `unknown-option.slang` establishes for a name that
// was never an option:

//TEST:SIMPLE(diag=PASS_THROUGH,exit-code=1):-pass-through glslang
//PASS_THROUGH: unknown command-line option '-pass-through'
