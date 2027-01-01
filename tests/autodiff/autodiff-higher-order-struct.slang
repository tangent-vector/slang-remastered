// Test higher-order differentiation through a struct with a differentiable method.

//TEST:INTERPRET(filecheck=CHECK):

struct Quadratic : IDifferentiable
{
    typealias Differential = Quadratic;
    var a : float;
}

[ForwardDifferentiable]
func evalQuadratic(q : Quadratic, x : float) -> float
{
    return q.a * x * x;
}

[ForwardDifferentiable]
func compute(x : float) -> float
{
    var q : Quadratic = Quadratic(2.0);
    return evalQuadratic(q, x);
}

[ForwardDifferentiable]
func dCompute(x : float) -> float
{
    return fwd_diff(compute)(DifferentialPair<float>(x, 1.0)).d;
}

func main()
{
    // f(x) = 2*x^2
    // f'(x) = 4*x
    // f'(3) = 12
    let result = fwd_diff(compute)(DifferentialPair<float>(3.0, 1.0));
    // CHECK: 12.0
    printf("%f\n", result.d);

    // f''(x) = 4
    let result2 = fwd_diff(dCompute)(DifferentialPair<float>(3.0, 1.0)).d;
    // CHECK: 4.0
    printf("%f\n", result2);
}
