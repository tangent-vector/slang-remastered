// Test that a generic function can use multiple where clauses combining
// conformance and associated type equality constraints on *separate* type
// parameters (T and U), unlike where-2.slang which constrains a single param.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

interface IContainer
{
    associatedtype ElementType;
    func getElement() -> ElementType;
}

interface IScalable
{
    func getScale() -> int;
}

// Multiple where clauses: two conformance constraints + equality on associated type
func scaledElement<T, U>(container : T, scaler : U) -> int
    where T : IContainer
    where U : IScalable
    where T.ElementType == int
{
    return container.getElement() * scaler.getScale();
}

struct IntBox : IContainer
{
    typealias ElementType = int;
    var val : int;
    func getElement() -> int { return val; }
}

struct Multiplier : IScalable
{
    var factor : int;
    func getScale() -> int { return factor; }
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var box : IntBox;
    box.val = 7;

    var mul : Multiplier;
    mul.factor = 3;

    outputBuffer[0] = scaledElement(box, mul);
    // CHECK: 21
}
