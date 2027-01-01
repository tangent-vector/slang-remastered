// Regression test for an `Optional<ILight>` returned from a function reached in two
// `specializeDynamicInsts` runs.
//
// `computeMain` calls `getLight` directly, so an earlier run lowers its declared result type to a
// bare `TaggedUnionType`. `lightIntersect` is reached only in a later run, through the
// `IGeometry.intersectAndAccept` default method, and its call to `getLight` still has type
// `Optional<ILight>`. `makeInfoForConcreteType` must return the tagged union as is, before
// comparing it with that mismatched mask; wrapping it as a payload trips an assertion that expects
// a `TaggedUnionType`.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type
//TEST:SIMPLE(filecheck=SPV): -target spirv-asm -entry computeMain -stage compute -conformance Light:ILight=0 -conformance SurfaceLight:ILight=1 -conformance A:IGeometry=0 -conformance B:IGeometry=1

interface ILight
{
    func intersect(t : out float) -> bool;
    func radiance() -> float;
}

struct LightData
{
    var type : uint;
    var value : float;
}

struct Light : ILight
{
    var data : LightData;
    func intersect(t : out float) -> bool
    {
        t = 0.0;
        return false;
    }
    func radiance() -> float { return data.value; }
}

struct SurfaceLight : ILight
{
    var data : LightData;
    func intersect(t : out float) -> bool
    {
        t = data.value;
        return t > 0.0;
    }
    func radiance() -> float { return data.value * 2.0; }
}

//TEST_INPUT: set lightTypes = ubuffer(data=[0 1 1 0], stride=4)
param lightTypes : StructuredBuffer<uint>;
//TEST_INPUT: set lightValues = ubuffer(data=[3.0 5.0 7.0 2.0], stride=4)
param lightValues : StructuredBuffer<float>;
//TEST_INPUT: set geometryTypes = ubuffer(data=[1 1 0 1], stride=4)
param geometryTypes : StructuredBuffer<uint>;
//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0 0], stride=4)
param outputBuffer : RWStructuredBuffer<float>;

func getLight(id : uint) -> Optional<ILight>
{
    var data : LightData = LightData(lightTypes[id], lightValues[id]);
    if (data.value < 0.0)
        return none;
    return createDynamicObject<ILight>(data.type, data);
}

func lightIntersect(origin : float3, t : out float) -> bool
{
    t = 0.0;
    var light : Optional<ILight> = getLight(uint(origin.x));
    if (!light.hasValue)
        return false;
    return light.value.intersect(t);
}

interface IHandler
{
    associatedtype State;
    [mutating]
    func accept(t : float, state : inout State);
}

interface IGeometry
{
    static func intersect(origin : float3, t : out float) -> bool;
    static func intersectAndAccept<H : IHandler>(origin : float3, handler : inout H, state : inout H.State)
    {
        var t : float;
        if (This.intersect(origin, t))
            handler.accept(t, state);
    }
}

struct A : IGeometry
{
    static func intersect(origin : float3, t : out float) -> bool
    {
        t = length(origin);
        return t > 0.0;
    }
}

struct B : IGeometry
{
    static func intersect(origin : float3, t : out float) -> bool { return lightIntersect(origin, t); }
}

struct Handler : IHandler
{
    typealias State = float;
    [mutating]
    func accept(t : float, state : inout State) { state = t; }
}

func occluded(id : uint, origin : float3) -> bool
{
    var state : float = 0.0;
    var handler : Handler = Handler();
    var geometry : IGeometry = createDynamicObject<IGeometry>(geometryTypes[id], 0u);
    geometry.intersectAndAccept(origin, handler, state);
    return state > 0.0;
}

//TEST_INPUT: type_conformance Light:ILight = 0
//TEST_INPUT: type_conformance SurfaceLight:ILight = 1
//TEST_INPUT: type_conformance A:IGeometry = 0
//TEST_INPUT: type_conformance B:IGeometry = 1


// The concrete `intersect` methods must receive the unpacked `AnyValue` payload, not the tagged
// union. The SPIR-V and DXIL runs only match the entry point, so they catch ill-typed output only
// when SPIR-V validation (`SLANG_RUN_SPIRV_VALIDATION=1`, set in CI) and DXC run.
// HLSL-DAG: {{[^A-Za-z]}}Light_intersect_0(unpackAnyValue8_{{[0-9]+}}(
// HLSL-DAG: SurfaceLight_intersect_0(unpackAnyValue8_{{[0-9]+}}(
// SPV: OpEntryPoint
// DXIL: define void @computeMain()

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    var light : float = getLight(tid.x).value.radiance();
    outputBuffer[tid.x] = occluded(tid.x, float3(tid)) ? light : 0.0;
    // CHECK: type: float
    // CHECK-NEXT: 0.0
    // CHECK-NEXT: 10.0
    // CHECK-NEXT: 14.0
    // CHECK-NEXT: 0.0
}
