// inner-coverage.slang

//TEST:SIMPLE(filecheck=CHECK):-target spirv -entry main -stage fragment
//TEST:SIMPLE(filecheck=CHECK): -target spirv -entry main -stage fragment

// CHECK: OpCapability FragmentFullyCoveredEXT
// CHECK: OpExtension "SPV_EXT_fragment_fully_covered"
// CHECK: OpEntryPoint Fragment %main "main"
// CHECK: OpDecorate %{{.*}} BuiltIn FullyCoveredEXT

[shader("fragment")]
entry_point main(
    [SystemValue("InnerCoverage")] innerCoverage : uint,
    [SystemValue("Target")] result : out float4)
{
    result = float4(float(innerCoverage));
}
