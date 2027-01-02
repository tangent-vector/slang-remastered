//TEST:SIMPLE(filecheck=CHECK): -target spirv

// ViewIndex builtin should be declared twice, once for vertex and once for fragment shader.
// Because the fragment shader builtin needs Flat, and vertex shader does not.

// CHECK: OpDecorate %{{.*}} BuiltIn ViewIndex
// CHECK: OpDecorate %{{.*}} BuiltIn ViewIndex

[shader("vertex")]
entry_point vert([SystemValue("ViewID")] _viewportIndex : int, [SystemValue("Position")] result : out float4)
{
    { result = float4(float(_viewportIndex)); return; }
}

[shader("fragment")]
entry_point frag([SystemValue("ViewID")] _viewportIndex : int, [SystemValue("Target")] result : out float4)
{
    { result = float4(float(_viewportIndex), 0, 0, 1); return; }
}