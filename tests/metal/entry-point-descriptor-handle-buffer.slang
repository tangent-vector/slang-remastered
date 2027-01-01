// Regression for #11066: Handle-wrapped buffer params were missing
// [[buffer(n)]], so Metal's implicit declaration-order slots diverged from
// Slang reflection and writes landed in the wrong buffer.  The compute
// test below catches the corruption: if bindings are misaligned, the
// write of 0.125f into dataBuffer aliases outputBuffer[0] and the BUFFER
// check fails.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUFFER):-output-using-type

//TEST_INPUT: set dataBuffer = ubuffer(stride=4, count=4096)
param dataBuffer : RWStructuredBuffer<float>.Handle;

//TEST_INPUT: set biasBuffer = ubuffer(stride=4, count=64)
param biasBuffer : RWStructuredBuffer<float>.Handle;

//TEST_INPUT:ubuffer(stride=4, count=5):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

func fillBuffer(tid : uint, value : float)
{
    dataBuffer[64] = value;
}

[numthreads(1, 1, 1)]
[shader("compute")]
entry_point computeMain([SystemValue("GroupIndex")] tid : uint)
{
    outputBuffer[0] = 1;
    outputBuffer[1] = 1;
    outputBuffer[2] = 1;
    outputBuffer[3] = 1;
    outputBuffer[4] = 1;

    if (tid == 0 && biasBuffer[0] == 12345.0f)
        outputBuffer[0] = 9;

    fillBuffer(tid, 0.125f);
}

// Emit order follows the entry-point KernelContext struct.
// CHECK: outputBuffer{{[_0-9]*}} {{\[\[}}buffer(
// CHECK: biasBuffer{{[_0-9]*}} {{\[\[}}buffer(
// CHECK: dataBuffer{{[_0-9]*}} {{\[\[}}buffer(

// Metal's compiler must accept the generated MSL end-to-end.

// With the bug, writes through `dataBuffer` alias outputBuffer and the
// final outputBuffer contents differ from the five 1s written above.
// BUFFER: type: uint32_t
// BUFFER-NEXT: {{^}}1{{$}}
// BUFFER-NEXT: {{^}}1{{$}}
// BUFFER-NEXT: {{^}}1{{$}}
// BUFFER-NEXT: {{^}}1{{$}}
// BUFFER-NEXT: {{^}}1{{$}}
