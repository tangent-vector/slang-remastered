//TEST:SIMPLE(filecheck=CHECK_SPV):-stage fragment -entry main -target spirv

// CHECK_SPV: OpDecorate %x NonWritable
param x : StructuredBuffer<uint>;

// CHECK_SPV: OpDecorate %y NonWritable
param y : ByteAddressBuffer;

[shader("fragment")]
entry_point main([SystemValue("Target")] result : out float4)
{
    { result = float4(float(x[0] + y.Load<uint>(0))); return; }
}