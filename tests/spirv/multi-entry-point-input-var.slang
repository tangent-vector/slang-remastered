//TEST:SIMPLE(filecheck=CHECK): -target spirv -fvk-use-entrypoint-name

// CHECK: OpEntryPoint

[shader("vertex")]
entry_point vmain([SystemValue("VertexID")] vertex_id : uint, [SystemValue("Position")] result : out float4) {
  { result = float4(float(vertex_id), 0, 0, 1); return; }
}

[shader("pixel")]
entry_point pmain([SystemValue("Position")] position : float4, [SystemValue("Target")] result : out float4) {
  { result = position; return; }
}