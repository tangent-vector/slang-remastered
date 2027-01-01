//TEST:SIMPLE(filecheck=CHECK): -target spirv -entry computeMain -stage compute

// Test that [noinline] attribute results in DontInline function control in SPIRV

param outputBuffer : RWStructuredBuffer<int>;

// CHECK: %helperFunc = OpFunction {{.*}} DontInline
[noinline]
func helperFunc(x : int) -> int
{
    return x + 1;
}

[numthreads(1, 1, 1)]
[shader("compute")]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    outputBuffer[0] = helperFunc(42);
}
