// Taking the address of the complete resource variable does not expose its identity when the only
// use stores a new resource value through that address. We treat this direct whole-value store as
// initialization and redirect it to the generated replacement local.

//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK): -entry computeMain -output-using-type

// CHECK: type: float
// CHECK-NEXT: {{^}}1.000000{{$}}
// CHECK-NEXT: {{^}}1.000000{{$}}
// CHECK-NEXT: {{^}}1.000000{{$}}
// CHECK-NEXT: {{^}}1.000000{{$}}

//TEST_INPUT: Texture2D(size=4, content = one):name=inputTexture
param inputTexture : Texture2D<float4>;

//TEST_INPUT: ubuffer(data=[0 0 0 0], stride=16):out,name=output
param output : RWStructuredBuffer<float4>;

@Strand var cachedTexture : Texture2D<float4>;

[noinline]
func initializeCachedTexture()
{
    *__getAddress(cachedTexture) = inputTexture;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    initializeCachedTexture();
    output[0] = cachedTexture.Load(int3(0, 0, 0));
}
