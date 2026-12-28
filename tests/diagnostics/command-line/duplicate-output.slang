// duplicate-output.slang

//TEST:SIMPLE(diag=CHECK,exit-code=1):-entry main -stage compute -o myKernel.spv -o myKernel.spv
//CHECK: multiple output paths have been specified entry point 'main' on target 'spirv'
