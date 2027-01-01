//TEST:COMPARE_COMPUTE(targets=vk):-profile cs_6_2 -render-features half

// Test for doing a calculation using half

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var tid : uint = dispatchThreadID.x;

    //half2 v0 = { 1, -2 };
    //half2 v1 = { -2, 4 };

    //half2 v2 = (v0 * 2.0f + v1);

    // This should work (it compiles on dxc, but slang doesn't seem to have overloads yet)
    //half offset = length(v2);

    //half offset = v2.x + v2.y;

    var offset : half = half(0.0f);

    var v : half = half(tid);
    v *= half(3.0f);
    v += half(1.0f);
    v += offset;

    v++;
    --v;
    v--;

    outputBuffer[tid] = v;
}