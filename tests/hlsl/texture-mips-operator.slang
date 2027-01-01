//TEST:SIMPLE(filecheck=CHECK): -target spirv -O3

// CHECK: OpImageFetch %v4float {{.*}} Lod %int_1

param result : RWStructuredBuffer<float4>;

param gTex : Texture2D;

[shader("compute")]
[numthreads(1,1,1)]
entry_point main()
{
    result[0] = gTex.mips[1][int2(3,4)];
}
