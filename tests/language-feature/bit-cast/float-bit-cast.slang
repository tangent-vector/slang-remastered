//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUF):

struct MyStruct
{
    var a : half;
    var b : half;
}



//TEST_INPUT:set inputBuffer = ubuffer(data=[1.0 3.0 4.0], stride=4)
param inputBuffer : RWStructuredBuffer<float>;


//TEST_INPUT:ubuffer(data=[0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

[shader("compute")]
entry_point computeMain()
{
    var a : vector<float, 1> = vector<float, 1>(inputBuffer[0]);

    outputBuffer[0] = bit_cast<uint>(a);
    // BUF: 3F800000

    var s : MyStruct = MyStruct(half(inputBuffer[1]), half(inputBuffer[2]));
    outputBuffer[1] = bit_cast<uint>(s);
    // 2.0 : 0x4000
    // 3.0 : 0x4200
    // BUF-NEXT: 44004200

}
