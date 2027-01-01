//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

module test;

import incmod;

// shader-slang/slang#11443: the re-export filter keeps a module's own `__include`d
// `FileDecl` children visible through `import` (the FileDecl-preserve half of the
// fix). `includedHelper` is declared in incmod's `__include`d file, so importing
// incmod must keep it visible here. Guards against weakening the filter so it drops
// the module's own included files.
//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var tid : int = dispatchThreadID.x;
    outputBuffer[tid] = includedHelper(40);
    // CHECK: 42
}
