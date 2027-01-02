//TEST:SIMPLE(filecheck=CHECK):-target spirv

// CHECK: OpCapability Int64Atomics

@Group var atomicVariable : Atomic<uint64_t>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main([SystemValue("DispatchThreadID")] threadId : uint3)
{
    var value : uint64_t = uint64_t(4ll);
    atomicVariable.store(value);
}