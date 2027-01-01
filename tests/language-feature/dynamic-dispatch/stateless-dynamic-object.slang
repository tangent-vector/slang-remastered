// One-argument `createDynamicObject<T>(typeId)` works for non-generic
// stateless interfaces (conforming types have no data fields).
// Counterpart to generic-interface-8.slang which covers generic interfaces.
//
// See #10063 for the original "could not specialize generic" failure.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

interface IShape
{
    func area() -> float;
}

struct Circle : IShape
{
    func area() -> float { return 3.0; }
}

struct Square : IShape
{
    func area() -> float { return 5.0; }
}

//TEST_INPUT: type_conformance Circle:IShape = 0
//TEST_INPUT: type_conformance Square:IShape = 1

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

func makeShape(id : uint) -> IShape
{
    return createDynamicObject<IShape>(id);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    outputBuffer[0] = makeShape(0).area();
    // CHECK: 3.0
    outputBuffer[1] = makeShape(1).area();
    // CHECK-NEXT: 5.0
    // The existing two-argument form continues to work; regression check.
    let circleExplicit = createDynamicObject<IShape, uint>(0, 0);
    outputBuffer[2] = circleExplicit.area();
    // CHECK-NEXT: 3.0
}
