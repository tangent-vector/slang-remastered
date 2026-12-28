// report-checkpoint-intermediates.slang

// With `-report-checkpoint-intermediates`, the compiler reports what the backward derivative
// of a function stores for its reverse pass. This test establishes that the report names the
// function, the size of what the derivative stores, and the type of each stored value.

//TEST:SIMPLE(filecheck=CHECK): -target spirv -entry computeMain -stage compute -report-checkpoint-intermediates

struct Pair
{
    float3 a;
    float b;
}

// CHECK: note: checkpointing context of 20 bytes associated with: 'f'
[Differentiable]
float f(float x, Pair p)
{
    float3 v = p.a * x;

    // The report points at the declaration of `y`, the variable that the loop updates,
    // for the values that the derivative stores.
    //
    // CHECK: 20 bytes (array<float,5>)
    float y = x * x;
    for (int i = 0; i < 3; i++)
    {
        y = y * sin(y) + v.x * p.b;
    }
    return y;
}

RWStructuredBuffer<float> outputBuffer;

[numthreads(1, 1, 1)]
void computeMain(uint3 dispatchThreadID : SV_DispatchThreadID)
{
    DifferentialPair<float> dp = diffPair(1.0f, 0.0f);
    Pair p;
    p.a = float3(1, 2, 3);
    p.b = 2;
    bwd_diff(f)(dp, p, 1.0f);
    outputBuffer[0] = dp.d;
}
