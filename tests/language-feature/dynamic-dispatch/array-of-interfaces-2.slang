//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type -Xslang -Wno-41020

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

//
// Test struct fields with array of optional interface types.
//

public interface Term
{
    func evaluate(u : float4) -> float;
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
    public func add(term : Term, weight : float)
    {
        terms[count] = term;
        count += 1;
    }

    public func evaluate(u : float4) -> float
    {
        if (let termOpt = terms[0])
        {
            return termOpt.evaluate(u);
        }
        else
        {
            return 0.0;
        }
    }
}

public struct Multiply : Term
{
  public func evaluate(u : float4) -> float { return u.x * u.y; }
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] threadId : uint3) {

  let pixel = uint2(threadId.x, threadId.y);
  var terms : Sum;
  terms.add(Multiply(), 1.0);
  outputBuffer[0] = terms.evaluate(float4(0.5)); // CHECK: 0.25
}