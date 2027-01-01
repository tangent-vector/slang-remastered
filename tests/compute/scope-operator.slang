// scope.slang
//TEST:COMPARE_COMPUTE(targets=all):

// Confirm that scoping on enums and types works

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

enum Color
{
    Red,
    Green = 2,
    Blue,
}

struct Thing
{
    var a : int;
    struct Another
    {
        var b : int;
    }
}

func test(val : int) -> int
{
    var val : int = val;
    var c : Color = Color.Red;

    var another : Thing.Another;
    another.b = 20;

    if(val > 1)
    {
        c = Color.Green;
    }

    if(c == Color.Red)
    {
        if((val & 1) != 0)
        {
            c = Color.Blue;
        }
    }

    switch(c)
    {
    case Color.Red:
        val = 1;
        break;

    case Color.Green:
        val = 2;
        break;

    case Color.Blue:
        val = 3;
        break;

    default:
        val = -1;
        break;
    }

    return (val << 4) + int(c) + another.b - 20;
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var tid : uint = dispatchThreadID.x;

    var val : int = int(tid);
    val = test(val);

    outputBuffer[tid] = val;
}