//TEST:SIMPLE(filecheck=CHECK): -target spirv

// CHECK-NOT: warning

param output : RWStructuredBuffer<half>;
[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    output[0] = 0; // coercion from 0 to half should not result in a warning.
}