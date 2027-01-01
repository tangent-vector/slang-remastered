//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):-output-using-type
//TEST:SIMPLE:

// CHECK: type: float
// CHECK-NEXT: 5.500000

//TEST_INPUT:ubuffer(format=R32Float, data=[1.25 2.5 4.0], stride=4):name=inputBuffer
//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=outputBuffer

func readAt<T, TArray : IArray<T>>(values : TArray, index : uint) -> T
{
    return values[index];
}

param inputBuffer : Buffer<float>;
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    outputBuffer[0] = readAt(inputBuffer, 1) + float(inputBuffer.getCount());
}
