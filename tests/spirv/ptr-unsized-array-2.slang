//TEST:SIMPLE(filecheck=CHECK): -target spirv

// CHECK-DAG: %[[cbuffer__t:[A-Za-z0-9_]+]] = OpTypeStruct %_ptr_PhysicalStorageBuffer_uint 
// CHECK-DAG: %light_buffer = OpVariable %_ptr_PushConstant_[[cbuffer__t]] PushConstant

// CHECK: Op{{.*}}AccessChain %_ptr_PushConstant
// CHECK-NEXT: OpLoad
// CHECK-NEXT: OpBitcast %_ptr_PhysicalStorageBuffer

struct LightBuffer {
    var lights : uint8_t[];
}

[vk.push_constant]
param light_buffer : LightBuffer*;

[shader("vertex")]
entry_point vertMain([SystemValue("Position")] result : out float4) {
    { result = float4(light_buffer.lights[0]); return; }
}

[shader("fragment")]
entry_point fragMain(result : out float4) {
    { result = float4(1.0); return; }
}