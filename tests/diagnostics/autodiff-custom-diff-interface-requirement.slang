//TEST:SIMPLE(diag=CHECK):

// Test for errors 31152 (interface requirement cannot have derivative)
// and 31153 (interface requirement cannot be used as derivative).

[Differentiable]
func myFunc(x : float) -> float
{
    return x * x;
}

// Case 1: Marking an interface requirement as a derivative target (error 31152).
// Using [ForwardDerivativeOf] on a method that points to an interface requirement.
interface IBar
{
    [Differentiable]
    func original(x : float) -> float;

    [ForwardDerivativeOf(original)]
    /*CHECK:
     ^^^^^^^^^^^^^^^^^^^ interface requirement cannot have derivative
     ^^^^^^^^^^^^^^^^^^^ cannot associate an interface requirement with a derivative.
    */
    func fwd_original(x : DifferentialPair<float>) -> DifferentialPair<float>;
}

// Case 2: Using an interface requirement as a derivative (error 31153).
// An interface requirement function used as a derivative for a free function.
interface IBaz
{
    [ForwardDerivativeOf(myFunc)]
    /*CHECK:
     ^^^^^^^^^^^^^^^^^^^ interface requirement cannot be used as derivative
     ^^^^^^^^^^^^^^^^^^^ cannot use an interface requirement as a derivative.
    */
    func fwd_compute(x : DifferentialPair<float>) -> DifferentialPair<float>;
}
