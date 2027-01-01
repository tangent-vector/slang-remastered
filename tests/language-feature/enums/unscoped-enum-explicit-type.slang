//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):

//TEST_INPUT:ubuffer(data=[0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint32_t>;

[UnscopedEnum]
enum unscopedEnum : uint32_t
{
    kEnumVal1 = 5,
    kEnumVal2 = 6,
}

struct structWithEnumVal
{
    var val : unscopedEnum;
}

func takeInToWriteFruit(inData : unscopedEnum, inData2 : structWithEnumVal)
{
    outputBuffer[0] = inData;
    outputBuffer[1] = inData2.val;
}

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    // CHECK: 5
    // CHECK: 6
    var enumVal : structWithEnumVal;
    enumVal.val = kEnumVal2;
    takeInToWriteFruit(kEnumVal1, enumVal);
}