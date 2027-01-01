//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat = DifferentialPair<float>;

[ForwardDifferentiable]
func g(x : float, y : float, z : inout float)
{
    var m : float = x + y;
    var n : float = x - y;
    z += m * n + 2 * x * y;
}

[ForwardDifferentiable]
func h(x : float, y : float, z : inout float)
{
    var m : float = x + y;
    var n : float = x - y;
    z = z + m * n + 2 * x * y;
}


[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var x : float = 2.0;
    var y : float = 3.5;
    var z : float = 1.0;
    var dx : float = 1.0;
    var dy : float = 0.5;
    var dz : float = 2.5;

    var dpz : dpfloat = dpfloat(z, dz);

    __fwd_diff(h)(dpfloat(x, dx), dpfloat(y, dy), dpz);

    outputBuffer[0] = dpz.d; // Expect: 12.0
    outputBuffer[1] = dpz.p; // Expect: 6.75

    __fwd_diff(g)(dpfloat(x, dx), dpfloat(y, dy), dpz);

    outputBuffer[2] = dpz.d; // Expect: 21.5
    outputBuffer[3] = dpz.p; // Expect: 12.5

}