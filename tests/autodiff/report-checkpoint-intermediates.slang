// report-checkpoint-intermediates.slang

// With `-report-checkpoint-intermediates`, the compiler reports what the backward derivative
// of a function stores for its reverse pass. This test establishes that the report names the
// function, the size of what the derivative stores, and the type of each stored value.

//TEST:SIMPLE(filecheck=CHECK): -target spirv -entry computeMain -stage compute -report-checkpoint-intermediates

struct Pair
{
    var a : float3;
    var b : float;
}

// CHECK: note: checkpointing context of 20 bytes associated with: 'f'
[Differentiable]
func f(x : float, p : Pair) -> float
{
    var v : float3 = p.a * x;

    // The report points at the declaration of `y`, the variable that the loop updates,
    // for the values that the derivative stores.
    //
    // CHECK: 20 bytes (array<float,5>)
    var y : float = x * x;
    for (var i : int = 0; i < 3; i++)
    {
        y = y * sin(y) + v.x * p.b;
    }
    return y;
}

param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var dp : DifferentialPair<float> = diffPair(1.0f, 0.0f);
    var p : Pair;
    p.a = float3(1, 2, 3);
    p.b = 2;
    bwd_diff(f)(dp, p, 1.0f);
    outputBuffer[0] = dp.d;
}
