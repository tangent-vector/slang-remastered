// Test providing a custom forward derivative via an extension.

//TEST:INTERPRET(filecheck=CHECK):

struct MyStruct
{
    var x : float;

    func compute(v : float) -> float
    {
        return v * v;
    }
}

extension MyStruct
{
    [ForwardDerivativeOf(compute)]
    func diff_compute(v : DifferentialPair<float>) -> DifferentialPair<float>
    {
        // Custom derivative: returns 3*v*dv instead of the real 2*v*dv
        // to prove the custom derivative is being used.
        return diffPair(v.p * v.p, 3.0 * v.p * v.d);
    }
}

[ForwardDifferentiable]
func test(obj : MyStruct, v : float) -> float
{
    return obj.compute(v);
}

func main()
{
    var s : MyStruct = MyStruct(1.0);
    // If custom derivative is used: d/dv(v^2) at v=4 with dv=1 => 3*4*1 = 12
    // If real derivative were used: 2*4*1 = 8
    let result = fwd_diff(test)(s, DifferentialPair<float>(4.0, 1.0));
    // CHECK: 12.0
    printf("%f\n", result.d);
}
