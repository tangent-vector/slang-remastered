//TEST:SIMPLE(filecheck=CHECK): -target spirv -profile spirv_1_3 -g1

// CHECK: OpEntryPoint

public struct PortalView
{
    public var viewOrigin : float3;
}

public struct PortalViews
{
    public var views : PortalView[64];
    public var viewBits : uint;
    public func PortalForStencil(stencil : uint) -> Optional<PortalView>
    {
        // -g1 causes `this` to be preloaded into a local variable for
        // debugging.
        // when emitting code for spirv_1_3 where there is no OpCopyLogical,
        // we have to generate a loop to copy the `views` array from the constant buffer
        // into the local variable for debugging.
        // The loop must be generated before control flow legalization for SPIRV
        // otherwise we will generate invalid SPIRV.
        if ((viewBits & stencil) == 0)
            return none;
        return views[firstbithigh(stencil)];
    }
}

param CPortals : ConstantBuffer<PortalViews>;
param outputBuffer : RWStructuredBuffer<float4>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point main()
{
    if (let portal = CPortals.PortalForStencil(0xff))
    {
        outputBuffer[0] = portal.viewOrigin.x;
    }
}