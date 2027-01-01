//TEST:SIMPLE(filecheck=CHECK,exit-code=2): -entry main -stage compute -target spirv

// Mismatched vector extents are not broadcast-compatible: `getBuiltinArithmeticCommonType`
// returns null, so the fast path bails and overload resolution reports "no overload" -- rather
// than the fast path silently producing a componentwise op on mismatched shapes.

param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main()
{
    var a : float3 = float3(1);
    var b : float4 = float4(1);
    // CHECK: no overload for '+'
    outputBuffer[0] = (a + b).x;
}
