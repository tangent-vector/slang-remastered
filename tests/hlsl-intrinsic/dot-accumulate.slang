//TEST:COMPARE_COMPUTE(targets=vk):-output-using-type
// Does not run on DX11 as SM 6.4 is required.

//TEST_INPUT:ubuffer(data=[0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var outputIndex : uint = 0;

    //
    // dot4add_u8packed()
    // [4 3 2 1]  dot [1 2 4 2] + 5
    // (4 * 1) + (3 * 2) + (2 * 4) + (1 * 2) + 5 = 25
    //
    var unsignedX : uint = 0x01020304U;
    var unsignedY : uint = 0x02040201U;
    var unsignedAcc : uint = 5U;
    var unsignedResult : uint = dot4add_u8packed(unsignedX, unsignedY, unsignedAcc);
    outputBuffer[outputIndex++] = int(unsignedResult);

    //
    // dot4add_i8packed()
    // [6 2 3 -1] dot [-2 -6 2 6] - 100
    // (6 * -2) + (2 * -6) + (3 * 2) + (-1 * 6) - 100 = -124
    //
    var signedX : int = int(0xFF030206);
    var signedY : int = 0x0602FAFE;
    var signedAcc : int = -100;
    var signedResult : int = dot4add_i8packed(signedX, signedY, signedAcc);
    outputBuffer[outputIndex++] = signedResult;

    //
    // dot2add()
    // [10.8 -3.3] dot [1.4 -20.3] - 2.11
    // (10.8 * 1.4) + (-3.3 * -20.3) - 2.0 = 80.11
    //
    var half2X : half2 = half2(half(10.8), half(-3.3));
    var half2Y : half2 = half2(half(1.4), half(-20.3));

    // `half2Acc` is assigned -2.0 here.
    // Thread index is used so that `half2Acc` will not be implicitly emitted as literal `-2.0` which
    // may be treated as a double by DXC and cause it to fail to compile because no overload exists for `dot2add` that
    // accepts double.
    var half2Acc : float = float(dispatchThreadID.x + 1) * -2.0f;
    var half2Result : float = dot2add(half2X, half2Y, half2Acc);
    outputBuffer[outputIndex++] = int(half2Result);
}
