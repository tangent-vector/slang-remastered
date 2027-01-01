//TEST:SIMPLE: -target spirv -entry main -stage fragment -capability spvDescriptorHeapEXT -o 13074-static-resource-out-param.spv
//TEST:SIMPLE(filecheck=CHECK): -target spirv-asm -entry main -stage fragment -capability spvDescriptorHeapEXT

// `main` first selects heap resource 0. The nested `loadThenSelectGlobalTexture` call must read that
// binding before changing the selection to heap resource 1, and the final read must use resource 1.
// The checks distinguish the two reads and prove their order: each read is a call to
// `loadGlobalTexture` with the selected heap index, so the first call must carry 0 and the second 1.
// The second call carrying 1 also proves the `out` update to `selectedTexture` was threaded through
// the helper calls: the final read uses the binding the nested helper selected.

//CHECK-LABEL: ; Function main
//CHECK: %[[BEFORE:[A-Za-z0-9_]+]] = OpFunctionCall %v4float %loadGlobalTexture %uint_0
//CHECK: %[[AFTER:[A-Za-z0-9_]+]] = OpFunctionCall %v4float %loadGlobalTexture %uint_1
//CHECK: OpFAdd %v4float %[[BEFORE]] %[[AFTER]]
//CHECK-LABEL: ; Function loadGlobalTexture
//CHECK: %[[INDEX:[A-Za-z0-9_]+]] = OpFunctionParameter %uint
//CHECK: OpUntypedAccessChainKHR {{.*}} %slang_resourceHeap %[[INDEX]]
//CHECK: OpImageFetch %v4float {{.*}} Lod

@Strand var selectedTexture : Texture2D<float4>;

func selectTexture(result : out Texture2D<float4>, index : uint)
{
    result = ResourceDescriptorHeap[index];
}

[noinline]
func selectGlobalTexture(index : uint)
{
    selectTexture(selectedTexture, index);
}

[noinline]
func loadGlobalTexture() -> float4
{
    return selectedTexture.Load(int3(0, 0, 0));
}

[noinline]
func loadThenSelectGlobalTexture(index : uint) -> float4
{
    var result : float4 = loadGlobalTexture();
    selectGlobalTexture(index);
    return result;
}

[shader("fragment")]
entry_point main([SystemValue("Target")] result : out float4)
{
    selectGlobalTexture(0);
    var before : float4 = loadThenSelectGlobalTexture(1);
    var after : float4 = loadGlobalTexture();
    { result = before + after; return; }
}
