// existential-generic-mutating-method.slang

// Test that a generic `[mutating]` method called on an existential writes the mutated value back,
// like a non-generic one does.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

interface ICounter
{
    [mutating] func next() -> int;
    [mutating] func nextN<let N : int>() -> vector<int, N>;
}

struct Counter : ICounter
{
    var s : int;
    [mutating] func next() -> int { return s++; }
    [mutating] func nextN<let N : int>() -> vector<int, N>
    {
        var v : vector<int, N>;
        [ForceUnroll]
        for (var i : int = 0; i < N; i++)
            v[i] = next();
        return v;
    }
}

struct Holder
{
    var c : ICounter;
}

func takeTwo(c : inout ICounter) -> int2
{
    return c.nextN<2>();
}

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0 0 0 0 0 0 0], stride=4)
param outputBuffer : RWStructuredBuffer<int>;

// CHECK: 0
// CHECK-NEXT: 1
// CHECK-NEXT: 2
// CHECK-NEXT: 3
// CHECK-NEXT: 4
// CHECK-NEXT: 5
// CHECK-NEXT: 6
// CHECK-NEXT: 7
// CHECK-NEXT: 8

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : int3)
{
    // Through an `inout` parameter.
    var c : ICounter = Counter(0);
    var a : int2 = takeTwo(c);
    var b : int2 = takeTwo(c);
    outputBuffer[0] = a.x;
    outputBuffer[1] = a.y;
    outputBuffer[2] = b.x;
    outputBuffer[3] = b.y;

    // On a local existential.
    var d : int2 = c.nextN<2>();
    outputBuffer[4] = d.x;
    outputBuffer[5] = d.y;

    // Through a member of a struct.
    var h : Holder;
    h.c = c;
    var e : int2 = h.c.nextN<2>();
    outputBuffer[6] = e.x;
    outputBuffer[7] = e.y;
    outputBuffer[8] = h.c.next();
}
