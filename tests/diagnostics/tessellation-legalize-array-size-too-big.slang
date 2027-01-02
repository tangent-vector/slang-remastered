//TEST:SIMPLE(filecheck=CHK,exit-code=2):-target spirv-asm -entry hullMain -stage hull

// Tessllation outsie factor must be an array of size 4 or less
// Tessllation inside factor must be an array of size 2 or less

struct HsOut
{
    var pos : float2;
    var hm : float2;
}

struct HscOut
{
    //CHK: error[E30024]: array size mismatch prevents conversion
    [SystemValue("TessFactor")] var EdgeTessFactor : float[5];

    //CHK: error[E30024]: array size mismatch prevents conversion
    [SystemValue("InsideTessFactor")] var InsideTessFactor : float[3];
}

[shader("hull")]
[domain("tri")]
[partitioning("integer")]
[outputtopology("triangle_ccw")]
[outputcontrolpoints(4)]
[patchconstantfunc("constants")]
entry_point hullMain(result : out HsOut)
{
    var o : HsOut;
    o.pos = float2(1);
    o.hm = float2(2);
    { result = o; return; }
}

func constants() -> HscOut
{
    var o : HscOut;
    o.EdgeTessFactor[0] = 1;
    o.EdgeTessFactor[1] = 2;
    o.EdgeTessFactor[2] = 3;
    o.EdgeTessFactor[3] = 4;
    o.EdgeTessFactor[4] = 5;
    o.InsideTessFactor[0] = 0.5;
    o.InsideTessFactor[1] = 0.3;
    o.InsideTessFactor[2] = 0.2;
    return o;
}
