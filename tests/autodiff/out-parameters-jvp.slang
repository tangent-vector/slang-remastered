//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat = DifferentialPair<float>;

[ForwardDifferentiable]
func h(x : float, y : float, result : out float)
{
    var m : float = x + y;
    var n : float = x - y;
    result = m * n + 2 * x * y;
}


[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var x : float = 2.0;
    var y : float = 3.5;
    var dx : float = 1.0;
    var dy : float = 0.5;

    var dresult : dpfloat;
    __fwd_diff(h)(dpfloat(x, dx), dpfloat(y, dy), dresult);

    outputBuffer[0] = dresult.d; // Expect: 9.5

}