// An unused specialization argument still contributes its capability requirement.
// Selecting a specialized entry point must check it just like an ordinary call.
//TEST:SIMPLE(diag=UNAVAILABLE,non-exhaustive): -target spirv -entry genericMain<MetalOnly>
//TEST:SIMPLE(diag=UNAVAILABLE,non-exhaustive): -target spirv -entry genericMain -specialize MetalOnly
//TEST:SIMPLE(diag=UNAVAILABLE,non-exhaustive): -target spirv -entry genericMain<MetalOnly> -no-codegen
//TEST:SIMPLE(diag=UNAVAILABLE,non-exhaustive): -target spirv -entry genericMain -specialize MetalOnly -no-codegen
//TEST:SIMPLE(diag=UNAVAILABLE,non-exhaustive): -target spirv -entry wrapperMain
//TEST:SIMPLE: -target spirv -entry genericMain -no-codegen
//TEST:SIMPLE: -target spirv -entry genericMain<Plain> -no-codegen
//TEST:SIMPLE: -target spirv -entry genericMain -specialize Plain -no-codegen

// Incompatible requirements must remain incompatible regardless of argument order.
//TEST:SIMPLE(diag=CONFLICT,non-exhaustive): -target spirv -entry pairMain<HlslOnly,MetalOnly>
//TEST:SIMPLE(diag=CONFLICT,non-exhaustive): -target spirv -entry pairMain -specialize HlslOnly -specialize MetalOnly
//TEST:SIMPLE(diag=CONFLICT,non-exhaustive): -target spirv -entry pairMain<MetalOnly,HlslOnly>
//TEST:SIMPLE(diag=CONFLICT,non-exhaustive): -target spirv -entry pairMain -specialize MetalOnly -specialize HlslOnly
// An argument requirement must also be combined with requirements from the body.
//TEST:SIMPLE(diag=CONFLICT,non-exhaustive): -target spirv -entry bodyMain<MetalOnly>
//TEST:SIMPLE(diag=CONFLICT,non-exhaustive): -target spirv -entry bodyMain -specialize MetalOnly
// Generic signature types contribute requirements before the selected arguments are combined.
//TEST:SIMPLE(diag=CONFLICT,non-exhaustive): -target spirv -entry signatureMain<MetalOnly>
//TEST:SIMPLE(diag=CONFLICT,non-exhaustive): -target spirv -entry signatureMain -specialize MetalOnly

//UNAVAILABLE: E36107
//UNAVAILABLE: MetalOnly
//CONFLICT: E36107

[require(metal)]
struct MetalOnly
{
    uint value;
}

[require(hlsl)]
struct HlslOnly
{
    uint value;
}

struct Plain
{
    uint value;
}

[shader("compute")]
[numthreads(1, 1, 1)]
void genericMain<T>()
{
}

[shader("compute")]
[numthreads(1, 1, 1)]
void wrapperMain()
{
    genericMain<MetalOnly>();
}

[shader("compute")]
[numthreads(1, 1, 1)]
void pairMain<T, U>()
{
}

[require(hlsl)]
void requireHlsl()
{
}

[shader("compute")]
[numthreads(1, 1, 1)]
void bodyMain<T>()
{
    requireHlsl();
}

[require(hlsl)]
struct GenericSignature<T>
{
    uint value;
}

[shader("compute")]
[numthreads(1, 1, 1)]
void signatureMain<T>(uniform GenericSignature<int> value)
{
}
