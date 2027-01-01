//TEST:COMPARE_COMPUTE(targets=all):

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var idx : int = int(dispatchThreadID.x);

    var a : int3 = int3(idx + 10, idx - 9, idx + 3);
    var b : int3 = int3(idx * 2, idx * 3, idx * 10);

    var t : int3 = int3(0, 0, 0);

    t += max(a, b);
    t += min(a, b);
    t += abs(a);
    t += b % 5;

    t += clamp(a, int3(10), int3(23));

    // Swizzle
    t += a.zyx;
    // Swizzle from scalar
    t += idx.xxx;

    {
        t += int3(a[idx % 3], a[0], b[2]);
    }

    // Writes
    {
        var v : int3 = int3(b[(idx + 1) % 3], b[(idx + 2) % 3], b[(idx + 3) % 3]);
        v[1] += v[0];
        v[idx & 1] += v[2];

        t += v;
    }

    outputBuffer[idx] = t.x + t.y + t.z;
}
