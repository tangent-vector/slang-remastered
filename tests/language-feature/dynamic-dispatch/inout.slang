//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

// Test data-flow through inout parameters (which will require data-flow through 'IRVar' insts)

interface IReserver
{
    [mutating] func reserve(x : uint) -> uint;
}

struct Single : IReserver
{
    var total : uint;
    [mutating] func reserve(x : uint) -> uint
    {
        if (total < x)
        {
            total = 0;
            return total;
        }
        else
        {
            total -= x;
            return x;
        }
    }
}

struct Double : IReserver
{
    var total : uint;
    [mutating] func reserve(x : uint) -> uint
    {
        if (total < 2 * x)
        {
            total = 0;
            return total;
        }
        else
        {
            total -= 2 * x;
            return 2 * x;
        }
    }
}

func make(id : uint, total : uint) -> IReserver
{
    if (id == 0)
        return Single(total);
    else
        return Double(total);
}

func f(obj : inout IReserver, res : uint, x : float) -> float
{
    var y : uint = obj.reserve(res + 1);
    // REPORT: note[E50102]: generated dynamic dispatch code

    return x * float(y);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var obj = make(0, 10);
    outputBuffer[0] = f(obj, 0, 2); // CHECK: 2
    outputBuffer[1] = f(obj, 1, 3); // CHECK: 6
    outputBuffer[2] = f(obj, 0, 4); // CHECK: 4

    obj = make(1, 10);
    outputBuffer[3] = f(obj, 0, 2); // CHECK: 4
    outputBuffer[4] = f(obj, 1, 3); // CHECK: 12
    outputBuffer[5] = f(obj, 0, 4); // CHECK: 8
}