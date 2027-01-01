// Test that a where clause constraining an associated type to a concrete type
// enables operations that depend on knowing the concrete type (e.g. arithmetic).
// Unlike where-2.slang (which returns a constant), this test uses the
// constrained associated type in arithmetic to verify the constraint is
// propagated into the function body.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

interface IProvider
{
    associatedtype DataType;
    func getData() -> DataType;
}

// The equality constraint `T.DataType == int` lets the body use int arithmetic
// on the value returned by getData(), which would not type-check without it.
func transform<T : IProvider>(provider : T, multiplier : int) -> int
    where T.DataType == int
{
    return provider.getData() * multiplier + 1;
}

struct IntProvider : IProvider
{
    typealias DataType = int;
    var stored : int;
    func getData() -> int { return stored; }
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var p : IntProvider;
    p.stored = 5;

    outputBuffer[0] = transform(p, 10);
    // CHECK: 51
}
