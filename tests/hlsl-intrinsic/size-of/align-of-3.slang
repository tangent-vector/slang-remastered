
//TEST:COMPARE_COMPUTE(targets=all):

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0], stride=4):out,name outputBuffer

param outputBuffer : RWStructuredBuffer<int>;


func getParamSize(v : uint3) -> int
{
    return alignof(v);
}

// On some targets inout might be passed via a pointer.
// With "natural" layout size must be the same across all targets.
// The parameter passing semantic is "value in/value out", so the size
// will always be the size of the *value* regardless. So uint3 in this case.
func getParamSizeWithDirection(v : uint3) -> int
{
    return alignof(v);
}

struct TestThis : IDefaultInitializable
{
    func getSize() -> int
    {
        return alignof(This);
    }

    var a : float;
    var b : int[2];
}

@Compile let staticConstValueA : float4 = float4(-1);

[shader("compute")]
[numthreads(8, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    let idx : int = asint(dispatchThreadID.x);

    var doub : double = 13.0;
    var u16 : uint16_t = 10;

    var vec : uint3 = uint3(0);

    var size : int = 0;
    switch (idx)
    {
        case 0:     size = alignof(doub); break;
        case 1:     size = alignof(u16); break;
        case 2:     size = alignof(nullptr); break;
        case 3:     size = alignof(void); break;

        case 4:     size = getParamSizeWithDirection(vec); break;
        case 5:     size = getParamSize(vec); break;

        case 6:     size = alignof(staticConstValueA); break;
        case 7:
        {
            var t : TestThis;
            size = t.getSize();
            break;
        }
        default:    size = -1; break;
    }

    outputBuffer[idx] = size;
}
