//TEST:COMPARE_COMPUTE(targets=all):

// When a function is passed a parameter that contains an array, it specialized it as a performance
// improvement for VK. If the struct contained a structured buffer, though it meant that the
// function was specialized to have the structured buffer passed as a parameter. For GLSL/VK based
// targets Slang cannot pass StructuredBuffer types and so would subsequently fail in
// GLSLSourceEmitter::emitSimpleTypeImpl when trying to output the StructuredBuffer type as a parameter
//
// This test, checks that when passing a struct with an array and structured buffer
// code functions as expected.

struct Params
{
    var buffer : RWStructuredBuffer<int>;
    var a : int[2];
}

//TEST_INPUT:ubuffer(data=[9 9 9 9], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

//TEST_INPUT:ubuffer(data=[1 2 3 4], stride=4):name=anotherBuffer
param anotherBuffer : RWStructuredBuffer<int>;
//
func doSomething(params : Params, v : int) -> int
{
    return params.a[v & 1] - v;
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var params : Params;
    params.buffer = anotherBuffer;
    params.a[0] = 1;
    params.a[1] = 2;

	var tid : int = int(dispatchThreadID.x);

	outputBuffer[tid] = doSomething(params, tid);
}