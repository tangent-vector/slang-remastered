//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

//
// Test inter-procedural analysis with arrays of interface types
//

public interface IOperation
{
    func apply(x : float) -> float;
}

public struct Scale : IOperation
{
    var factor : float;
    public init(factor : float) { this.factor = factor; }
    public func apply(x : float) -> float { return x * factor; }
}

public struct Offset : IOperation
{
    var delta : float;
    public init(delta : float) { this.delta = delta; }
    public func apply(x : float) -> float { return x + delta; }
}

public struct Negate : IOperation
{
    public init() {}
    public func apply(x : float) -> float { return -x; }
}

// Test 1: Function taking array of interfaces as input parameter
func applyOperations<let N : int>(ops : Array<IOperation, N>, value : float) -> float
{
    var result : float = value;
    for (var i : int = 0; i < N; i++)
        result = ops[i].apply(result);
    return result;
}

// Test 2: Function taking array of interfaces as out parameter
func createOperations(ops : out Array<IOperation, 3>)
{
    ops[0] = Scale(2.0);
    ops[1] = Offset(5.0);
    ops[2] = Negate();
}

// Test 3: Function taking array of interfaces as inout parameter
func modifyOperations(ops : inout Array<IOperation, 2>)
{
    // Replace second operation
    ops[1] = Scale(10.0);
}

// Test 4: Function returning array of interfaces indirectly via out parameter
func buildPipeline(scaleFactor : float, pipeline : out Array<IOperation, 4>)
{
    pipeline[0] = Scale(scaleFactor);
    pipeline[1] = Offset(1.0);
    pipeline[2] = Scale(0.5);
    pipeline[3] = Offset(-2.0);
}

// Test 5: Nested function calls with array of interfaces
func processWithPipeline<let N : int>(pipeline : Array<IOperation, N>, input : float) -> float
{
    return applyOperations(pipeline, input);
}

// Test 6: Function that modifies and returns result via out parameter
func transformArray(input : Array<IOperation, 2>, result : out float, value : float)
{
    result = applyOperations(input, value);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] threadId : uint3) {

    // Test 1: Pass array to function
    var ops1 : Array<IOperation, 3> = Array<IOperation, 3>(Scale(2.0), Offset(3.0), Scale(0.5));
    // (1.0 * 2.0 + 3.0) * 0.5 = 2.5
    outputBuffer[0] = applyOperations(ops1, 1.0); // CHECK: 2.5

    // Test 2: Out parameter
    var ops2 : Array<IOperation, 3>;
    createOperations(ops2);
    // (1.0 * 2.0 + 5.0) * -1 = -7.0
    outputBuffer[1] = applyOperations(ops2, 1.0); // CHECK: -7

    // Test 3: Inout parameter
    var ops3 : Array<IOperation, 2> = Array<IOperation, 2>(Scale(3.0), Offset(5.0));
    modifyOperations(ops3);
    // 2.0 * 3.0 * 10.0 = 60.0
    outputBuffer[2] = applyOperations(ops3, 2.0); // CHECK: 60

    // Test 4: Build pipeline via out parameter
    var pipeline : Array<IOperation, 4>;
    buildPipeline(4.0, pipeline);
    // ((10.0 * 4.0 + 1.0) * 0.5 - 2.0) = ((40 + 1) * 0.5 - 2.0) = 18.5
    outputBuffer[3] = applyOperations(pipeline, 10.0); // CHECK: 18.5

    // Test 5: Nested function calls
    var ops5 : Array<IOperation, 2> = Array<IOperation, 2>(Offset(10.0), Scale(2.0));
    // (5.0 + 10.0) * 2.0 = 30.0
    outputBuffer[4] = processWithPipeline(ops5, 5.0); // CHECK: 30

    // Test 6: Transform with out parameter
    var ops6 : Array<IOperation, 2> = Array<IOperation, 2>(Scale(5.0), Offset(-3.0));
    var result : float;
    transformArray(ops6, result, 2.0);
    // 2.0 * 5.0 - 3.0 = 7.0
    outputBuffer[5] = result; // CHECK: 7

    // Test 7: Multiple calls with different array contents
    var opsA : Array<IOperation, 2> = Array<IOperation, 2>(Scale(2.0), Offset(1.0));
    var opsB : Array<IOperation, 2> = Array<IOperation, 2>(Offset(1.0), Scale(2.0));
    // (3.0 * 2.0 + 1.0) = 7.0
    outputBuffer[6] = applyOperations(opsA, 3.0); // CHECK: 7
    // (3.0 + 1.0) * 2.0 = 8.0
    outputBuffer[7] = applyOperations(opsB, 3.0); // CHECK: 8

    // Test 8: Array modification through inout and reuse
    var ops8 : Array<IOperation, 2> = makeArrayFromElement<IOperation, 2>(Scale(1.0));
    modifyOperations(ops8);
    // 1.0 * 1.0 * 10.0 = 10.0
    outputBuffer[8] = applyOperations(ops8, 1.0); // CHECK: 10

    // Test 9: Chained out parameter calls
    var pipeline2 : Array<IOperation, 4>;
    buildPipeline(3.0, pipeline2);
    // ((2.0 * 3.0 + 1.0) * 0.5 - 2.0) = ((6 + 1) * 0.5 - 2.0) = 1.5
    outputBuffer[9] = processWithPipeline(pipeline2, 2.0); // CHECK: 1.5
}
