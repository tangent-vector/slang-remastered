//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

// Verify that a generic typealias with where-clause constraints
// correctly enforces the interface requirement and computes results.

interface IValueProvider
{
    func getValue() -> int;
}

struct ConstantProvider : IValueProvider
{
    var stored : int;

    func getValue() -> int { return stored; }
}

struct DoubleProvider : IValueProvider
{
    var base : int;

    func getValue() -> int { return base * 2; }
}

struct Wrapper<T : IValueProvider>
{
    var provider : T;

    func extract() -> int { return provider.getValue(); }
}

typealias WrappedProvider<T : IValueProvider> = Wrapper<T>;

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0], stride=4)
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var cp : ConstantProvider;
    cp.stored = 42;
    var w1 : WrappedProvider<ConstantProvider>;
    w1.provider = cp;
    // CHECK: 42
    outputBuffer[0] = w1.extract();

    var dp : DoubleProvider;
    dp.base = 10;
    var w2 : WrappedProvider<DoubleProvider>;
    w2.provider = dp;
    // CHECK: 20
    outputBuffer[1] = w2.extract();
}
