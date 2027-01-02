//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHK): -output-using-type

//TEST_INPUT:ubuffer(data=[1.0 2.0 3.0 4.0], stride=4):name=gInput
param gInput : RWStructuredBuffer<float>;

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=gOutput
param gOutput : RWStructuredBuffer<float>;

//CHK:1
//CHK-NEXT:2
//CHK-NEXT:3
//CHK-NEXT:4

[shader("compute")]
[Shader("compute")]
[NumThreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var tid : uint = uint(dispatchThreadID.x);
    gOutput[tid] = gInput[tid];
}
