//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type
// nested-parameter-block-2.slang

struct CB
{
    var value : uint4;
}

struct MaterialSystem
{
    var cb : CB;
    var data : RWStructuredBuffer<uint4>;
}

struct Scene
{
    var sceneCb : CB;
    var data : RWStructuredBuffer<uint4>;
    var material : ParameterBlock<MaterialSystem>;
}

//TEST_INPUT: set scene = new Scene { { {1,2,3,4} }, ubuffer(data=[1 2 3 4], stride=4), new MaterialSystem {{ {1,2,3,4} }, ubuffer(data=[1 2 3 4], stride=4)} }
param scene : ParameterBlock<Scene>;

struct MyBuffer
{
    var resultBuffer : RWStructuredBuffer<uint4>;
}
//TEST_INPUT: set pb2 = new MyBuffer { out ubuffer(data=[0 0 0 0], stride=16, count=4) }
param pb2 : ParameterBlock<MyBuffer>;

// Main entry-point. Applies the transformation encoded by `transformer`
// to all elements in `buffer`.
[shader("compute")]
[numthreads(4,1,1)]
entry_point computeMain([SystemValue("DispatchThreadID")] sv_dispatchThreadID : uint3)
{
    // CHECK: type: uint32_t
    // CHECK-NEXT: 4
    // CHECK-NEXT: 4
    // CHECK-NEXT: 4
    // CHECK-NEXT: 4
    // CHECK-NEXT: 5
    // CHECK-NEXT: 5
    // CHECK-NEXT: 5
    // CHECK-NEXT: 5
    // CHECK-NEXT: 6
    // CHECK-NEXT: 6
    // CHECK-NEXT: 6
    // CHECK-NEXT: 6
    // CHECK-NEXT: 7
    // CHECK-NEXT: 7
    // CHECK-NEXT: 7
    // CHECK-NEXT: 7
    pb2.resultBuffer[sv_dispatchThreadID.x] = uint4(sv_dispatchThreadID.x + scene.sceneCb.value.x + scene.data[0].x + scene.material.cb.value.x + scene.material.data[0].x);
}
