//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type -Xslang -Wno-41020

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

//
// Test tuples of interface types with some concrete elements and
// as struct fields
//

public interface ITerm
{
    func evaluate(u : float4) -> float4;
}

public struct Multiply : ITerm
{
    var factor : float;
    public init(factor : float) { this.factor = factor; }
    public func evaluate(u : float4) -> float4 { return u * factor; }
}

public struct Pow : ITerm
{
    var exponent : int;
    public init(exponent : int) { this.exponent = exponent; }
    public func evaluate(u : float4) -> float4 { return pow(u.x, exponent); }
}

struct MyComputation
{
    var terms : Tuple<ITerm, ITerm, float>;
    var offset : float;

    func doThingOne(u : float4) -> float4
    {
        return ((terms._0.evaluate(u) - terms._1.evaluate(u)) * terms._2) + offset;
    }

    func doThingTwo(u : float4) -> float4
    {
        return ((terms._0.evaluate(u) + terms._1.evaluate(u)) * terms._2) + offset;
    }
}

func sumThingOneAndTwo(terms : Tuple<ITerm, ITerm, ITerm, ITerm, float>, u : float4) -> float4
{
    // comp1 = { (Multiply(4.f), Multiply(20.f), 1.5f), 0.5f }
    var comp1 : MyComputation = MyComputation(terms._0_1_4, 0.5f);

    // comp2 = { (Multiply(10.f), Multiply(4.f), 1.5f), 1.0f }
    var comp2 : MyComputation = MyComputation(terms._2_3_4, 1.0f);

    // = ((4 * 0.5 + 20 * 0.5) * 1.5 + 0.5) + ((10 * 0.5 - 4 * 0.5) * 1.5 + 1.0)
    // = (2 + 10) * 1.5 + 0.5 + (5 - 2) * 1.5 + 1.0
    // = 12 * 1.5 + 0.5 + 3 * 1.5 + 1.0
    // = 18 + 0.5 + 4.5 + 1.0
    // = 24.0
    return comp1.doThingTwo(u) + comp2.doThingOne(u);
}

func modify(terms : inout Tuple<ITerm, ITerm, ITerm, ITerm, float>)
{
    terms._2_1 = makeTuple<ITerm, ITerm>(Multiply(10.0f), Multiply(20.0f));
    terms._4 *= 0.5f;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] threadId : uint3) {

    let pixel = uint2(threadId.x, threadId.y);
    var terms : Tuple<ITerm, ITerm, ITerm, ITerm, float> = Tuple<ITerm, ITerm, ITerm, ITerm, float>(Multiply(4.0f), Pow(3), Multiply(3.0f), Multiply(4.0f), 3.0f);

    modify(terms);

    // After modify:
    // tuple = { Multiply(4.f), Multiply(20.f), Multiply(10.f), Multiply(4.f), 1.5f }
    outputBuffer[0] = sumThingOneAndTwo(terms, float4(0.5)).x; // CHECK: 24.0
}