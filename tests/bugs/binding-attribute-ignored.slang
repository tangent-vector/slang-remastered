// binding-attribute-ignored.slang
// Test that binding attributes on uniforms that get packed into the default uniform buffer trigger a warning

//TEST:SIMPLE(filecheck=CHECK):-target spirv

//CHECK-DAG: warning{{.*}}39071
//CHECK-DAG: g_position
[vk.binding(1, 2)]
param g_position : float4;

//CHECK-DAG: warning{{.*}}39071
//CHECK-DAG: g_transform
[vk.binding(3, 1)]
param g_transform : float4x4;

// This won't trigger a warning because it's a texture (not packed into default uniform buffer)
[vk.binding(0, 0)]
param g_texture : Texture2D;

[shader("vertex")]
entry_point main(pos : float4, [SystemValue("POSITION")] result : out float4)
{
    { result = g_position; return; }
} 