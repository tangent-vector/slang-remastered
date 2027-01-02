//TEST:COMPARE_COMPUTE(targets=vk):-output-using-type

//TEST_INPUT: TextureSampler2D(size=4, content=one):name t2D
param t2D : Sampler2D<float>;

//TEST_INPUT: ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var idx : int = dispatchThreadID.x;
    var u : float = float(idx) * (1.0f / 4);

    var val : float = 0.0f;

    val += t2D.SampleLevel(float2(u, u), 0);

    outputBuffer[idx] = val;
}
