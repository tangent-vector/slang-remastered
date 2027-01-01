//TEST:SIMPLE(filecheck=CHECK): -target spirv -entry main

// CHECK: BuiltIn ShadingRateKHR
[shader("fragment")]
entry_point main([SystemValue("ShadingRate")] shading_rate : uint, [SystemValue("Target")] result : out uint) {
    { result = shading_rate; return; }
}
