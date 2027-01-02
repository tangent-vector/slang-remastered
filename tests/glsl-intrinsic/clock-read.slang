//TEST:SIMPLE(filecheck=SPIRV): -target spirv

// GLSL: GL_ARB_shader_clock : require
// GLSL: GL_ARB_gpu_shader_int64 : require

//SPIRV: OpCapability ShaderClockKHR
//SPIRV: OpExtension "SPV_KHR_shader_clock"
param output : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] id : uint3)
{
    //GLSL: clock2x32ARB
    //SPIRV: OpReadClockKHR %v2uint %uint_3
    output[0] = clock2x32ARB().x;

    //GLSL: clockARB
    //SPIRV: OpReadClockKHR %ulong %uint_3
    var c : uint64_t = clockARB();
    output[1] = float(c);
}
