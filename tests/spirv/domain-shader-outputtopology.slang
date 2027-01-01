//TEST:SIMPLE(filecheck=SPIRV_DOMAIN_TRICW):-target spirv -stage domain -entry domainMain_triangle_cw
//TEST:SIMPLE(filecheck=SPIRV_DOMAIN_ISOLINE):-target spirv -stage domain -entry domainMain_isoline_line

// SPIRV_DOMAIN_TRICW-DAG: OpExecutionMode %domainMain_triangle_cw Triangles
// SPIRV_DOMAIN_TRICW-DAG: OpExecutionMode %domainMain_triangle_cw VertexOrderCw

// SPIRV_DOMAIN_ISOLINE-NOT: OutputLinesEXT
// SPIRV_DOMAIN_ISOLINE: OpExecutionMode %domainMain_isoline_line Isolines
// SPIRV_DOMAIN_ISOLINE-NOT: OutputLinesEXT

struct ControlPoint
{
    var position : float3;
}

struct PatchConst
{
    [SystemValue("TessFactor")] var EdgeTessFactor : float[3];
    [SystemValue("InsideTessFactor")] var InsideTessFactor : float;
}

[shader("domain")]
[domain("tri")]
[outputtopology("triangle_cw")]
entry_point domainMain_triangle_cw(
    patchConstants : PatchConst,
    patch : OutputPatch<ControlPoint, 3>,
    [SystemValue("DomainLocation")] bary : float3, [SystemValue("Position")] result : out float4)
{
    var p : float3 = patch[0].position * bary.x + patch[1].position * bary.y + patch[2].position * bary.z;
    { result = float4(p, patchConstants.InsideTessFactor); return; }
}

struct LinePatchConst
{
    [SystemValue("TessFactor")] var EdgeTessFactor : float[2];
}

[shader("domain")]
[domain("isoline")]
[outputtopology("line")]
entry_point domainMain_isoline_line(
    patchConstants : LinePatchConst,
    patch : OutputPatch<ControlPoint, 2>,
    [SystemValue("DomainLocation")] uv : float2, [SystemValue("Position")] result : out float4)
{
    var p : float3 = patch[0].position * (1.0 - uv.x) + patch[1].position * uv.x;
    { result = float4(p, patchConstants.EdgeTessFactor[0]); return; }
}
