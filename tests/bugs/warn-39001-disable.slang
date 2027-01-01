//TEST:SIMPLE(filecheck=CHECK): -stage compute -profile glsl_450 -target spirv -entry computeMain -warnings-disable 39001

//CHECK-NOT: warning
//CHECK-NOT: note
param outputBuffer : RWStructuredBuffer<float>;
[vk.binding(1,0)] param g_bindlessTexture2D : Texture2D[];
[vk.binding(1,0)] param g_bindlessTexture3D : Texture3D[];

struct GenStruct<T>
{
	var x : T;
}

func test<T>(val : T) -> T
{
	return val;
}


[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
	var tid : uint = dispatchThreadID.x;

	var inVal : float = float(tid);

	var outVal : float = test<float>(inVal);

	outputBuffer[tid] = outVal;
}