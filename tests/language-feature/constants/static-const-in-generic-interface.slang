// static-const-in-generic-interface.slang

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):

// Test that `static const` variable declarations inside of
// a generic `interface` type correctly translate to interface requirements.

interface ITest<T:__BuiltinIntegerType>
{
    static @Compile let kUserDefinedValue : T;
}

struct Impl : ITest<int>
{
    static @Compile let kUserDefinedValue : int = 4;
}

struct EnsureCompileTimeEval<T : __BuiltinIntegerType>
{
    static func getValue<U : ITest<T>>() -> T { return U.kUserDefinedValue; }
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    static @Compile let result : int = EnsureCompileTimeEval<int>.getValue<Impl>();
    var outVal : int = result;
    // CHECK: 4
    outputBuffer[0] = outVal;
}
