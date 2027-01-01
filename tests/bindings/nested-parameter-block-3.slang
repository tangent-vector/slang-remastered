// nested-parameter-block-3.slang
//
// Same as nest-parameter-block-2, the only difference is that we added member methods
// to ParameterBlock element types to exercise the legalization logic of method calls.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type


struct CB
{
    var value : uint4;
}

struct MaterialSystem
{
    var cb : CB;
    var data : RWStructuredBuffer<uint4>;
    func readData() -> uint4 { return data[0]; }
}

struct Scene
{
    var sceneCb : CB;
    var data : RWStructuredBuffer<uint4>;
    var material : ParameterBlock<MaterialSystem>;
    func readMaterialData() -> uint4 { return material.readData(); }
}

//TEST_INPUT: set scene = new Scene { { {1,2,3,4} }, ubuffer(data=[1 2 3 4], stride=4), new MaterialSystem {{ {1,2,3,4} }, ubuffer(data=[1 2 3 4], stride=4)} }
param scene : ParameterBlock<Scene>;

struct MyBuffer
{
    var resultBuffer : RWStructuredBuffer<uint>;
}
//TEST_INPUT: set pb2 = new MyBuffer { out ubuffer(data=[0 0 0 0], stride=4) }
param pb2 : ParameterBlock<MyBuffer>;

// Main entry-point. Applies the transformation encoded by `transformer`
// to all elements in `buffer`.
[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain([SystemValue("DispatchThreadID")] sv_dispatchThreadID : uint3)
{
    // CHECK: type: uint32_t
    // CHECK-NEXT: 4
    // CHECK-NEXT: 2
    pb2.resultBuffer[0] = scene.sceneCb.value.x + scene.data[0].x + scene.material.cb.value.x + scene.material.data[0].x;
    pb2.resultBuffer[1] = scene.readMaterialData().y;
}
