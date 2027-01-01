implementing c;

func f() -> int
{
    return helperFunc();
}

param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    outputBuffer[0] = f();
}
