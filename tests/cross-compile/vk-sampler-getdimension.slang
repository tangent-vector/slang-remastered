// vk-sampler-getdimension.slang

//TEST:SIMPLE(filecheck=CHECK):-target spirv -entry main -stage fragment

//  Input to the fragment shader.
struct PSin
{
  var position : float3;
}

// Output of the fragment shader
struct PSout
{
  [SystemValue("Target")] var color : float4;
}

[vk.binding(1)] param g_Volume : Sampler3D;

// Fragment Shader
[shader("pixel")]
entry_point main(stage : PSin, [SystemValue("IsFrontFace")] isFrontFacing : bool, result : out PSout)
{
  // CHECK: %[[IMG:[A-Za-z0-9_]+]] = OpImage
  // CHECK: OpImageQuerySizeLod %{{.*}} %[[IMG]] %uint_1
  var output : PSout;
  // Find normal at position
  var dim : uint3;
  var levels : uint;
  g_Volume.GetDimensions(1, dim.x, dim.y, dim.z, levels);
  output.color = g_Volume.Sample(float3(dim));

  { result = output; return; }
}
