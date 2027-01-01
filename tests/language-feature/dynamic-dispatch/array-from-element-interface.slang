//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

//
// Test MakeArrayFromElement with interface types
//

public interface ITerm
{
    func evaluate(u : float) -> float;
}

public struct Multiply : ITerm
{
    var factor : float;
    public init(factor : float) { this.factor = factor; }
    public func evaluate(u : float) -> float { return u * factor; }
}

public struct Add : ITerm
{
    var offset : float;
    public init(offset : float) { this.offset = offset; }
    public func evaluate(u : float) -> float { return u + offset; }
}

func sumArray<let N : int>(terms : Array<ITerm, N>, u : float) -> float
{
    var v : float = 0.0f;
    for (var i = 0; i < N; i++)
        v += terms[i].evaluate(u);
    return v;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] threadId : uint3) {

    // Test 1: Create array from single interface-typed element
    var term1 : ITerm = Multiply(3.0f);
    var array1 : Array<ITerm, 4> = makeArrayFromElement<ITerm, 4>(term1);

    // 3 * 0.5 * 4 elements = 6.0
    outputBuffer[0] = sumArray(array1, 0.5); // CHECK: 6

    // Test 2: Create array from another interface implementation
    var term2 : ITerm = Add(2.0f);
    var array2 : Array<ITerm, 3> = makeArrayFromElement<ITerm, 3>(term2);

    // (0.5 + 2) * 3 elements = 7.5
    outputBuffer[1] = sumArray(array2, 0.5); // CHECK: 7.5

    // Test 3: Verify different element counts work
    var array3 : Array<ITerm, 5> = makeArrayFromElement<ITerm, 5>(Multiply(2.0f));

    // 2 * 0.5 * 5 elements = 5.0
    outputBuffer[2] = sumArray(array3, 0.5); // CHECK: 5
}
