//TEST:SIMPLE(filecheck=CHECK): -target spirv -entry main -stage compute

// Two entry-point parameters that request the same (binding, set) must produce
// the explicit-binding overlap diagnostic, just like global parameters do. The
// entry-point binding path funnels through the same `addExplicitParameterBinding`
// used-range tracker, so this conflict is caught centrally.

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main(
    [vk.binding(0, 0)]
    a : RWStructuredBuffer<float>,
    [vk.binding(0, 0)]
    b : RWStructuredBuffer<float>)
{
    a[0] = b[0];
}

// CHECK: warning[E39001]: explicit binding overlap
// CHECK: parameter 'b' overlaps with parameter 'a'
