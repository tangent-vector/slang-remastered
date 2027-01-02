// enum-conversion2.slang

//TEST:COMPARE_COMPUTE(targets=all):

// More significant stress testing of `enum` types

enum Flower
{
	Rose,
	Violet,
	Tulip,
	Orchid,
	Chrysanthemum,
}

func test(val : int) -> int
{
	var a : Flower = Flower(val);
	var b : Flower = Flower(uint(val));

	var x : uint = uint(a);
	var y : int = int(b);

	var z : uint = (x + uint(y))/2 + uint(Flower.Violet);

	var c : Flower = Flower(z);
	return int(c);
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var tid : uint = dispatchThreadID.x;

    var val : int = int(tid);
    val = test(val);

    outputBuffer[tid] = val;
}