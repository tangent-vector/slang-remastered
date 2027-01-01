//TEST:SIMPLE(diag=CHECK): -target spirv

func test<let x : int>() -> float
{
    return test<x>();
//CHECK:          ^ recursion not allowed
//CHECK:          ^ recursion detected in call to 'test', but the current code generation target does not allow recursion.
}

param outputBuffer : RWStructuredBuffer<float>;
[shader("compute")]
[numthreads(1,1,1)]
entry_point main()
{
    outputBuffer[0] = test<1>();
}