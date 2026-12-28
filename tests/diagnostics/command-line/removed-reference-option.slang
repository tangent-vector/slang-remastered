// removed-reference-option.slang

// The compiler no longer has the option `-r`, which named a precompiled module or a library
// for the compilation to reference. This test establishes that the compiler reports the option
// as an unknown command-line option, as `unknown-option.slang` establishes for a name that was
// never an option:

//TEST:SIMPLE(diag=REFERENCE,exit-code=1):-r module.slang-module
//REFERENCE: unknown command-line option '-r'
