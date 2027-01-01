//TEST:SIMPLE(diag=CHECK): -target spirv -entry computeMain -specialize int -specialize float -specialize bool -stage compute

// Providing more specialization arguments than a generic entry point requires
// should produce error 38025.

param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain<T, U>([SystemValue("DispatchThreadID")] id : uint3)
{
    var x : T;
    var y : U;
}
//CHECK: wrong number of specialization arguments
//CHECK: expected 2 specialization arguments (3 provided)
