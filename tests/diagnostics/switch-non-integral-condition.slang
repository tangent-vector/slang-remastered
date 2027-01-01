//TEST:SIMPLE(diag=CHECK):-target spirv -stage compute -entry computeMain

param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    var f : float = float(tid.x);
    switch (f)
//CHECK:    ^ error E30607
//CHECK:    ^ 'switch' condition must be of an integer or enum type, but is of type 'float'
    {
    case 1:
        outputBuffer[0] = 1;
        break;
    default:
        outputBuffer[0] = 0;
        break;
    }
}
