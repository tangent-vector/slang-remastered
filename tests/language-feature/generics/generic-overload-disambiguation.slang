//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

// Test that calls to overloaded generic functions can be resolved to prefer the
// generic candidate with more specialized constraints.
interface IBase
{
    func get() -> float;
}
interface IDerived : IBase
{

}
func process<T>(v : T) -> float
{
    return 0.0;
}
func process<T : IBase>(v : T) -> float
{
    return v.get();
}

func process<T : IDerived>(v : T) -> float
{
    return v.get() + 1.0;
}

struct D : IDerived
{
    func get() -> float { return 1.0; }
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    var d : D;
    outputBuffer[0] = process(d);
    // CHECK: 2.0
}
