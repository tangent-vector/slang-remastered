//TEST:SIMPLE(diag=CHECK): -target spirv -entry computeMain -stage compute

// Dynamic subscripts of matrix/vector swizzle l-values are not yet assignable.
// Diagnose them explicitly instead of falling through to the out-argument
// write-back path and ICEing during IR lowering.

func writeOut(x : out float, value : float)
{
    x = value;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    var m : float4x4 = float4x4(0);
    writeOut(m._41_32[tid.x], 7.0);
//CHECK:                  ^ expected a compile-time constant

    var v : float4 = float4(0);
    writeOut(v.yx[tid.x], 7.0);
//CHECK:              ^ expected a compile-time constant
}
