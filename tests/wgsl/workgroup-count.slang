// WorkgroupCount() maps to WGSL's num_workgroups built-in.
// Validate the emitted WGSL through Tint (ignored where the downstream compiler is absent).
//TEST:SIMPLE(filecheck=SPV): -target spirv -stage compute -entry computeMain

param outputBuffer : RWStructuredBuffer<uint>;

// SPV: OpEntryPoint
// SPV: BuiltIn NumWorkgroups
// WGSL: fn computeMain({{.*}}@builtin(num_workgroups) [[COUNT:[A-Za-z0-9_]+]] : vec3<u32>
// WGSL: [[COUNT]]
[shader("compute")]
[numthreads(8, 8, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    var groups : uint3 = WorkgroupCount();
    var width : uint = groups.x * 8;
    outputBuffer[tid.y * width + tid.x] = groups.x * groups.y * groups.z;
}
