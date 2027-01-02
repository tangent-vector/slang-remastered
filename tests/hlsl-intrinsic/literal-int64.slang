// No support for int64_t on D3D11 (no sm 6.0)
// No support with Dx12 with dxbc. Needs SM6.0 + dxil
//TEST:COMPARE_COMPUTE(targets=vk, filecheck=CHK):-render-feature int64

// The expected behavior is that the literal type is the first from the following list
// in which the value can fit:
// - For decimal bases:
//     - `int`
//     - `int64_t`
// - For non-decimal bases:
//     - `int`
//     - `uint`
//     - `int64_t`
//     - `uint64_t`

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<uint64_t>;

[shader("compute")]
[numthreads(10, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var idx : int = int(int64_t(dispatchThreadID.x));

    var v : uint64_t = 0;

    if (idx == 0)
    {
        // Should be 0xffffffffffffffff
        v = -1;
    }
    else if (idx == 1)
    {
        // Should be 0x00000000ffffffff
        v = -1u;
    }
    else if (idx == 2)
    {
        // Should be 0x0000000080000000
        v = 0x80000000u;
    }
    else if (idx == 3)
    {
        // Should be 0x0000000080000000
        var v0 : int64_t = 0x80000000;
        v = uint64_t(v0);
    }
    else if (idx == 4)
    {
        // Should be 0x0000000080000000. Shows hexadecimal literals can represent unsigned 32-bit integers.
        v = 0x80000000;
    }
    else if (idx == 5)
    {
        // Should be 0xffffffffffffffff
        v = ~0;
    }
    else if (idx == 6)
    {
        // Should be 0xffffffffffffffff
        v = uint64_t(~0LL);
    }
    else if (idx == 7)
    {
        // Should be 0x7fffffffffffffff. Shows decimal literals can represent 64-bit integers.
        v = 9223372036854775807;
    }
    else if (idx == 8)
    {
        // Should be 1. Shows decimal literals can represent INT64_MIN or 0x8000000000000000.
        // No warning will be emitted here, since -9223372036854775808 and -2147483648 are
        // handled as exceptional cases for better quality of life.
        //
        // The final value must be correctly set as INT64_MIN and must be negative.
        if (-9223372036854775808 < 0L)
        {
            v = 1;
        }
        else
        {
            v = 0;
        }
    }
    else
    {
        // Should be 0xfaaaaaaabaaaaaaa. Shows hexadecimal literals can represent unsigned 64-bit integers.
        v = 0xfaaaaaaabaaaaaaa;
    }

    outputBuffer[idx] = v;
}

//CHK: result code = 0
//CHK-NOT: warning
