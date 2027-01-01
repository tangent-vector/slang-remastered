//TEST:SIMPLE(filecheck=CHECK_SPIRV):-stage compute -entry main -target spirv

// CHECK_SPIRV: OpExtInstImport "NonSemantic.DebugBreak"
// CHECK_SPIRV: OpExtInst %void {{%[0-9]+}} 1

[vk.spirv_instruction(1, "NonSemantic.DebugBreak")]
func __spvDebugBreak();

[ForceInline]
func __debugbreak() { __spvDebugBreak(); }

[shader("compute")]
[numthreads(1,1,1)]
entry_point main([SystemValue("DispatchThreadID")] tid : uint3)
{
    __debugbreak();
}

