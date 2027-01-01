//TEST:COMPARE_COMPUTE(targets=vk):

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(8, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    let mask : WaveMask = 0xff;

    let idx : int = int(dispatchThreadID.x);

    // NOTE! dxc only supports bit ops on uint and associated types NOT int
    // Also GLSL does not have built in support for int matrices. So we'll just try with float for now
    // GLSL does not support matrix types for Wave like intrinsics

    var v0 : matrix<int, 2, 2> = matrix<int, 2, 2>(idx + 1, idx + 2, idx + 3, idx + 4);
    var v1 : matrix<float, 2, 2> = matrix<float, 2, 2>(v0) + matrix<float, 2, 2>(1, 1, 1, 1);


    var uv0 : matrix<uint, 2, 2> = matrix<uint, 2, 2>(v0[0][0], v0[0][1], v0[1][0], v0[0][1]);

    var r0 : matrix<int, 2, 2> = WaveMaskSum(mask, v0);
    var r1 : matrix<float, 2, 2> = WaveMaskSum(mask, v1);
    var r2 : matrix<uint, 2, 2> = WaveMaskBitXor(mask, uv0);
    var r3 : matrix<uint, 2, 2> = WaveMaskBitOr(mask, uv0);
    var r4 : matrix<uint, 2, 2> = WaveMaskBitAnd(mask, uv0);

    var r5 : matrix<uint, 2, 2> = r2 + r3 + r4;
    var r6 : matrix<int, 2, 2> = matrix<int, 2, 2>(int(r5[0][0]), int(r5[0][1]), int(r5[1][0]), int(r5[1][1]));

    var r : matrix<int, 2, 2> = r0 + matrix<int, 2, 2>(r1) + r6;

    outputBuffer[idx] = r[0][0] + r[0][1] + r[1][0] + r[1][1];
}
