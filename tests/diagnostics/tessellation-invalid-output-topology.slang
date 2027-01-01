//TEST:SIMPLE(diag=HULL): -entry hullMain_triangle -stage hull -target spirv
//TEST:SIMPLE(diag=DOMAIN): -entry domainMain_triangle -stage domain -target spirv

struct Out
{
    var x : float;
}

struct PatchConst
{
    [SystemValue("TessFactor")] var EdgeTessFactor : float[3];
    [SystemValue("InsideTessFactor")] var InsideTessFactor : float;
}

func patchConst() -> PatchConst
{
    var o : PatchConst;
    o.EdgeTessFactor[0] = 1;
    o.EdgeTessFactor[1] = 1;
    o.EdgeTessFactor[2] = 1;
    o.InsideTessFactor = 1;
    return o;
}

[shader("hull")]
[domain("tri")]
[partitioning("integer")]
[outputtopology("triangle")]
/*HULL:
 ^^^^^^^^^^^^^^ invalid output topology
 ^^^^^^^^^^^^^^ Invalid output topology 'triangle' for stage 'hull', must be one of: 'point', 'line', 'triangle_cw', 'triangle_ccw'
*/
[outputcontrolpoints(3)]
[patchconstantfunc("patchConst")]
entry_point hullMain_triangle(result : out Out)
{
    var o : Out;
    o.x = 0;
    { result = o; return; }
}

[shader("domain")]
[domain("tri")]
[outputtopology("triangle")]
/*DOMAIN:
 ^^^^^^^^^^^^^^ invalid output topology
 ^^^^^^^^^^^^^^ Invalid output topology 'triangle' for stage 'domain', must be one of: 'point', 'line', 'triangle_cw', 'triangle_ccw'
*/
entry_point domainMain_triangle(
    patchConstants : PatchConst,
    patch : OutputPatch<Out, 3>,
    [SystemValue("DomainLocation")] bary : float3, [SystemValue("Position")] result : out float4)
{
    { result = float4(bary.x, bary.y, bary.z, patchConstants.InsideTessFactor); return; }
}
