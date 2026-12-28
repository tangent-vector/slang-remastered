// Use FileCheck to check the text printed by the compiler. Tests using diag= automatically
// enable machine-readable output, so they would not exercise Visual Studio formatting.

// Select Visual Studio headers and indented source details.

// VS output stays uncolored even when color is requested afterward.

// VS output also stays uncolored when color is requested first.

// Without a format option, preserve the normal rich diagnostic output.

// The last format option wins: 'default' restores normal output after 'vs'.

// Machine-readable output takes precedence over the requested VS format.

// Machine-readable output still takes precedence when the arguments are reversed.

// Use VS formatting for errors while parsing subsequent command-line options.
//TEST:SIMPLE(filecheck=OPTION,exit-code=1): -diagnostic-format vs -unknown-format-test-option

// Legacy diagnostics also use VS formatting, here for a missing -target argument.
//TEST:SIMPLE(filecheck=LEGACY,exit-code=1): -diagnostic-format vs -target

// Reject unknown format names and report the supported values.
//TEST:SIMPLE(filecheck=INVALID,exit-code=1): -diagnostic-format invalid

// Report a missing argument to -diagnostic-format.
//TEST:SIMPLE(filecheck=MISSING,exit-code=1): -diagnostic-format

// VS: diagnostic-format.slang(10,13): error E30015: undefined identifier
// VS-NEXT: {{^ +}}10 | int value = unknownName;
// VS-NEXT: | ^^^^^^^^^^^ undefined identifier 'unknownName'.
// DEFAULT: error[E30015]: undefined identifier
// DEFAULT: --> diagnostic-format.slang:10:13
// TSV: E30015 error diagnostic-format.slang 10 13
// OPTION: command line: error E00017: unknown command-line option '-unknown-format-test-option'
// LEGACY: error E100001: expected an argument for command-line option '-target'
// INVALID: error[E00062]: unknown value for option '-diagnostic-format'. Valid values are 'default, vs'
// MISSING: expected an argument for command-line option '-diagnostic-format'

#line 10 "diagnostic-format.slang"
int value = unknownName;
