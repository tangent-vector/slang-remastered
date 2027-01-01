// Test that let and var declarations without explicit types preserve differentiable
// context when checking initializer expressions. This ensures that calls in
// initializers (like dot) get properly marked as differentiable and can propagate
// derivatives correctly

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[Differentiable]
func test_let_without_type(q : float3) -> float
{
    let x = dot(q, q);
    return x;
}

[Differentiable]
func test_var_without_type(q : float3) -> float
{
    var x = dot(q, q);
    if (x < 0) {
        x = 0.0;
    }
    return x;
}

[Differentiable]
func test_let_with_type(q : float3) -> float
{
    var x : float = dot(q, q);
    return x;
}

[Differentiable]
func test_var_with_type(q : float3) -> float
{
    let x : float = dot(q, q);
    return x;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    // Use dispatchThreadID.x to make q a runtime value and prevent constant folding
    var q : float3 = float3(float(dispatchThreadID.x) + 1.0, 2.0, 3.0);

    // Test that all variants compile and can be differentiated
    // Expected: q·q = 1² + 2² + 3² = 1 + 4 + 9 = 14
    // CHECK: 14.000000
    outputBuffer[0] = test_let_without_type(q);
    // CHECK: 14.000000
    outputBuffer[1] = test_var_without_type(q);
    // CHECK: 14.000000
    outputBuffer[2] = test_let_with_type(q);
    // CHECK: 14.000000
    outputBuffer[3] = test_var_with_type(q);
}
