// raygen.slang

//TEST:COMPARE_COMPUTE_EX(targets=vk):-rt -output-using-type -compute-dispatch 4,1,1

//TEST_INPUT:ubuffer(data=[0 0 0 0],stride=4):name gOutput,out

param gOutput : RWStructuredBuffer<int>;

[shader("raygeneration")]
entry_point raygenMain()
{
    var tid : uint3 = DispatchRaysIndex();

    gOutput[tid.x] = int(tid.x*11);
}
