//TEST:COMPARE_COMPUTE(targets=vk):-output-using-type
// Doesn't work on DX11 currently - locks up on binding
// Produces a different result on DX12 with DXBC than expected(!). So disabled for now


//TEST_INPUT: RWTexture1D(format=R32Float, size=4, content = one, mipMaps = 1):name rwt1D
param rwt1D : RWTexture1D<float>;
//TEST_INPUT: RWTexture2D(format=R32Float, size=4, content = one, mipMaps = 1):name rwt2D
param rwt2D : RWTexture2D<float>;
//TEST_INPUT: RWTexture3D(format=R32Float, size=4, content = one, mipMaps = 1):name rwt3D
param rwt3D : RWTexture3D<float>;
//TEST_INPUT: RWTexture1D(format=RG32Float, size=4, content = one, mipMaps = 1):name rwt1D_float2
param rwt1D_float2 : RWTexture1D<float2>;
//TEST_INPUT: RWTexture1D(format=RGBA32Float, size=4, content = one, mipMaps = 1):name rwt1D_float4
param rwt1D_float4 : RWTexture1D<float4>;
//TEST_INPUT: RWTexture2D(format=RG32Float, size=4, content = one, mipMaps = 1):name rwt2D_float2
param rwt2D_float2 : RWTexture2D<float2>;
//TEST_INPUT: RWTexture2D(format=RGBA32Float, size=4, content = one, mipMaps = 1):name rwt2D_float4
param rwt2D_float4 : RWTexture2D<float4>;
//TEST_INPUT: RWTexture3D(format=RG32Float, size=4, content = one, mipMaps = 1):name rwt3D_float2
param rwt3D_float2 : RWTexture3D<float2>;
//TEST_INPUT: RWTexture3D(format=RGBA32Float, size=4, content = one, mipMaps = 1):name rwt3D_float4
param rwt3D_float4 : RWTexture3D<float4>;

//TEST_INPUT: ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var idx : int = dispatchThreadID.x;

    var val : float = 0.0f;

    // float texture operations
    val += rwt1D[idx];
    val += rwt2D[uint2(uint(idx), uint(idx))];
    val += rwt3D[uint3(uint(idx), uint(idx), uint(idx))];

    rwt1D[idx] = idx;
    rwt2D[uint2(uint(idx), uint(idx))] = idx;
    rwt3D[uint3(uint(idx), uint(idx), uint(idx))] = idx;

    val += rwt1D[idx];
    val += rwt2D[uint2(uint(idx), uint(idx))];
    val += rwt3D[uint3(uint(idx), uint(idx), uint(idx))];

    // float2 texture operations for 1D
    var val2_1d : float2 = rwt1D_float2[idx];
    rwt1D_float2[idx] = float2(float(idx), float(idx));
    val2_1d = rwt1D_float2[idx];
    val += val2_1d.x;
    val += val2_1d.y;

    // float2 texture operations for 2D
    var val2 : float2 = rwt2D_float2[uint2(uint(idx), uint(idx))];
    rwt2D_float2[uint2(uint(idx), uint(idx))] = float2(float(idx), float(idx));
    val2 = rwt2D_float2[uint2(uint(idx), uint(idx))];
    val += val2.x;
    val += val2.y;

    // float2 texture operations for 3D
    var val2_3d : float2 = rwt3D_float2[uint3(uint(idx), uint(idx), uint(idx))];
    rwt3D_float2[uint3(uint(idx), uint(idx), uint(idx))] = float2(float(idx), float(idx));
    val2_3d = rwt3D_float2[uint3(uint(idx), uint(idx), uint(idx))];
    val += val2_3d.x;
    val += val2_3d.y;

    // float4 texture operations for 1D
    var val4_1d : float4 = rwt1D_float4[idx];
    rwt1D_float4[idx] = float4(float(idx), float(idx), float(idx), float(idx));
    val4_1d = rwt1D_float4[idx];
    val += val4_1d.x;
    val += val4_1d.y;
    val += val4_1d.z;
    val += val4_1d.w;

    // float4 texture operations for 2D
    var val4 : float4 = rwt2D_float4[uint2(uint(idx), uint(idx))];
    rwt2D_float4[uint2(uint(idx), uint(idx))] = float4(float(idx), float(idx), float(idx), float(idx));
    val4 = rwt2D_float4[uint2(uint(idx), uint(idx))];
    val += val4.x;
    val += val4.y;
    val += val4.z;
    val += val4.w;

    // float4 texture operations for 3D
    var val4_3d : float4 = rwt3D_float4[uint3(uint(idx), uint(idx), uint(idx))];
    rwt3D_float4[uint3(uint(idx), uint(idx), uint(idx))] = float4(float(idx), float(idx), float(idx), float(idx));
    val4_3d = rwt3D_float4[uint3(uint(idx), uint(idx), uint(idx))];
    val += val4_3d.x;
    val += val4_3d.y;
    val += val4_3d.z;
    val += val4_3d.w;

    outputBuffer[idx] = val;
}
