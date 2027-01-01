//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUFFER): -output-using-type

interface IAddressLike : IDifferentiablePtrType
{
    [ForwardDifferentiable]
    func getOffset(elements : int) -> This;

    func asIndex() -> uint;
}

struct MyAddress : IAddressLike
{
    typealias Differential = MyAddress;

    var handle : RWStructuredBuffer<float>.Handle;
    var baseIndex : uint;

    init(h : RWStructuredBuffer<float>.Handle)
    {
        handle = h;
        baseIndex = 0;
    }

    subscript(index : uint) -> float
    {
        [nonmutating]
        get { return handle[baseIndex + index]; }
    }

    func asIndex() -> uint
    {
        return uint(baseIndex);
    }

    [ForwardDerivative(fwd_getOffset)]
    func getOffset(elements : int) -> This
    {
        var addr : This = This(handle);
        addr.baseIndex = baseIndex + uint(elements);
        return addr;
    }

    [Differentiable]
    static func fwd_getOffset(self : DifferentialPtrPair<This>, elements : int) -> DifferentialPtrPair<This>
    {
        return DifferentialPtrPair<This>(
            self.p.getOffset(elements),
            self.d.getOffset(elements));
    }
}

//TEST_INPUT: set buf = ubuffer(data=[1.0 2.0 3.0 4.0], stride=4)
param buf : RWStructuredBuffer<float>.Handle;

//TEST_INPUT: set gradBuf = ubuffer(data=[0.0 0.0 0.0 0.0], stride=4)
param gradBuf : RWStructuredBuffer<float>.Handle;

//TEST_INPUT: ubuffer(data=[0 0 0], stride=4):out,name=result
param result : RWStructuredBuffer<float>;

[BackwardDerivative(load_bwd)]
func load<Addr : IAddressLike>(addr : Addr) -> float
    where Addr.Differential : IAddressLike
{
    return buf[addr.asIndex()];
}

func load_bwd<Addr: IAddressLike>(dpAddr : DifferentialPtrPair<Addr>, inp : float)
    where Addr.Differential : IAddressLike
{
    gradBuf[dpAddr.d.asIndex()] += inp;
}

[Differentiable]
func compute<Addr : IAddressLike>(addr : Addr, x : float) -> float
    where Addr.Differential : IAddressLike
{
    let addr2 = addr.getOffset(2);
    return x * load(addr2);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    let addr = MyAddress(buf);
    let gradAddr = MyAddress(gradBuf);
    var addrPair = DifferentialPtrPair<MyAddress>(addr, gradAddr);
    var xPair = diffPair(1.0f);
    bwd_diff(compute)(addrPair, xPair, 1.0f);

    // Copy from gradbuf to output
    result[0] = gradBuf[0];
    result[1] = gradBuf[1];
    result[2] = gradBuf[2];
    // BUFFER: 0
    // BUFFER: 0
    // BUFFER: 1
}
