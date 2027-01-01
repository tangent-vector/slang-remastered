// Verify that:
// - The ternary conditional operator with a scalar condition
//   evaluates only the taken branch.
// - The ternary conditional operator with a vector condition
//   evaluates both branches
//
//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type -xslang -Wno-30056
//
// See https://github.com/shader-slang/slang/issues/12173


//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0], stride=4):out,name=output
param output : RWStructuredBuffer<uint>;

@Strand var thenBranches : uint = 0U;
@Strand var elseBranches : uint = 0U;

@Strand var thenBranchesV : uint4 = uint4(0, 0, 0, 0);
@Strand var elseBranchesV : uint4 = uint4(0, 0, 0, 0);

func incV(v : inout uint4) -> uint4
{
    v = v + uint4(1U, 0U, 0U, 0U);
    return v;
}


[shader("compute")]
[numthreads(4,1,1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    // first: check that '?:' does what it's supposed to do for a scalar
    output[tid.x] = tid.x >= 2U ? 4242U : 0U;

    //CHECK: 0
    //CHECK-NEXT: 0
    //CHECK-NEXT: 4242
    //CHECK-NEXT: 4242

    // then: check that '?:' for a scalar is short-circuiting
    void((tid.x >= 2U ? thenBranches++ : elseBranches++));
    output[tid.x + 4U] = (thenBranches * 1000U) + (elseBranches * 2U);

    // CHECK-NEXT: 2
    // CHECK-NEXT: 2
    // CHECK-NEXT: 1000
    // CHECK-NEXT: 1000

    // now check that '?:' does what it's suppose to do for a vector
    output[tid.x + 8U] = (uint4(tid.x) >= uint4(2U) ? 6767U * incV(thenBranchesV) : 1111U * incV(elseBranchesV)).x;
    // CHECK-NEXT: 1111
    // CHECK-NEXT: 1111
    // CHECK-NEXT: 6767
    // CHECK-NEXT: 6767

    // and finally, check that '?:' for a vector is non-short-circuiting
    output[tid.x + 12U] = (thenBranchesV.x * 1000U) + (elseBranchesV.x * 2U);

    // CHECK-NEXT: 1002
    // CHECK-NEXT: 1002
    // CHECK-NEXT: 1002
    // CHECK-NEXT: 1002
}
