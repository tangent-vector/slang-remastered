//TEST:COMPARE_COMPUTE(targets=all, filecheck=CHECK):

// render-test must report a failure from `RenderTestApp::update` (here, `applyBinding` failing
// because the shader has no parameter named `doesNotExist`) through its result code, rather than
// exiting successfully without producing any output.

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=doesNotExist
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    outputBuffer[tid.x] = 1;
}

//CHECK: result code = 1
//CHECK: could not find shader parameter matching 'doesNotExist'
