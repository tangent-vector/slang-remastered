//TEST:COMPARE_COMPUTE(targets=all):

// Tests operator overloading works in user space.

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

struct Vec2d
{
    var x : float; var y : float;
}

func +(a : Vec2d, b : Vec2d) -> Vec2d
{
    return Vec2d(a.x + b.x, a.y + b.y);
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var index : int = dispatchThreadID.x;

    var a : Vec2d = Vec2d(1, -index + 3);
    var b : Vec2d = Vec2d(index - 4, index * index);

    var c : Vec2d = a + b;

    var r : int = int(c.x + c.y);

    outputBuffer[dispatchThreadID.x] = int(r);
}
