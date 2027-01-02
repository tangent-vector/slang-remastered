//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

struct A : IDifferentiable
{
    var data : float[3];

    [Differentiable]
    init()
    {
        [ForceUnroll] for (var i : uint = 0; i < 3; i++) data[i] = 0.0f;
    }

    [mutating]
    [Differentiable]
    func write(value : float, offset : inout uint)
    {
        data[offset++] = value;
    }

    [mutating]
    [Differentiable]
    func write<let N : int>(value : vector<float, N>, offset : inout uint)
    {
        [ForceUnroll] for (var i : uint = 0; i < uint(N); i++) write(value[i], offset);
    }
}

[Differentiable]
func run(x : float3) -> float3
{
    var a : A = A();
    var offset : uint = 0;
    a.write(x, offset);
    return float3(a.data[0], a.data[1], a.data[2]);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var dp : DifferentialPair<float3> = diffPair(float3(1.0f, 2.0f, 3.0f), float3(0.0f));
    var dOut : float3 = float3(1.0f, 0.5f, 0.1f);
    bwd_diff(run)(dp, dOut);
    outputBuffer[0] = dp.d[0];
    outputBuffer[1] = dp.d[1];
    outputBuffer[2] = dp.d[2];
}
