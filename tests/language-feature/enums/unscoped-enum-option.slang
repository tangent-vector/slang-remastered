//TEST:SIMPLE(filecheck=CHECK): -target spirv -unscoped-enum

// CHECK: OpEntryPoint

enum Color
{
    Red,Green,Blue
}

param buffer : RWStructuredBuffer<int>;
[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main([SystemValue("DispatchThreadID")] id : int)
{
    if (id == Red)
    {
        buffer[0] = Green;
    }
    buffer[1] = Blue;
}
