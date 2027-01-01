// Stack overflow bug in type checking when using auto type deduction in a generic method.

//TEST:COMPARE_COMPUTE(targets=vk):-output-using-type

[anyValueSize(12)]
interface IBSDF
{
    func getLobes() -> uint;
}

[anyValueSize(16)]
interface IMaterial
{
    associatedtype BSDF : IBSDF;
    func setupBSDF() -> BSDF;
}

struct StandardBSDF : IBSDF
{
    func getLobes() -> uint
    {
        return 0;
    }
}

struct StandardMaterial : IMaterial
{
    typealias BSDF = StandardBSDF;
    func setupBSDF() -> StandardBSDF { var g : StandardBSDF; return g; }
}

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=gOutputBuffer
param gOutputBuffer : RWStructuredBuffer<float>;

//TEST_INPUT: type_conformance StandardMaterial:IMaterial = 0

interface IInterface
{
    func randomStuff();
}
struct Impl : IInterface
{
    func randomStuff(){}
}

func test<R : IInterface>(r : R, id : int)
{
    var result : float = 0.0;
    // Use of auto type deduction from a generic method leads to stack overflow during
    // type checking for `bsdf.getLobes`.
    let bsdf = createDynamicObject<IMaterial, int>(id, 0).setupBSDF();
    result = bsdf.getLobes();
    gOutputBuffer[0] = float(result);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var impl : Impl;
    test(impl, int(dispatchThreadID.x));
}
