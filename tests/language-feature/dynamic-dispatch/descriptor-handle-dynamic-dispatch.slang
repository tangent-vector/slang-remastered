// TODO(#13753): Remove `no-downstream-validation` when the Metal output compiles. The Metal compiler rejects
// the casts between a `DescriptorHandle` and `ulong`: "cannot convert 'const texture2d<float, access::sample>'
// to 'ulong'". #13695 tracks the `as_type` casts in the same output.
//TEST:SIMPLE(filecheck=SPV): -target spirv


// Test that DescriptorHandle<T> types can be used with dynamic dispatch
// This addresses issue #9131

// SPV: %computeMain
// HLSL: ResourceDescriptorHeap[{{.*}}]
// HLSL: SamplerDescriptorHeap[{{.*}}]
// DXIL: computeMain
// CUDA: computeMain
// MTL: computeMain

public interface ILight {
    func sample(direction : float2) -> float2;
}

public struct LightDescriptor {
    var lightType : LightType;
    var dataOffset : uint;
}

public enum LightType : uint {
    Point = 0,
    Area = 1,
    Spot = 2,
    Dome = 3,
}

public struct DomeLight : ILight {
    var hdrTexture : DescriptorHandle<Texture2D<float4>>;
    var pdfTexture : DescriptorHandle<Texture2D<float>>;
    var sampledDirectionsTexture : DescriptorHandle<Texture2D<float2>>;
    var linearSampler : DescriptorHandle<SamplerState>;
    var pointSampler : DescriptorHandle<SamplerState>;
    var bufferData : DescriptorHandle<StructuredBuffer<float2>>;

    func sample(direction : float2) -> float2 {
        return hdrTexture.Sample(linearSampler, direction).rg + bufferData[0];
    }
}

public struct NullLight : ILight {
    func sample(direction : float2) -> float2 {
        return float2(0.0, 0.0);
    }
}

/**
 * Reads from light buffer to create
 * a light object based on its descriptor.
 */
public struct LightFactory {
    public static func getLight(desc : LightDescriptor, lightData : ByteAddressBuffer) -> ILight {
        switch (desc.lightType) {
        case LightType.Dome:
            return lightData.Load<DomeLight>(desc.dataOffset);
        default:
            return NullLight();
        }
    }
}

// Required so the compiler doesn't optimize everything away.
[vk.binding(0, 0)]
param lightData : ByteAddressBuffer;

[vk.binding(1, 0)]
param descriptors : StructuredBuffer<LightDescriptor>;

param outputBuffer : RWStructuredBuffer<float2>;

[shader("compute")]
[numthreads(4, 4, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] id : uint3)
{
    var desc : LightDescriptor = descriptors[id.x];

    // Force the compiler to resolve the factory logic
    var light : ILight = LightFactory.getLight(desc, lightData);
    var color : float2 = light.sample(float2(0.0, 0.0));

    outputBuffer[id.x] = color;
}
