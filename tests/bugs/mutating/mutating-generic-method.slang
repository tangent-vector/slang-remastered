//TEST:COMPARE_COMPUTE(targets=all):

// Confirm that a generic method marked `[mutating]`
// produces an `inout` parameter for `this`.

interface IGenerator
{
    [mutating] func generate() -> int;
}

struct SimpleGenerator : IGenerator
{
    var state : int = 0;

    [mutating] func generate() -> int { return state++; }
}


struct Reducer
{
    var state : int = 0;
    [mutating] func update<S : IGenerator>(g : inout S)
    {
        state = (state << 8) | state;
        state = state + g.generate();
    }
}

func test(val : int) -> int
{
    var g : SimpleGenerator = SimpleGenerator(0);
    var r : Reducer = Reducer(val+1);

    r.update(g);
    r.update(g);

    return r.state;
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out, name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var tid : int = dispatchThreadID.x;
    var val : int = test(tid);
    outputBuffer[tid] = val;
}
