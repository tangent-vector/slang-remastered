//TEST:SIMPLE(filecheck=CHECK): -target spirv
//CHECK: OpEntryPoint
//CHECK: OpAtomicIIncrement

struct Test {
    var test : Atomic<int>;
}

param data : RWStructuredBuffer<Test>;

[shader("compute")]
[numthreads(1,1,1)]
public entry_point main() {
    data[0].test.increment();
}
