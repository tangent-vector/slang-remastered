// removed-obfuscation-options.slang

// The compiler no longer has the obfuscation feature. This test establishes that the compiler
// reports each option of that feature as an unknown command-line option, as
// `unknown-option.slang` establishes for a name that was never an option:

//TEST:SIMPLE(diag=OBFUSCATE,exit-code=1):-obfuscate
//OBFUSCATE: unknown command-line option '-obfuscate'

//TEST:SIMPLE(diag=DISABLE_SOURCE_MAP,exit-code=1):-disable-source-map
//DISABLE_SOURCE_MAP: unknown command-line option '-disable-source-map'
