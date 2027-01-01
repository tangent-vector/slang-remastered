//TEST:SIMPLE(filecheck=CHECK):
module mymodule;

// This tests the issue described here: https://github.com/shader-slang/slang/issues/5995

//CHECK: implementing directive contains file extension in module name 'mymodule.slang'
include "implementing-with-ext";

func moduleFunction() -> int { return 0; }
