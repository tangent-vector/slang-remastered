
//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

@Compile let N_LATENT_DIMS : uint32_t = 4;
@Compile let kDecoderInputCount : uint32_t = 6;
struct LatentTexture
{
    static @Compile let kLatentDimsCount : uint32_t = N_LATENT_DIMS;
    static @Compile let kLatentTextureCount : uint32_t = N_LATENT_DIMS / 4;

    [Differentiable]
    func getCodeStochastic(uv : float2, code : out float[kLatentDimsCount])
    {
        return getCode(uint2(1,2), code);
    }

    func getCode(texel : uint2, code : out float[kLatentDimsCount])
    {
        for (var i : uint = 0; i < kLatentTextureCount; ++i)
        {
            for (var j : uint = 0; j < 4; ++j)
            {
                code[i * 4 + j] = j;
            }
        }
    }
    [BackwardDerivativeOf(getCode)]
    func bwd_getCode(texel : uint2, d_out : float[kLatentDimsCount])
    {
        outputBuffer[0] = d_out[0];
    }
}

@Strand var gLatents : LatentTexture;

[Differentiable]
func test(arr : float[10], result : out float[3])
{
    var sum : float = 0;
    [ForceUnroll]
    for (var i : int = 0; uint32_t(i) < LatentTexture.kLatentDimsCount + kDecoderInputCount; i++)
        sum += arr[i];
    result[0] = sum;
    result[1] = sum;
    result[2] = sum;
}

[Differentiable]
func evalDecoder() -> float
{
    // Latent code.
    var latentCode : float[LatentTexture.kLatentDimsCount];
    gLatents.getCodeStochastic(float2(1,2), latentCode);

    // Model input.
    var input : float[kDecoderInputCount + LatentTexture.kLatentDimsCount];
    input[0] = 0;
    input[1] = 1;
    input[2] = 2;
    input[3] = 3;
    input[4] = 4;
    input[5] = 5;
    [ForceUnroll]
    for (var i : int = 0; uint32_t(i) < LatentTexture.kLatentDimsCount; i++)
    {
        input[kDecoderInputCount + i] = latentCode[i];
    }

    var res : float[3];
    test(input, res);
    return res[0] + res[1] + res[2];
}


[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    __bwd_diff(evalDecoder)(1.0);
}
