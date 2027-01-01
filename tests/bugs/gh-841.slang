// gh-841.slang

//TEST:SIMPLE(filecheck=SPV):-profile ps_5_0 -entry main -target spirv-asm

// GitHub issue #841: failing to emit `flat` modifier in output GLSL when required

struct RasterVertex
{
  // location 0
	var c : float4;

  // Make sure that the input value in location 1 is decorated as Flat
  // SPV-DAG: OpDecorate [[VAL:%[_A-Za-z0-9]+]] Location 1
  // SPV-DAG: [[VAL]] = OpVariable {{.*}} Input
  // SPV-DAG: OpDecorate [[VAL]] Flat
  //
  // Likewise for GLSL
  // GLSL:      flat layout(location = 1)
  // GLSL-NEXT: in uint {{[[:alnum:]_]+}};
  //
  // location 1
	var u : uint;
}

[shader("fragment")]
entry_point main(v : RasterVertex, [SystemValue("Target")] entryPointResult : out float4)
{
	var result : float4 = v.c;
	if((v.u & 1) != 0)
	    result += 1.0;
   { entryPointResult = result; return; }
}
