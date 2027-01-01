//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0], stride=4)
param outputBuffer : RWStructuredBuffer<int>;

struct X<B, each T, each U>
{
    func getTSize() -> int { return countof(T); }
    func getUSize() -> int { return countof(U); }
}

func foo<each T, each U>() -> X<bool, expand Ptr<each T>, int, expand Ptr<each U>, float> // unify
{
    return X<bool, expand Ptr<each T>, int, expand Ptr<each U>, float>();
}

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    let x = foo<int, float>();

    outputBuffer[0] = x.getTSize();
    outputBuffer[1] = x.getUSize();
    // CHECK-COUNT-2: 2
}
