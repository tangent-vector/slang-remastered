//TEST:SIMPLE(filecheck=CHECK,exit-code=2): -target spirv -stage compute -entry main

// CHECK: undefined identifier

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main([SystemValue("DispatchThreadID")] dtid : uint3)
{
    let index : uint = does_not_exist();
}