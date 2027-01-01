// Verifies that reserved descriptor-set values are rejected
// before they can truncate through the compiler's internal `int`
// option storage.

//TEST:SIMPLE(filecheck=CHECK,exit-code=1):-target spirv-asm -stage compute -entry computeMain -profile spirv_1_5 -trace-coverage -trace-coverage-reserved-space 2147483648
//TEST:SIMPLE(filecheck=CHECK,exit-code=1):-target spirv-asm -stage compute -entry computeMain -profile spirv_1_5 -trace-function-coverage -trace-coverage-reserved-space 2147483648
//TEST:SIMPLE(filecheck=CHECK,exit-code=1):-target spirv-asm -stage compute -entry computeMain -profile spirv_1_5 -trace-branch-coverage -trace-coverage-reserved-space 2147483648

//CHECK: option '-trace-coverage-reserved-space' expects a value in range 0..2147483647, but got '2147483648'

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    if (tid.x == 0)
    {
        var x : int = 1 + 2;
    }
}
