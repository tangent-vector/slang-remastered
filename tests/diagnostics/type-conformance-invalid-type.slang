//TEST:SIMPLE(diag=CHECK):-target spirv -conformance "NonExistent:IFoo=0"

interface IFoo { func get() -> int; }
struct Impl : IFoo { func get() -> int { return 1; } }

param out : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain() { out[0] = 0; }

//CHECK: invalid conformance option 'NonExistent:IFoo=0', type 'NonExistent' is not found.
