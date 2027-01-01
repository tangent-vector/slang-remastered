//TEST:SIMPLE(filecheck=SPIRV): -stage fragment -entry fragmentMain -target spirv -fvk-use-c-layout
struct A {
    var i : int64_t;
    var f : float;
}

struct B {
    var a : A;
    var b : float;
}

struct FIn
{
    var i0 : Ptr<B>;
    var i1 : Ptr<B>[2][3];
    var c : float;
    var d : float;
}

struct FOut
{
	[SystemValue("Target", 0)] var outputColor : float4;
}

param testBuffer : StructuredBuffer<Ptr<B>, Std430DataLayout>;

[shader("fragment")]
entry_point fragmentMain(input : FIn, result : out FOut)
{

	var output : FOut;
	output.outputColor = float4(input.i0.a.f, input.i0.b, input.i1[0][1].a.f, input.i1[0][1].b)+input.c-input.d;
    output.outputColor += testBuffer[0].b;
	{ result = output; return; }
}

// SPIRV: OpDecorate %input_i0 Location 0
// SPIRV: OpDecorate %input_i0 Flat
// SPIRV: OpDecorate %input_i1 Location 1
// SPIRV: OpDecorate %input_i1 Flat
// SPIRV: OpDecorate %input_c Location 7
// SPIRV: OpDecorate %input_d Location 8
// SPIRV: OpMemberDecorate %A_c 0 Offset 0
// SPIRV: OpMemberDecorate %A_c 1 Offset 8
// SPIRV: OpMemberDecorate %B_c 0 Offset 0
// SPIRV: OpMemberDecorate %B_c 1 Offset 16
