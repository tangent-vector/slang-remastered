//TEST:SIMPLE(filecheck=CHECK): -target spirv

// CHECK: OpAtomicFAddEXT

param bab : RWByteAddressBuffer;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var d : double;
    bab.InterlockedAddF64(0, 1.0, d);
}