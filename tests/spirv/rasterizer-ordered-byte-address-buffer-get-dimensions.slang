//TEST:SIMPLE(filecheck=CHECK):-target spirv-asm -entry fragMain -stage fragment

// A `RasterizerOrderedByteAddressBuffer` that is reached only through `GetDimensions` and
// `InterlockedAdd` produces `GetEquivalentStructuredBuffer` and no load or store, so the
// buffer's type is what makes byte-address buffer legalization run for SPIR-V.

param buf : RasterizerOrderedByteAddressBuffer;

// CHECK: OpDecorate %buf Binding 0
// CHECK: %buf = OpVariable
// CHECK: OpArrayLength
// CHECK: OpAtomicIAdd

[shader("fragment")]
entry_point fragMain([SystemValue("Target")] result : out float4)
{
    var dim : uint;
    buf.GetDimensions(dim);
    var orig : uint;
    buf.InterlockedAdd(0, 1, orig);
    { result = float4(float(dim), float(orig), 0, 1); return; }
}
