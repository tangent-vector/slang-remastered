//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

import my_module;

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=output
param output : RWStructuredBuffer<int>;

[shader("compute")]
entry_point computeMain()
{
    output[0] = f();
    // CHECK: 1
}
