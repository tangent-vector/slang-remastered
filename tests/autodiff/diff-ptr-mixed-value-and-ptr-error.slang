//TEST:SIMPLE(diag=CHECK,non-exhaustive):-target spirv

// Test that mixing IDifferentiable value types with IDifferentiablePtrType outputs
// in a differentiable function produces an error diagnostic.

struct MyPtr : IDifferentiablePtrType
{
    typealias Differential = MyPtr;
    var offset : uint;

    [ForwardDerivative(fwd_init)]
    init(x : uint)
    {
        offset = x;
    }

    static func fwd_init(x : uint) -> DifferentialPtrPair<MyPtr>
    {
        var primal : MyPtr = MyPtr(x);
        var diff : MyPtr = MyPtr(x);
        return DifferentialPtrPair<MyPtr>(primal, diff);
    }
}

// This function has both an IDifferentiablePtrType output (inout MyPtr)
// and an IDifferentiable value input (float x), which is not supported.
[Differentiable]
[ForwardDerivative(fwd_mixed)]
func mixedFunc(ptr : inout MyPtr, x : float) -> float
{
    return x * float(ptr.offset);
}

func fwd_mixed(ptr : inout DifferentialPtrPair<MyPtr>, x : DifferentialPair<float>) -> DifferentialPair<float>
{
    return diffPair(x.p * ptr.p.offset, x.d * ptr.p.offset);
}

[Differentiable]
func caller(x : float) -> float
{
    var ptr = MyPtr(uint(2.0));
    let r = mixedFunc(ptr, x);
//CHECK:             ^ cannot mix differentiable value types with differentiable pointer outputs
    return r;
}

param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    outputBuffer[0] = fwd_diff(caller)(diffPair(1.0, 1.0)).d;
}
