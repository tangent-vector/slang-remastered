//TEST:SIMPLE(filecheck=CHECK,exit-code=2): -target spirv -entry computeMain -stage compute

import this_file_does_not_exist;

import empty;


//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0], stride=16):out
param outputBuffer : RWStructuredBuffer<int>;

// The error must be attributed to the missing file, not to the import that follows it.
// CHECK: error[E00001]: cannot open file 'this_file_does_not_exist.slang'
// CHECK-NOT: cannot open file 'empty.slang'

[shader("compute")]
[numthreads(4, 4, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var index : int = int(dispatchThreadID.x);
    outputBuffer[index] = index;
}

