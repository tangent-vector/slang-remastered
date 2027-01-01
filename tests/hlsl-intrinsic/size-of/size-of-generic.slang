
//TEST:COMPARE_COMPUTE(targets=all):

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0], stride=4):out,name outputBuffer

param outputBuffer : RWStructuredBuffer<int>;

struct Thing<T>
{
    var t : T;
}

func getVecSize<T>() -> int
{
    return sizeof(vector<T, 4>);
}

func getAtomicSize<T : IAtomicable>() -> int
{
    return sizeof(Atomic<T>);
}

[shader("compute")]
[numthreads(6, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    let idx : int = asint(dispatchThreadID.x);

    var size : int = 0;

    switch (idx)
    {
        case 0:     size = sizeof(Thing<float>); break;
        case 1:     size = sizeof(Thing<float3>); break;
        case 2:     size = sizeof(Thing<matrix<uint, 3, 2>>); break;
        case 3:     size = getVecSize<float>(); break;
        case 4:     size = getAtomicSize<int>(); break;
        case 5:     size = getAtomicSize<uint64_t>(); break;
        default: break;
    }

    outputBuffer[idx] = size;
}
