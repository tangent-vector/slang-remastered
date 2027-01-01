//TEST:SIMPLE(filecheck=CHECK):-target spirv-asm -entry computeMain -stage compute -g2

// The argument number of a parameter's debug variable is the parameter's position in the
// function's signature, which also counts the parameters that get no debug variable. `g` has
// a generic struct type, for which we create no debug variable, so `x` is the second argument.

param outBuf : RWStructuredBuffer<float>;

struct G<T>
{
    var v : T;
}

[noinline]
func f(g : G<float>, x : float) -> float
{
    var r : float = g.v * x;
    return r;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var g : G<float> = G<float>(3.0);
    outBuf[0] = f(g, 2.0);
}

// CHECK-DAG: %[[X_NAME:[0-9]+]] = OpString "x"
// CHECK-DAG: %[[F_TYPE:[0-9]+]] = OpTypeFunction %float %{{[A-Za-z_0-9]+}} %float{{$}}
// CHECK-DAG: = OpExtInst %void %{{[0-9]+}} DebugLocalVariable %[[X_NAME]] %{{[0-9]+}} %{{[0-9]+}} %uint_{{[0-9]+}} %uint_{{[0-9]+}} %{{[0-9]+}} %uint_0 %uint_2{{$}}
