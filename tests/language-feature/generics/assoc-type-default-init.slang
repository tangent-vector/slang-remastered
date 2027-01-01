// Default-initializing an interface-constrained associated type that resolves to a
// non-empty struct produces that struct's field-wise default value.
// Regression for shader-slang/slang#12708.
//
// The crash was in the type-flow specialization pass, which only runs under dynamic
// dispatch, so the `[anyValueSize]`, `createDynamicObject`, and `type_conformance`
// scaffolding is load-bearing to the repro — it forces `MaterialInstance<T>.sample()`
// (which does `T.WeightType weights = {}`) to be specialized. Do not simplify it into a
// static-dispatch test; that no longer exercises the fixed path.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0 0], stride=4)
param outputBuffer : RWStructuredBuffer<float>;

interface IWeights
{
    func get_value() -> float;
}

struct Weights : IWeights
{
    var value : float;
    func get_value() -> float { return value; }
}

interface IMaterialData
{
    associatedtype WeightType : IWeights;
}

struct MaterialData : IMaterialData
{
    typealias WeightType = Weights;
}

struct MaterialInstance<T : IMaterialData>
{
    func sample() -> float
    {
        var weights : T.WeightType = T.WeightType();
        return weights.get_value();
    }
}

[anyValueSize(16)]
interface IMaterial
{
    func sample() -> float;
}

//TEST_INPUT: type_conformance Material:IMaterial = 0
struct Material : IMaterial
{
    var payload : float;
    func sample() -> float { return MaterialInstance<MaterialData>().sample(); }
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] thread_id : uint3)
{
    var material : IMaterial = createDynamicObject<IMaterial>(thread_id.x, 0.0);
    outputBuffer[0] = material.sample();
    // CHECK: 0.0
}
