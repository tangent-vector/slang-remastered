//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type
module user;

import lib;

//TEST_INPUT: set myVar = 444
[MyAttr(2)]
param myVar : int;

//TEST_INPUT: set output = out ubuffer(data=[0], stride=4)
param output : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    // CHECK: 444
    output[0] = myVar;
}