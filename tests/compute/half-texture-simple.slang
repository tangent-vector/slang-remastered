// TODO(JS): Doesn't work on vk currently
//TEST:COMPARE_COMPUTE(targets=all):

// Doesn't work on CUDA, not clear why yet
//DISABLE_TEST_INPUT: Texture1D(format=R16Float, size=4, content = one, mipMaps=1):name tLoad1D
//Texture1D<float> tLoad1D;

//TEST_INPUT: Texture1D(format=R16Float, size=4, content = one):name t1D
param t1D : Texture1D<float>;
//TEST_INPUT: Texture2D(format=R16Float, size=4, content = one):name t2D
param t2D : Texture2D<float>;
//TEST_INPUT: Texture3D(format=R16Float, size=4, content = one):name t3D
param t3D : Texture3D<float>;
//TEST_INPUT: TextureCube(format=R16Float, size=4, content = one):name tCube
param tCube : TextureCube<float>;

//TEST_INPUT: Texture1D(format=R16Float, size=4, content = one, arrayLength=2):name t1DArray
param t1DArray : Texture1DArray<float>;
//TEST_INPUT: Texture2D(format=R16Float, size=4, content = one, arrayLength=2):name t2DArray
param t2DArray : Texture2DArray<float>;
//TEST_INPUT: TextureCube(format=R16Float, size=4, content = one, arrayLength=2):name tCubeArray
param tCubeArray : TextureCubeArray<float>;

//TEST_INPUT: Sampler:name samplerState
param samplerState : SamplerState;

//TEST_INPUT: ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var idx : uint = dispatchThreadID.x;
    var u : float = float(idx) * (1.0f / 4);

    var val : float = 0.0f;

    val += t1D.SampleLevel(samplerState, u, 0);
    val += t2D.SampleLevel(samplerState, float2(u, u), 0);
    val += t3D.SampleLevel(samplerState, float3(u, u, u), 0);
    val += tCube.SampleLevel(samplerState, normalize(float3(u, 1 - u, u)), 0);

    val += t1DArray.SampleLevel(samplerState, float2(u, 0), 0);
    val += t2DArray.SampleLevel(samplerState, float3(u, u, 0), 0);
    val += tCubeArray.SampleLevel(samplerState, float4(u, u, u, 0), 0);

    outputBuffer[idx] = val;
}
