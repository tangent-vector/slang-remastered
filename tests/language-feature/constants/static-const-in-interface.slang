// static-const-in-interface.slang

//TEST:COMPARE_COMPUTE(targets=all):

// Test that `static const` variable declarations inside of
// a `interface` type correctly translate to interface requirements.

interface ITest
{
    static @Compile let kUserDefinedValue : int;
}

extension int : ITest
{
    static @Compile let kUserDefinedValue : int = 4;
}

extension int16_t : ITest
{
    static @Compile let kUserDefinedValue : int = 2;
}

struct GetValue<T : ITest>
{
    static @Compile let value : int = T.kUserDefinedValue;
}

struct EnsureCompileTimeEval<let u : int>
{
    static @Compile let value : int = u;
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var tid : int = dispatchThreadID.x;
    var inVal : int = tid;
    static @Compile let result : int = EnsureCompileTimeEval<GetValue<int>.value - GetValue<int16_t>.value>.value;
    var outVal : int = result;
    outputBuffer[tid] = outVal;
}
