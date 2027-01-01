// `[vk::invariant]` must be accepted on every target and must not change the computed value.
//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

struct VOut
{
    [vk.invariant] var pos : float4;
}

func computePosition(p : float3) -> VOut
{
    var o : VOut;
    o.pos = float4(p * 2.0 + 1.0, 1.0);
    return o;
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var o : VOut = computePosition(float3(1.0, 2.0, 3.0));
    outputBuffer[0] = o.pos.x;
    outputBuffer[1] = o.pos.y;
    outputBuffer[2] = o.pos.z;
    outputBuffer[3] = o.pos.w;
}

//CHECK: 3.0
//CHECK-NEXT: 5.0
//CHECK-NEXT: 7.0
//CHECK-NEXT: 1.0
