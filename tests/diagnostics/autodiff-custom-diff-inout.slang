//TEST:SIMPLE(diag=CHECK):

[BackwardDerivative(__d_f)]
/*CHECK:
 ^^^^^^^^^^^^^^^^^^ type mismatch in expression
 ^^^^^^^^^^^^^^^^^^ expected an expression of type 'float', got 'DifferentialPair<float>'
 ^^^^^^^^^^^^^^^^^^ custom derivative parameter type mismatch
 ^^^^^^^^^^^^^^^^^^ invalid custom derivative. parameter type mismatch at position 0. expected 'inout DifferentialPair<float>', got 'float'
*/
func f(x : float) -> float
{
    return x * x;
}

func __d_f(x : float, dout : float.Differential)
{
}

func main(x : float) -> float
{
    var dpx : DifferentialPair<float> = diffPair(x, 1.0f);
    bwd_diff(f)(dpx, 1.0f);
}
