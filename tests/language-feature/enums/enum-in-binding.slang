//TEST:SIMPLE(filecheck=CHECK): -target spirv

// CHECK: OpDecorate %g_buffer Binding 2

enum E {
    A,
    B,
    C
}

[vk.binding(E.C)]
param g_buffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point main()
{
    g_buffer[0] = 1.0f;
}