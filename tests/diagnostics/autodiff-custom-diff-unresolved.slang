//TEST:SIMPLE(diag=CHECK):

// Simple check to see that the compiler returns an error message if the
// custom derivative definition points to an undefined function.
//

func __d_f(x : float, dout : float.Differential)
{
}

[BackwardDerivative(__d_g)]
/*CHECK:
                    ^^^^^ undefined identifier
                    ^^^^^ undefined identifier '__d_g'.
                    ^^^^^ did you mean '__d_f'?
 ^^^^^^^^^^^^^^^^^^ cannot resolve derivative function
 ^^^^^^^^^^^^^^^^^^ cannot resolve the custom derivative function
*/
func f(x : float) -> float
{
    return x * x;
}

func main(x : float) -> float
{
    var dpx : DifferentialPair<float> = diffPair(x, 1.0f);
    bwd_diff(f)(dpx, 1.0f);
}