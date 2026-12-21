// removed-repro-options.slang

// The compiler no longer has the repro feature. This test establishes that the compiler
// reports each option of that feature as an unknown command-line option, as
// `unknown-option.slang` establishes for a name that was never an option:

//TEST:SIMPLE(diag=DUMP_REPRO,exit-code=1):-dump-repro
//DUMP_REPRO: unknown command-line option '-dump-repro'

//TEST:SIMPLE(diag=DUMP_REPRO_ON_ERROR,exit-code=1):-dump-repro-on-error
//DUMP_REPRO_ON_ERROR: unknown command-line option '-dump-repro-on-error'

//TEST:SIMPLE(diag=EXTRACT_REPRO,exit-code=1):-extract-repro
//EXTRACT_REPRO: unknown command-line option '-extract-repro'

//TEST:SIMPLE(diag=LOAD_REPRO,exit-code=1):-load-repro
//LOAD_REPRO: unknown command-line option '-load-repro'

//TEST:SIMPLE(diag=LOAD_REPRO_DIRECTORY,exit-code=1):-load-repro-directory
//LOAD_REPRO_DIRECTORY: unknown command-line option '-load-repro-directory'

//TEST:SIMPLE(diag=REPRO_FALLBACK_DIRECTORY,exit-code=1):-repro-fallback-directory
//REPRO_FALLBACK_DIRECTORY: unknown command-line option '-repro-fallback-directory'

//TEST:SIMPLE(diag=REPRO_FILE_SYSTEM,exit-code=1):-repro-file-system
//REPRO_FILE_SYSTEM: unknown command-line option '-repro-file-system'
