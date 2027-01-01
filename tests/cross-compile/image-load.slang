// image-load.slang

// This test confirms that `.Load()` on a `RWTexure*`
// gets properly converted to a call to `imageLoad`
// and not just `texelFetch` as it would for a `Texture*`.

//TEST:SIMPLE(filecheck=CHECK): -target spirv -entry main -stage compute
//TEST:SIMPLE(filecheck=CHECK): -target spirv -entry main -stage compute

struct Params
{
	var tex : RWTexture2DArray<float>;
}

param gParams : ParameterBlock<Params>;

[shader("compute")]
entry_point main([SystemValue("DispatchThreadID")] tid : uint3)
{
    // CHECK: OpImageRead
    // CHECK: OpImageWrite
    var f : float = gParams.tex.Load(int3(int2(tid.xy), int(tid.z)));
    gParams.tex[tid] = f + 1.0;
}
