//TEST:SIMPLE(diag=CHECK):-target spirv -conformance "Impl:NonExistentInterface=0"

interface IFoo { func get() -> int; }
struct Impl : IFoo { func get() -> int { return 1; } }

param out : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain() { out[0] = 0; }

//CHECK: invalid conformance option 'Impl:NonExistentInterface=0', type 'NonExistentInterface' is not found.
