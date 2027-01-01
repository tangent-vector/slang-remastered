//TEST:SIMPLE(filecheck=CHECK,exit-code=2): -target spirv -entry computeMain -stage compute -profile sm_5_0

// Test that we diagnose simplified capabilities
// CHECK_IGNORE_CAPS-NOT: E36104
// CHECK-NOT: sm_4_0
// CHECK-NOT: sm_5_0
// CHECK-NOT: sm_5_1
// CHECK: error[E36104]
// CHECK: 'processDataBad' uses undeclared capability 'sm_6_0'


[require(glsl_hlsl_metal_spirv)]
func processDataGood()
{
}

[require(hlsl, sm_6_0)]
func processDataBadNested()
{
    AllMemoryBarrier();
}

[require(hlsl)]
func processDataBad()
{
    processDataBadNested();
}

func myNestedNestedSafeCall()
{
    processDataGood();
}

func myNestedNestedBadCall()
{
    processDataGood();
    processDataBad();
}

func myNestedCall()
{
    myNestedNestedSafeCall();
    myNestedNestedBadCall();
}

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    myNestedCall();
}
