//TEST:REFLECTION(filecheck=CHECK):-stage compute -entry computeMain -target spirv -no-codegen

// CHECK-DAG: "Hello \t\n\0x083 World": -215446506
// CHECK-DAG: "Try another": 900483678

import string_literal_module;

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain(
    [SystemValue("DispatchThreadID")] tid : uint)
{
    var value : int = doSomethingElse() + getStringHash("Hello \t\n\0x083 World");   
    outputBuffer[tid] = value;
}

