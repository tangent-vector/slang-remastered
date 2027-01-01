// Regression test for a single concrete `ILight` conformance returned through an interface-typed
// function that is reached in two `specializeDynamicInsts` runs.
//
// `computeMain` calls `getLight` directly, so an earlier run rewrites its declared result type to a
// `TaggedUnionType`. `lightIntersect` is reached only in a later run, through the
// `IGeometry.intersectAndAccept` default method, and its call to `getLight` sees that rewritten
// type. If `makeInfoForConcreteType` wrapped it as a payload, compilation would stop with an internal
// error. The later `light.intersect(t)` must resolve to a direct `Light.intersect` call.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type
//TEST:SIMPLE(filecheck=SPV): -target spirv-asm -entry computeMain -stage compute -conformance A:IGeometry=0 -conformance B:IGeometry=1

interface ILight
{
    func intersect(t : out float) -> bool;
    func radiance() -> float;
}

struct Light : ILight
{
    var value : float;
    func intersect(t : out float) -> bool
    {
        t = value;
        return t > 0.0;
    }
    func radiance() -> float { return value * 2.0; }
}

//TEST_INPUT: set lightValues = ubuffer(data=[0.0 5.0 7.0 0.0], stride=4)
param lightValues : StructuredBuffer<float>;
//TEST_INPUT: set geometryTypes = ubuffer(data=[1 1 0 1], stride=4)
param geometryTypes : StructuredBuffer<uint>;
//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0 0], stride=4)
param outputBuffer : RWStructuredBuffer<float>;

func getLight(id : uint) -> ILight
{
    var light : Light = Light(lightValues[id]);
    return light;
}

func lightIntersect(origin : float3, t : out float) -> bool
{
    var light : ILight = getLight(uint(origin.x));
    return light.intersect(t);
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

//TEST_INPUT: type_conformance A:IGeometry = 0
//TEST_INPUT: type_conformance B:IGeometry = 1

// The HLSL check requires a direct call on the value `getLight` returns rather than witness-based
// dispatch. The SPIR-V and DXIL runs only match the entry point, so they catch ill-typed output
// only when SPIR-V validation (`SLANG_RUN_SPIRV_VALIDATION=1`, set in CI) and DXC run.
// HLSL: = Light_intersect_0(getLight_0(
// SPV: OpEntryPoint
// DXIL: define void @computeMain()

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    // Thread 0: B hits a light with value 0, which never intersects.
    // Thread 1: B intersects at t = 5; the output is the radiance 5 * 2.
    // Thread 2: A intersects at t = length(origin) = 2; the output is the radiance 7 * 2.
    // Thread 3: B hits a light with value 0, which never intersects.
    var light : float = getLight(tid.x).radiance();
    var state : float = 0.0;
    var handler : Handler = Handler();
    var geometry : IGeometry = createDynamicObject<IGeometry>(geometryTypes[tid.x], 0u);
    geometry.intersectAndAccept(float3(tid), handler, state);
    outputBuffer[tid.x] = state > 0.0 ? light : 0.0;
    // CHECK: type: float
    // CHECK-NEXT: 0.0
    // CHECK-NEXT: 10.0
    // CHECK-NEXT: 14.0
    // CHECK-NEXT: 0.0
}
