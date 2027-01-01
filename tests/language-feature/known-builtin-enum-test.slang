//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0 0], stride=4)
param outputBuffer : RWStructuredBuffer<float>;

// Test that KnownBuiltin attribute works with enum-based system
// Using GeometryStreamAppend enum value (0) for testing
@Compile let GEOMETRY_STREAM_APPEND_BUILTIN : int = 0;

[KnownBuiltin(GEOMETRY_STREAM_APPEND_BUILTIN)]
func testKnownBuiltin()
{
    // This function just needs to exist to test attribute processing
}

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    // Simple test that the code compiles and runs
    outputBuffer[0] = 42.0f;
    // CHECK: 42.0
}