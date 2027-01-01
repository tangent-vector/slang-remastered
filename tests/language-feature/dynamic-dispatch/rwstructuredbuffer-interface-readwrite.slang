// Writing existential values to RWStructuredBuffer<IFoo> and reading them back
// with dynamic dispatch. This tests the full pack/unpack pipeline: concrete values
// are boxed into existentials, stored to a buffer, loaded back as existentials,
// and dispatched through the interface.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

[anyValueSize(8)]
interface IFoo
{
    func getValue() -> float;
}

struct ImplA : IFoo
{
    var v : float;
    func getValue() -> float { return v + 1.0; }
}

struct ImplB : IFoo
{
    var v : float;
    func getValue() -> float { return v * 3.0; }
}

//TEST_INPUT: type_conformance ImplA:IFoo = 1
//TEST_INPUT: type_conformance ImplB:IFoo = 2

//TEST_INPUT: set rwBuffer = ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0 0], stride=4)
param rwBuffer : RWStructuredBuffer<IFoo>;

//TEST_INPUT: ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

func createImplA(v : float) -> ImplA { var a : ImplA; a.v = v; return a; }
func createImplB(v : float) -> ImplB { var b : ImplB; b.v = v; return b; }

//TEST_INPUT: ubuffer(data=[9 4 5], stride=4):name=inputParams
param inputParams : StructuredBuffer<uint>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    // Write concrete types into the RW buffer as existentials
    rwBuffer[0] = createImplA(float(inputParams[0]));
    rwBuffer[1] = createImplB(float(inputParams[1]));

    // Read back and dispatch -- the buffer elements are now existentials
    // whose concrete types must be determined at runtime
    outputBuffer[0] = rwBuffer[0].getValue();  // ImplA: 9.0 + 1.0 = 10.0
    outputBuffer[1] = rwBuffer[1].getValue();  // ImplB: 4.0 * 3.0 = 12.0

    // Overwrite element 0 with ImplB to verify the buffer correctly
    // tracks type changes
    rwBuffer[0] = createImplB(float(inputParams[2]));
    outputBuffer[2] = rwBuffer[0].getValue();  // ImplB: 5.0 * 3.0 = 15.0

    // Verify element 1 is still ImplB
    outputBuffer[3] = rwBuffer[1].getValue();  // ImplB: 4.0 * 3.0 = 12.0

    // CHECK: 10.0
    // CHECK: 12.0
    // CHECK: 15.0
    // CHECK: 12.0
}
