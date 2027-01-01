//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

func writeToArray<U, T : IRWArray<U>>(array : inout T, index : int, value : U) { array[index] = value; }
func writeToBuffer<U, T : IRWArray<U>>(array : T, index : int, value : U) { var array : T = array; array[index] = value; }
func readFromArray<U, T:IArray<U>>(array : T, index : int) -> U { return array[index]; }

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var arr : float[3] = float[3](1.0, 2.0, 3.0);
    var v : float4 = float4(1.0, 2.0, 3.0, 4.0);
    var m : float2x2 = float2x2(1.0, 2.0, 3.0, 4.0);

    // CHECK: 1.0
    writeToBuffer(outputBuffer, 0, 1.0f);

    // CHECK: 4.0
    writeToArray(arr, 0, 4.0f);
    outputBuffer[1] = readFromArray(arr, 0);

    // CHECK: 3.0
    writeToArray(v, 3, 3.0f);
    outputBuffer[2] = readFromArray(v, 3);

    // CHECK: 30.0
    writeToArray(m, 1, float2(10.0f, 20.0f));
    outputBuffer[3] = readFromArray(m, 1).x + readFromArray(m, 1).y;

    writeToBuffer(outputBuffer, 0, readFromArray(outputBuffer, 0));
}
