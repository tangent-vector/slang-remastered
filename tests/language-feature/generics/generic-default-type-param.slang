// Test generic type parameters with default type values.
// When no explicit type argument is provided, the default type should be used.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

struct Holder<T = int>
{
    var value : T;

    func getValue() -> T { return value; }
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    // Use default type (int) by omitting type argument
    var defaultHolder : Holder<>;
    defaultHolder.value = 42;
    outputBuffer[0] = defaultHolder.getValue();
    // CHECK: 42

    // Explicit type argument overrides the default
    var explicitHolder : Holder<int>;
    explicitHolder.value = 99;
    outputBuffer[1] = explicitHolder.getValue();
    // CHECK: 99

    // Default type used in arithmetic to exercise type-specific behavior
    var arithHolder : Holder<>;
    arithHolder.value = 7;
    outputBuffer[2] = arithHolder.getValue() * 3;
    // CHECK: 21

    // Non-int explicit type (float) to verify default isn't hardcoded
    var floatHolder : Holder<float>;
    floatHolder.value = 3.14;
    outputBuffer[3] = int(floatHolder.getValue() * 10);
    // CHECK: 31
}
