//TEST:SIMPLE(filecheck=CHECK): -target spirv -preserve-params

// Test that -preserve-params option preserves shader paraemter declarations in the output spirv code.

// CHECK-DAG: OpDecorate %{{.*}} Binding 0

// CHECK-DAG: OpDecorate %{{.*}} Binding 1

param buffer : RWStructuredBuffer<float>;

struct TT
{
    var tex : Texture2D;    
}
[shader("compute")]
[numthreads(1, 1, 1)]
entry_point f(t : ConstantBuffer<TT>)
{
    return;
}