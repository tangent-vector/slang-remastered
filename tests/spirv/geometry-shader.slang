//TEST:SIMPLE(filecheck=CHECK):-entry gsMain -stage geometry -target spirv

struct GsOut
{
    var uv : float2;
    var texelPos : float2;
    [SystemValue("Position")] var posH : float4;
}

// CHECK-DAG: OpEntryPoint Geometry %gsMain "main" %[[OUT1:[A-Za-z0-9_]+]] %[[OUT2:[A-Za-z0-9_]+]] %gl_Position
// CHECK-DAG:          %[[OUT1]] = OpVariable %_ptr_Output_v2float Output
// CHECK-DAG:          %[[OUT2]] = OpVariable %_ptr_Output_v2float Output
// CHECK-DAG: %gl_Position = OpVariable %_ptr_Output_v4float Output

// CHECK-DAG: OpExecutionMode %gsMain Invocations 1
// CHECK-DAG: OpExecutionMode %gsMain OutputTriangleStrip
// CHECK-DAG: OpExecutionMode %gsMain Triangles
// CHECK-DAG: OpExecutionMode %gsMain OutputVertices 15

// Optimized SPIR-V can serialize the inner loop's exit block, which contains
// OpEndPrimitive, before the loop body even though the branches execute it afterward.
// CHECK-DAG: OpStore %gl_Position
// CHECK-DAG: OpEmitVertex
// CHECK-DAG: OpEndPrimitive

[shader("geometry")]
[maxvertexcount(15)]
entry_point gsMain([SystemValue("PrimitiveID")] triIdx : uint, outStream : inout TriangleStream<GsOut>)
{
    for (var j : int = 0; j < 5; j++)
    {
        for (var i : int = 0; i < 3; i++)
        {
            var v : GsOut;
            v.uv = float2(float(j),float(i));
            v.texelPos = float2(0,0);
            v.posH = float4(float(j), float(i), 1, 1);
            outStream.Append(v);
        }
        outStream.RestartStrip();
    }
}
