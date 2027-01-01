//TEST:SIMPLE(filecheck=CHECK):-target spirv

func test(arr : int[32]) -> int {
    var sum : int = 0;
    for (var i : int = 0; i < 32; i++) sum += arr[i];
    return sum;
}

param gArr : int[32];
param result : int*;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    // CHECK-NOT: OpCompositeConstruct
    *result = test(gArr);
}