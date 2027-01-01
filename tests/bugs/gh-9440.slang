//TEST:SIMPLE(filecheck=FUNC1): -target spirv -entry func1
//TEST:SIMPLE(filecheck=FUNC2): -target spirv -entry func2
//TEST:SIMPLE(filecheck=FUNC3): -target spirv -entry func3
//TEST:SIMPLE(filecheck=FUNC4): -target spirv -entry func4

struct Results
{
    var a : Optional<Optional<int>>;
    var b : Optional<int>;
    var c : int;
}

param results : RWStructuredBuffer<Results>;

// FUNC1: %func1 = OpFunction
// FUNC1: OpLoad %int %a_value_value
// FUNC1: OpLoad %int %a_value_hasValue
[shader("vertex")]
entry_point func1(a : Optional<Optional<int>>)
{
    var b : Optional<int> = a.value;
    results[0].b = b;
}

// FUNC2: %func2 = OpFunction
// FUNC2: OpAccessChain %_ptr_StorageBuffer__slang_Optional__slang_Optional_int_std430
// FUNC2: OpStore %{{.+}} %int_0
// FUNC2: OpStore %{{.+}} %int_1
// FUNC2: OpStore %{{.+}} %int_1
// FUNC2: OpAccessChain %_ptr_StorageBuffer__slang_Optional_int_std430
// FUNC2: OpStore %{{.+}} %int_0
// FUNC2: OpStore %{{.+}} %int_1
[shader("vertex")]
entry_point func2()
{
    var a : Optional<Optional<int>> = Optional<Optional<int>>(0);
    results[0].a = a;
    var b : Optional<int> = a.value;
    results[0].b = b;
}

// FUNC3: %func3 = OpFunction
// FUNC3: [[RESULT:%[0-9]+]] = OpAccessChain %_ptr_StorageBuffer_int %{{.+}} %int_2
// FUNC3-NEXT: OpStore [[RESULT]] %int_0
[shader("vertex")]
entry_point func3()
{
    var a : int = Optional<Optional<int>>(0).value.value;
    results[0].c = a;
}

// FUNC4: %func4 = OpFunction
// FUNC4: [[RESULT:%[0-9]+]] = OpAccessChain %_ptr_StorageBuffer_int %{{.+}} %int_2
// FUNC4-NEXT: OpStore [[RESULT]] %int_0
[shader("vertex")]
entry_point func4()
{
    var a : Optional<Optional<int>> = Optional<Optional<int>>(0);
    var b : Optional<int> = a.value;
    var c : int = b.value;
    results[0].c = c;
}
