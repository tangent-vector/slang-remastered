//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECKOUT):-output-using-type

// CHECKOUT:      10
// CHECKOUT-NEXT: 20
// CHECKOUT-NEXT: 30
// CHECKOUT-NEXT: 40

struct Test {
    var f_int : int;
}

param pb_struct : ParameterBlock<Test>;
param u_struct : Test;
param u_struct_array : Test[2];

param results : RWStructuredBuffer<int>;

//TEST_INPUT: set pb_struct = new Test{10};
//TEST_INPUT: uniform(data=[20 0 0 0]):name=u_struct.f_int
//TEST_INPUT: uniform(data=[30 0 0 0]):name=u_struct_array[0].f_int
//TEST_INPUT: uniform(data=[40 0 0 0]):name=u_struct_array[1].f_int

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=results

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    if (any(tid != uint3(0)))
        return;

    results[0] = pb_struct.f_int;
    results[1] = u_struct.f_int;
    results[2] = u_struct_array[0].f_int;
    results[3] = u_struct_array[1].f_int;
}

