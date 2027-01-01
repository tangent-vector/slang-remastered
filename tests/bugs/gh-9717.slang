//TEST:SIMPLE(filecheck=CHECK_SPIRV): -target spirv

//CHECK_SPIRV: OpEntryPoint
struct Foo { var bar : float[4]; var baz : bool; }

param tex : Texture2D[2];
param sampler : SamplerState; 
param foo : ConstantBuffer<Foo>;
param output : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main() {
    if (foo.baz)
        output[0] = first(foo, sampler, tex[0]);
    else
        output[0] = first(foo, sampler, tex[0]);
}

func first(view : Foo, sampler : SamplerState, tex : Texture2D) -> float {
    return second(view, sampler, tex);
}

func second(view : Foo, sampler : SamplerState, tex : Texture2D) -> float {
    return tex.SampleLevel(sampler, 0.5f, 0).r;
}
