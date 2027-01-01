
// Native half not supported on CPU currently
// Doesn't work on DX11 currently - locks up on binding
// Produces a different result on DX12 with DXBC than expected(!). So disabled for now
// TODO(JS): Doesn't currently work on Vulkan - 3rd value in output appears incorrect
//TEST:COMPARE_COMPUTE(targets=all):-output-using-type -render-features half

//TEST_INPUT: RWTexture1D(format=R16Float, size=4, content = one, mipMaps = 1):name rwt1D
param rwt1D : RWTexture1D<half>;

//TEST_INPUT: RWTexture2D(format=R16Float, size=4, content = one, mipMaps = 1):name rwt2D
param rwt2D : RWTexture2D<half>;

//TEST_INPUT: RWTexture2D(format=RGBA16Float, size=4, content = one, mipMaps = 1):name rwt2D_4
param rwt2D_4 : RWTexture2D<half4>;

//TEST_INPUT: ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var idx : uint = dispatchThreadID.x;

    var val : float = 0.0f;

    val += rwt1D[idx];

    var h0 : half = rwt2D[uint2(idx, idx)];

    val += float(h0);

    var h1 : half4 = rwt2D_4[uint2(idx, idx)];
    var f1 : float4 = h1;

    val += f1.x + f1.y + f1.z + f1.w;

    // rwt1D[idx] = idx;
    rwt2D[uint2(idx, idx)] = half(idx);

    //val += rwt1D[idx];
    val += rwt2D[uint2(idx, idx)];
    //val += rwt3D[uint3(idx, idx, idx)];

    outputBuffer[idx] = val;
}
