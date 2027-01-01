// RWStructuredBuffer of a struct containing a fixed-size array of
// interface-typed values. Each array element may hold a different
// concrete type, requiring independent dispatch per element.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

[anyValueSize(8)]
interface IFoo
{
    func getValue() -> float;
}

struct ImplA : IFoo
{
    var v : float;
    func getValue() -> float { return v; }
}

struct ImplB : IFoo
{
    var v : float;
    func getValue() -> float { return v * 2.0; }
}

//TEST_INPUT: type_conformance ImplA:IFoo = 1
//TEST_INPUT: type_conformance ImplB:IFoo = 2

struct CompoundObject
{
    var scale : float;
    var elements : IFoo[2];
}

func createImplA(v : float) -> ImplA { var a : ImplA; a.v = v; return a; }
func createImplB(v : float) -> ImplB { var b : ImplB; b.v = v; return b; }

//TEST_INPUT: ubuffer(data=[2 5 3], stride=4):name=inputParams
param inputParams : StructuredBuffer<uint>;

// CompoundObject layout:
//   float scale (4 bytes, padded to alignment)
//   IFoo elements[0] (24 bytes: RTTI + WitnessTableID + AnyValue)
//   IFoo elements[1] (24 bytes)
//TEST_INPUT: set rwBuffer = ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0], stride=4)
param rwBuffer : RWStructuredBuffer<CompoundObject>;

//TEST_INPUT: ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var obj : CompoundObject;
    obj.scale = float(inputParams[0]);
    obj.elements[0] = createImplA(float(inputParams[1]));
    obj.elements[1] = createImplB(float(inputParams[2]));

    rwBuffer[0] = obj;

    var loaded : CompoundObject = rwBuffer[0];

    // scale * elements[0].getValue() = 2.0 * 5.0 = 10.0
    outputBuffer[0] = loaded.scale * loaded.elements[0].getValue();

    // scale * elements[1].getValue() = 2.0 * (3.0 * 2.0) = 2.0 * 6.0 = 12.0
    outputBuffer[1] = loaded.scale * loaded.elements[1].getValue();

    // Verify each element dispatches independently
    outputBuffer[2] = loaded.elements[0].getValue();  // ImplA: 5.0
    outputBuffer[3] = loaded.elements[1].getValue();  // ImplB: 3.0 * 2.0 = 6.0

    // CHECK: 10.0
    // CHECK: 12.0
    // CHECK: 5.0
    // CHECK: 6.0
}
