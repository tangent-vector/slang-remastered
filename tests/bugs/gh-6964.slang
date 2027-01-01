//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):

// CHECK: 1
// CHECK-NEXT: 0
// CHECK-NEXT: 2
// CHECK-NEXT: 3

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

interface IThing
{
    func writeInfo(i : int);
}

enum FirstEnum
{
    A,
    B
}

enum SecondEnum
{
    C,
    D=3
}

extension FirstEnum: IThing
{
    func writeInfo(i : int)
    {
        outputBuffer[i] = 1;
        outputBuffer[i+1] = this;
    }
}

extension SecondEnum: IThing
{
    func writeInfo(i : int)
    {
        outputBuffer[i] = 2;
        outputBuffer[i+1] = this;
    }
}

func indirectionFunc<T: IThing>(val : T, i : int)
{
    val.writeInfo(i);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    indirectionFunc(FirstEnum.A, 0);
    indirectionFunc(SecondEnum.D, 2);
}
