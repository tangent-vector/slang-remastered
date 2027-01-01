//TEST:INTERPRET(filecheck=CHECK):

[Differentiable]
func square(x : float, y : float) -> float
{
    let x2 = x * x;
    let y2 = debugGrad("y2", y * y);
    return x2 + y2;
}

func debugGrad(label : NativeString, x : float) -> float
{
    return x;
}

[BackwardDerivativeOf(debugGrad)]
func debugGradBwd(label : NativeString, x : inout DifferentialPair<float>, dOut : float)
{
    printf("Gradient of %s is %f\n", label, dOut);
    x = diffPair(x.p, dOut);
}

func main() -> int
{
    var x = diffPair(3.0, 0.0);
    var y = diffPair(4.0, 0.0);
    bwd_diff(square)(x, y, 1.0f);
    printf("dL/dx: %f, dL/dy: %f\n", x.d, y.d);
    return 0;
}

// CHECK: Gradient of y2 is 1.000000
// CHECK: dL/dx: 6.000000, dL/dy: 8.000000
