// Native half not supported on CPU currently
// Doesn't work on DX11 currently - locks up on binding
// Produces a different result on DX12 with DXBC than expected(!). So disabled for now
//TEST:COMPARE_COMPUTE(targets=vk):-output-using-type

// Note that this test is a little silly. The output does not confirm that the write actually worked.
// half-rw-texture-convert2.slang tests this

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

    var val : float = float(idx);

    // Do a format converting write!
    rwt2D[uint2(uint(idx), uint(idx))] = val;

    rwt2D_2[uint2(uint(idx), uint(idx))] = float2(val * 2, val * 3);

    rwt2D_4[uint2(uint(idx), uint(idx))] = float4(val + 1, val - 1, val * 4, val * -4);

    outputBuffer[idx] = val;
}
