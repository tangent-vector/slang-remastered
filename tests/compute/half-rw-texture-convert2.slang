// Native half not supported on CPU currently
// Doesn't work on DX11 currently - locks up on binding
// Produces a different result on DX12 with DXBC than expected(!). So disabled for now
//TEST:COMPARE_COMPUTE(targets=vk):-output-using-type

//TEST_INPUT: RWTexture2D(format=R16Float, size=4, content = one, mipMaps = 1):name rwt2D
[format("r16f")]
param rwt2D : RWTexture2D<float>;

//TEST_INPUT: RWTexture2D(format=RG16Float, size=4, content = one, mipMaps = 1):name rwt2D_2
[format("rg16f")]
param rwt2D_2 : RWTexture2D<float2>;

//TEST_INPUT: RWTexture2D(format=RGBA16Float, size=4, content = one, mipMaps = 1):name rwt2D_4
[format("rgba16f")]
param rwt2D_4 : RWTexture2D<float4>;

//TEST_INPUT: ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var idx : int = dispatchThreadID.x;

    var val : float = 0;

    // Do a format converting write2!
    rwt2D[uint2(uint(idx), uint(idx))] = idx - 1;
    rwt2D_2[uint2(uint(idx), uint(idx))] = float2(float(idx + idx), float(idx * idx));
    rwt2D_4[uint2(uint(idx), uint(idx))] = float4(float(idx + 97), float(idx + 8), float(idx + 16), float(idx + 24));

    // May not be strictly necessary
    AllMemoryBarrierWithGroupSync();

    // Do read converting
    // There is *only* CUDA support for half/float *converting* reads for 1d, 2d, 3d shapes for RWTexture/surface

    var v4 : float4 = rwt2D_4[uint2(uint(idx), uint(idx))];
    var v2 : float2 = rwt2D_2[uint2(uint(idx), uint(idx))];
    var v : float = rwt2D[uint2(uint(idx), uint(idx))];

    val += v4.x + v2.x + v;

    outputBuffer[idx] = val;
}
