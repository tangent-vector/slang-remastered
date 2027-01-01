//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):

struct Obj
{
    var val : int;

    [mutating]
    func addOne() { val++; }

    func getValPlusOne() -> int { return val + 1; }
}

//TEST_INPUT: set pObj = ubuffer(data=[2 0 0 0], stride=4);
param pObj : Obj*;

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0 0],stride=4);
param outputBuffer : RWStructuredBuffer<uint>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    pObj->addOne();
    // CHECK: 4
    outputBuffer[0] = pObj->getValPlusOne();
}