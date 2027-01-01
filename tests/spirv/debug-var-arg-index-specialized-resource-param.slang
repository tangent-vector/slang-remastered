//TEST:SIMPLE(filecheck=CHECK):-target spirv-asm -entry computeMain -stage compute -g2

// When resource specialization replaces the texture parameter `t` of `f` by the global `gTex`
// passed at the call site, the specialized function has the parameters `(s, x, y)`, and the debug
// variables of `x` and `y` are its second and third arguments. The parameter of the entry point
// becomes a global input, so its debug variable is a local variable, with no argument number.

param outBuf : RWStructuredBuffer<float>;
param gTex : Texture2D<float>;
param gSamp : SamplerState;

[noinline]
func f(t : Texture2D<float>, s : SamplerState, x : float, y : float) -> float
{
    var r : float = t.SampleLevel(s, float2(x, y), 0) + x * y;
    return r;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    outBuf[tid.x] = f(gTex, gSamp, 1.0, 2.0);
}

// CHECK-DAG: %[[X_NAME:[0-9]+]] = OpString "x"
// CHECK-DAG: %[[Y_NAME:[0-9]+]] = OpString "y"
// CHECK-DAG: %[[TID_NAME:[0-9]+]] = OpString "tid"
// CHECK-DAG: = OpTypeFunction %float %{{[A-Za-z_0-9]+}} %float %float{{$}}
// CHECK-DAG: = OpExtInst %void %{{[0-9]+}} DebugLocalVariable %[[X_NAME]] %{{[0-9]+}} %{{[0-9]+}} %uint_{{[0-9]+}} %uint_{{[0-9]+}} %{{[0-9]+}} %uint_0 %uint_2{{$}}
// CHECK-DAG: = OpExtInst %void %{{[0-9]+}} DebugLocalVariable %[[Y_NAME]] %{{[0-9]+}} %{{[0-9]+}} %uint_{{[0-9]+}} %uint_{{[0-9]+}} %{{[0-9]+}} %uint_0 %uint_3{{$}}
// CHECK-DAG: = OpExtInst %void %{{[0-9]+}} DebugLocalVariable %[[TID_NAME]] %{{[0-9]+}} %{{[0-9]+}} %uint_{{[0-9]+}} %uint_{{[0-9]+}} %{{[0-9]+}} %uint_0{{$}}
