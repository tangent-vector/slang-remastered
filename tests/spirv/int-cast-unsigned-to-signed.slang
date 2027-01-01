//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUF):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

//TEST_INPUT:ubuffer(data=[200], stride=4):name input1
param input1 : RWStructuredBuffer<uint8_t>;

//TEST_INPUT:ubuffer(data=[35000], stride=4):name input2
param input2 : RWStructuredBuffer<uint16_t>;

//TEST_INPUT:ubuffer(data=[201], stride=4):name input3
param input3 : RWStructuredBuffer<uint8_t>;

//
// Tests unsigned to signed casts to wider int.
//

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var index : uint = dispatchThreadID.x;

    // BUF: 200
    outputBuffer[index] = input1[0];

    // BUF: 35000
    outputBuffer[index + 1] = input2[0];

    // BUF: 201
    var a : int16_t = input3[0];
    outputBuffer[index + 2] = a;
}
