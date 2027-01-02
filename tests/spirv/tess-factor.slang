//TEST:SIMPLE(filecheck=CHECK): -target spirv -stage domain

// CHECK: TessLevelInner

struct HS_CONTROL_POINT_OUTPUT
{
    var Position : float4;
    var TexCoord : float2;
}

struct HS_CONSTANT_DATA_OUTPUT
{
    [SystemValue("TessFactor")] var EdgeTessFactor : float[4];
    [SystemValue("InsideTessFactor")] var InsideTessFactor : float[2];
}


struct DS_OUTPUT
{
    [SystemValue("Position")] var Position : float4;
    var TexCoord : float2;
}

// Domain Shader (DS)
[domain("quad")]
func main(input : HS_CONSTANT_DATA_OUTPUT, patch : OutputPatch<HS_CONTROL_POINT_OUTPUT, 4>, [SystemValue("DomainLocation")] uv : float2) -> DS_OUTPUT
{
    var output : DS_OUTPUT;
    output.Position = float4(input.EdgeTessFactor[0]);
    output.TexCoord = float2(input.InsideTessFactor[0]);
    return output;
}