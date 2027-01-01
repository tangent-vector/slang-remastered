// NV-named GLSL SER wrappers remain tied to SPV_NV_shader_invocation_reorder.

//TEST:SIMPLE(filecheck=CHECK,exit-code=2): -stage raygeneration -entry main -target spirv-assembly -capability spvShaderInvocationReorderEXT -restrictive-capability-check

// CHECK: error[E41013]
// CHECK: Missing capabilities are: 'spvShaderInvocationReorderNV'

import glsl;

[shader("raygeneration")]
entry_point main()
{
    var hit : hitObjectNV;
    var isHit : bool = hitObjectIsHitNV(hit);
}
