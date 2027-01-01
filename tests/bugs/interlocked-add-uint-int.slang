//TEST:SIMPLE(filecheck=CHECK): -target spirv -profile glsl_450 -stage compute -entry MainCs -line-directive-mode none
//TEST:SIMPLE(filecheck=CHECK): -target spirv -profile glsl_450 -stage compute -entry MainCs -line-directive-mode none -minimum-slang-optimization

//CHECK: {{.*}} OpAtomicIAdd
param g_InterlockTest : RWBuffer<uint>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point MainCs( [SystemValue("DispatchThreadID")] dispatchThreadID : uint2, [SystemValue("GroupThreadID")] groupThreadID : uint2 )
{
	var nVertexCount : uint = 41;
	var nVertexBufferSize : uint = 40;
	var nVertex : uint = 3;

	InterlockedAdd( g_InterlockTest[ 0 ], nVertexCount, nVertex );

	// Did we overflow?
	if ( nVertex + nVertexCount > nVertexBufferSize )
	{
		InterlockedAdd( g_InterlockTest[ 0 ], -int(nVertexCount) );
	}
}
