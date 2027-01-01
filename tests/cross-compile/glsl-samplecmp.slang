param shadowMap : Texture2D;
param sampler : SamplerComparisonState;
func main([SystemValue("POSITION")] p : float4) -> float4
{
    return shadowMap.SampleCmp(sampler, float2(0.0), 0.0);
}