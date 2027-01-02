//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type -Xslang -Wno-41020

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

//
// Test struct fields with array of optional interface types, with multiple
// implementations for the interface.
//

public interface Term
{
    func evaluate(u : float4) -> float4;
}

public struct Sum
{
    var terms : Optional<Term>[16];
    var count : uint;

    public init()
    {
        count = 0;
        for (var i : uint = 0; i < 16; i++)
            terms[i] = none;
    }

    [mutating]
    public func add(term : Term)
    {
        terms[count] = term;
        count += 1;
    }

    public func evaluate(u : float4) -> float4
    {
        var val : float4 = float4(0.0f);

        for (var i : uint = 0; i < count; i++)
        {
            if (let termOpt = terms[i])
                val += termOpt.evaluate(u);
        }

        return val;
    }
}

public struct Multiply : Term
{
    var factor : float;
    public init(factor : float) { this.factor = factor; }
    public func evaluate(u : float4) -> float4 { return u * factor; }
}

public struct Pow : Term
{
    var exponent : int;
    public init(exponent : int) { this.exponent = exponent; }
    public func evaluate(u : float4) -> float4 { return pow(u.x, exponent); }
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] threadId : uint3)
{
    {
        var terms : Sum;
        terms.add(Multiply(3.0f));
        terms.add(Pow(2));

        // 0.5 * 3 + (0.5 ^ 2) = 1.5 + 0.25 = 1.75
        outputBuffer[0] = terms.evaluate(float4(0.5)).x; // CHECK: 1.75
    }

    {
        var terms : Sum;
        terms.add(Multiply(4.0f));
        terms.add(Pow(3));
        terms.add(Pow(4));

        // 0.5 * 4 + (0.5 ^ 3) + (0.5 ^ 4) = 2.0 + 0.125 + 0.0625 = 2.1875
        outputBuffer[1] = terms.evaluate(float4(0.5)).x; // CHECK: 2.1875
    }
}