// rw-buffer.slang

// Confirm that writing into a `RWBuffer` generates appropriate GLSL/SPIR-V.

//TEST:SIMPLE(filecheck=CHECK): -profile ps_5_0 -entry main -target spirv-assembly
//TEST:SIMPLE(filecheck=CHECK): -profile ps_5_0 -entry main -target spirv-assembly

param buffer : RWBuffer<float>;
param inBuffer : Buffer<float>;

[shader("fragment")]
entry_point main(u : float, idx : int, [SystemValue("Target")] result : out float4)
{
    // CHECK-DAG: OpImageQuerySize

    // CHECK-DAG: OpImageRead

    // CHECK-DAG: OpImageFetch

    // CHECK-DAG: OpImageWrite

    var s1 : uint; var s2 : uint;
    buffer.GetDimensions(s1);
    buffer.GetDimensions(s2);

	buffer[idx] = buffer[idx] + inBuffer[idx] + s1 + s2;
	{ result = float4(u); return; }
}
