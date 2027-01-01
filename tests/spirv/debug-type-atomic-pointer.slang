//TEST:SIMPLE(filecheck=CHECK_SPV): -stage compute -entry computeMain -target spirv -g2


// CHECK_SPV: [[STRING_uint:%[1-9][0-9]*]] = OpString "uint"
// CHECK_SPV: [[TYPE_uint:%[1-9][0-9]*]] = OpExtInst %void %{{[0-9]*}} DebugTypeBasic [[STRING_uint]]

// Debug type qualifier for atomic is 3
// CHECK_SPV: [[TYPE_atomic_uint:%[1-9][0-9]*]] = OpExtInst %void %{{[0-9]*}} DebugTypeQualifier [[TYPE_uint]] %uint_3
// CHECK_SPV: OpExtInst %void %{{[0-9]*}} DebugTypePointer [[TYPE_atomic_uint]]

struct Test {
    var atomicMember : Atomic<uint32_t>;
}

struct PC {
    var atomicMember : Atomic<uint>*;
    var test : Test*;
}

[vk.push_constant]
param pc : PC;

[shader("compute")]
[numthreads(1,1,1)]
public entry_point computeMain() {
    var atomicMember : Atomic<uint32_t>* = pc.atomicMember;
    atomicMember.store(10);

    var test : Test* = pc.test;
    test.atomicMember.store(10);
}
