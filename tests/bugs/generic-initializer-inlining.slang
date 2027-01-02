//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):

// CHECK:      1
// CHECK-NEXT: 0
// CHECK-NEXT: 0
// CHECK-NEXT: 0

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

struct C<T>
{
    [ForceInline]
    init<U>(value : U)
    {
        for (var i : int = 0; i < 1; ++i)
        {}
    }
}

@Strand var c : C<int> = C<int>(1);

func use<T>(x : T) -> int
{
    return 1;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("GroupIndex")] i : uint)
{
    outputBuffer[0] = uint(use(c));
}

