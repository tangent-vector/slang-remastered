// Disable until GetStringHash has a fallback implementation when the parameter
// is not a literal.
//TEST:COMPARE_COMPUTE(targets=all):

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer

param outputBuffer : RWStructuredBuffer<float>;

interface IPrintable
{
    func getHash() -> int;
}

extension String : IPrintable
{
    func getHash() -> int { return getStringHash(this); }
}

func getHash(p : IPrintable) -> int { return p.getHash(); }

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
	var tid : uint = dispatchThreadID.x;

    var hash : int = getHash("Hello World!");

	var inVal : float = float(tid) + float(hash);

	outputBuffer[tid] = inVal;
}
