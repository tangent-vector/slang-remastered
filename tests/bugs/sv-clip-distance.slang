// sv-clip-distance.slang


//CHECK: out float  gl_ClipDistance[2];
//CHECK: gl_ClipDistance[0] =
//CHECK: gl_ClipDistance[1] =

//TEST:SIMPLE(filecheck=SPIRV): -profile sm_5_0 -stage vertex -entry mainVertex -target spirv-asm

//SPIRV-DAG: OpCapability Shader
//SPIRV-DAG: OpCapability ClipDistance

struct VertexInput 
{
    var position : float3; 
}

struct VertexOutput
{ 
    [SystemValue("Position")] var position : float4; 
    
    [SystemValue("ClipDistance", 0)] var clip0 : float;
    [SystemValue("ClipDistance", 1)] var clip1 : float; 
} 

[shader("vertex")]
entry_point mainVertex(vi : VertexInput, result : out VertexOutput) 
{ 
    var vo : VertexOutput;

    vo.position = float4(vi.position, 1);
    vo.clip0 = vi.position.x / 10;
    vo.clip1 = vi.position.z * 2;
    
    { result = vo; return; } 
} 

