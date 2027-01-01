//TEST:SIMPLE(filecheck=CHECK): -target spirv

// CHECK-NOT: warning

import attrib;

[Root]
param buffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    buffer[0] = 42;
}