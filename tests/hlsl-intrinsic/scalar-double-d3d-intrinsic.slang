// On dx11 this causes a crash on CI (not currently not repeatable on test systems)
// This is disabled because Dx12/DXBC doing double writes to a structured buffer can fail
//TEST:COMPARE_COMPUTE(targets=vk):-output-using-type -render-feature double

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<double>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var idx : int = int(dispatchThreadID.x);

    var f : double = idx * (1.0f / (4.0f));

    var it : int = 0;
    var ft : double = 0.0l;

    // We known fmod is NOT supported on double on DX - only float is supported
    // ft += int(((f % 0.11l) * 100) + 0.5l);

    ft += rcp(1.0l + f);
    ft += sign(f - 0.5l);

    ft += saturate(f * 4 - 2.0l);

    ft += abs(f * 4 - 2.0l);

    ft += min(0.5l, f);
    ft += max(f, 0.75l);

    ft += clamp(f, 0.1l, 0.3l);

    {
        var low : uint; var high : uint;
        asuint(f * 2.0l, low, high);
        ft += asdouble(low, high);
    }

    outputBuffer[idx] = ft;
}
