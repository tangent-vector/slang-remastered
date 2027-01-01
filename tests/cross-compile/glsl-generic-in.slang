//TEST:SIMPLE(filecheck=CHECK): -target spirv-assembly -entry main -profile vs_5_0

// CHECK-DAG: vIn_field_v0{{.*}} = OpVariable %_ptr_Input_v4float Input
// CHECK-DAG: %vIn_field_v1{{.*}}= OpVariable %_ptr_Input_v2float Input
// CHECK-DAG: %vIn_p0{{.*}}= OpVariable %_ptr_Input_v3float Input

interface IField
{
	func get() -> float;
}
struct GIn<TField : IField, TEmptyField>
{
	var p0 : float3;
	var field : TField;
	var e : TEmptyField;
}
struct F : IField
{
	var v0 : float4;
	var v1 : float2;
	func get() -> float { return v0.x + v1.x; }
}
struct E
{
	func get() -> float {return 1.0;}
}

struct VOut
{
	[SystemValue("POSITION")] var projPos : float4;
}

[shader("vertex")]
entry_point main(vIn : GIn<F, E>, result : out VOut)
{
	var vout : VOut;
	vout.projPos = float4(vIn.p0, vIn.field.get() + vIn.e.get());
	{ result = vout; return; }
}
