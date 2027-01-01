// We can't test on VK or metal, as currently we don't support integer matrix types
//TEST:COMPARE_COMPUTE(targets=vk):
// Not supported in WGSL: Integer matrices

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

func silly<T : __BuiltinIntegerType, let ROWS : int, let COLS : int>(a : matrix<T, ROWS, COLS>, b : inout matrix<T, ROWS, COLS>)
{
    b *= a;
}

func silly2<T : __BuiltinIntegerType, let ROWS : int, let COLS : int>(a : matrix<T, ROWS, COLS>, b : out matrix<T, ROWS, COLS>)
{
    b = a;
}


[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var v : matrix<int, 2, 2> = matrix<int, 2, 2>(1, 2, 3, 4);
    var u : matrix<uint, 2, 2> = matrix<uint, 2, 2>(5, 6, 7, 8);

    var idx : int = int(dispatchThreadID.x);

    var uidx : matrix<uint, 2, 2> = matrix<uint, 2, 2>(idx, idx * idx, idx + idx, idx + 2);

    v += uidx;
    u += idx;

    silly(u, v);
    silly(v, u);

    // Check that detects issues with undefined variables.

    var undef1 : matrix<int, 2, 2>; var undef2 : matrix<int, 2, 2>;          // undefined
    // Downstream compilers detect this
    //silly(u, undef1);
    silly2(u, undef2);

    var added : matrix<uint, 2, 2> = (u + v + undef2);
    var added2 : uint2 = added[0] + added[1];

    outputBuffer[idx] = added2.x + added2.y;
}
