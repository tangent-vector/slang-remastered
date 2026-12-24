// removed-vm-target.slang

// The compiler no longer has the bytecode virtual machine. This test establishes that the
// compiler reports each name of that code generation target as unknown, as
// `unknown-codegen-target.slang` establishes for a name that was never a target:

//TEST:SIMPLE(diag=SLANGVM,exit-code=1):-target slangvm
//SLANGVM: unknown code generation target 'slangvm'

//TEST:SIMPLE(diag=SLANG_VM,exit-code=1):-target slang-vm
//SLANG_VM: unknown code generation target 'slang-vm'
