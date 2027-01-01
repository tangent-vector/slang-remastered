//TEST:SIMPLE(filecheck=CHECK1): -entry main1 -entry main2 -target spirv -fvk-use-entrypoint-name
//TEST:SIMPLE(filecheck=CHECK2): -target spirv -fvk-use-entrypoint-name


[shader("raygeneration")]
entry_point main1() {}

[shader("raygeneration")]
entry_point main2() {}

[shader("raygeneration")]
entry_point main3() {}

// CHECK1: OpEntryPoint
// CHECK1: OpEntryPoint
// CHECK1-NOT: OpEntryPoint

// CHECK2: OpEntryPoint
// CHECK2: OpEntryPoint
// CHECK2: OpEntryPoint
