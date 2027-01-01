// struct-inheritance-import.slang

//TEST:COMPARE_COMPUTE(targets=all):

// This test confirms that the synthesized code for struct type inheritance
// includes proper linkage decorations so that it can work across modules.

import struct_inheritance_imported;

func test(val : int) -> int
{
    var d : Derived;
    d.a = val;

    return 0x100 + d.a*0x10 + getA(d);
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var tid : uint = dispatchThreadID.x;
    var inVal : int = int(tid);
    var outVal : int = test(inVal);
    outputBuffer[tid] = outVal;
}
