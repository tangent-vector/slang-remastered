//TEST:COMPILE: tests/bugs/gh-11021-dxil-default-profile.slang -target spirv -whole-program -o tests/bugs/gh-11021-dxil-default-profile-whole-program.dxil
//TEST:COMPILE: tests/bugs/gh-11021-dxil-default-profile.slang -target spirv -o tests/bugs/gh-11021-dxil-default-profile.dxil

// CS: define void @computeMain()

// SM60: !dx.shaderModel = !{![[SM:[0-9]+]]}
// SM60: ![[SM]] = !{!"cs", i32 6, i32 0}

// SM65: !dx.shaderModel = !{![[SM:[0-9]+]]}
// SM65: ![[SM]] = !{!"cs", i32 6, i32 5}

// LIB: !dx.shaderModel = !{![[SM:[0-9]+]]}
// LIB: ![[SM]] = !{!"lib", i32 6, i32 3}

// LIB68: !dx.shaderModel = !{![[SM:[0-9]+]]}
// LIB68: ![[SM]] = !{!"lib", i32 6, i32 8}

param buffer0 : StructuredBuffer<float>;
param buffer1 : StructuredBuffer<float>;
param result : RWStructuredBuffer<float>;

struct VertexOutput
{
    [SystemValue("Position")] var position : float4;
    var color : float4;
}

[shader("vertex")]
entry_point vsMain(position : float3, result : out VertexOutput)
{
    var output : VertexOutput;
    output.position = float4(position, 1.0);
    output.color = float4(position, 1.0);
    { result = output; return; }
}

[shader("fragment")]
entry_point psMain(input : VertexOutput, [SystemValue("Target")] result : out float4)
{
    { result = input.color; return; }
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] threadId : uint3)
{
    var index : uint = threadId.x;
    result[index] = buffer0[index] + buffer1[index];
}
