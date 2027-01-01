//TEST:SIMPLE(diag=CHECK):

// Test for error 31156 (expected static custom derivative).
// A static member function with a non-static derivative should trigger this error.

struct MyStruct
{
    var val : float;

    [ForwardDerivative(fwd_static_method)]
    /*CHECK:
     ^^^^^^^^^^^^^^^^^ expected static custom derivative
     ^^^^^^^^^^^^^^^^^ expected a static definition for the custom derivative.
    */
    static func static_method(x : float) -> float
    {
        return x * x;
    }

    func fwd_static_method(x : DifferentialPair<float>) -> DifferentialPair<float>
    {
        return diffPair(0.0, 0.0);
    }
}
