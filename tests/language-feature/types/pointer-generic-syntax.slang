// `T*` and `Ptr<T>` are the same type; both can hold an address taken from a
// mutable structured-buffer element via __getAddress (shader-slang/slang#12581).

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

//TEST_INPUT:ubuffer(data=[5 15 25 35], stride=4):name=dataBuffer
param dataBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var ptrStar : int* = __getAddress(dataBuffer[0]);
    var ptrGeneric : Ptr<int> = __getAddress(dataBuffer[2]);

    // CHECK: 5
    outputBuffer[0] = *ptrStar;

    // CHECK: 25
    outputBuffer[1] = *ptrGeneric;

    var ptrFromGeneric : int* = ptrGeneric;
    // CHECK: 25
    outputBuffer[2] = *ptrFromGeneric;

    var genericFromStar : Ptr<int> = ptrStar;
    // CHECK: 5
    outputBuffer[3] = *genericFromStar;
}
