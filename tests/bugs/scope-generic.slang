//TEST:COMPARE_COMPUTE(targets=all):

struct Test1
{
    struct A<let N : uint = 2>
    {
        static func num() -> uint { return N; }
    }

    static func num() -> uint { return A<2>.num(); }

    typealias B = A<2>;
}

struct Test2
{}

extension Test2
{
    struct A<let N : uint = 2>
    {
        static func num() -> uint { return N; }
    }

    static func num() -> uint
    {
        return A<2>.num();
    }

    typealias B = A<2>;
}

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    outputBuffer[0] = Test1.num();
    outputBuffer[1] = Test1.B.num();
    outputBuffer[2] = Test1.A<2>.num();

    outputBuffer[3] = Test2.num();
    outputBuffer[4] = Test2.B.num();
    outputBuffer[5] = Test2.A<2>.num();
}