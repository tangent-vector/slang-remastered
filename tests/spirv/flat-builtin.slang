//TEST:SIMPLE(filecheck=CHECK):-target spirv -entry main -stage fragment
struct PerPrimitive {
    [SystemValue("PrimitiveID")] var primitive_id : int;
    [SystemValue("RenderTargetArrayIndex")] var layer : int;
}

// CHECK: OpDecorate %gl_PrimitiveID Flat
// CHECK: OpDecorate %gl_Layer Flat
[shader("fragment")]
entry_point main(data : PerPrimitive, [SystemValue("Target")] result : out uint) {
    { result = uint(data.primitive_id + data.layer); return; }
}