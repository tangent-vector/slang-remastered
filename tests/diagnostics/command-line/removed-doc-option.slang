// removed-doc-option.slang

// The compiler no longer has the documentation generator. This test establishes that the
// compiler reports the option of that feature as an unknown command-line option, as
// `unknown-option.slang` establishes for a name that was never an option:

//TEST:SIMPLE(diag=DOC,exit-code=1):-doc
//DOC: unknown command-line option '-doc'
