//TEST:SIMPLE(diag=CHECK):

// Overloaded generic primals are not yet supported by `[BackwardDerivativeOf]` or
// `[PrimalSubstituteOf]`. Both paths must report a source diagnostic instead of treating the
// unresolved overload selection as a function declaration reference.

[Differentiable]
func backwardPrimal<T : __BuiltinFloatingPointType, let N : int>(value : vector<T, N>) -> vector<T, N>
{
    return value * value;
}

[Differentiable]
func backwardPrimal<T : IFloat>(value : T) -> T
{
    return value * value;
}

[BackwardDerivativeOf(backwardPrimal)]
/*CHECK:
 ^^^^^^^^^^^^^^^^^^^^ cannot resolve derivative function
 ^^^^^^^^^^^^^^^^^^^^ cannot resolve the custom derivative function
                      ^^^^^^^^^^^^^^ deprecated generic-parameter-count overload tie-breaker
                      ^^^^^^^^^^^^^^ overload resolution selected an otherwise ambiguous candidate by preferring the single candidate with the fewest required generic parameters; this tie-breaker is removed in Slang 202c
*/
func backwardPrimalDerivative<T : __BuiltinFloatingPointType, let N : int>(
    value : inout DifferentialPair<vector<T, N>>,
    resultDifferential : vector<T, N>)
{
    updateDiff(value, T(2.0) * value.p * resultDifferential);
}

[Differentiable]
func substitutePrimal<T : __BuiltinFloatingPointType, let N : int>(value : vector<T, N>) -> vector<T, N>
{
    return value * value;
}

[Differentiable]
func substitutePrimal<T : IFloat>(value : T) -> T
{
    return value * value;
}

[PrimalSubstituteOf(substitutePrimal)]
/*CHECK:
 ^^^^^^^^^^^^^^^^^^ cannot resolve derivative function
 ^^^^^^^^^^^^^^^^^^ cannot resolve the custom derivative function
                    ^^^^^^^^^^^^^^^^ deprecated generic-parameter-count overload tie-breaker
                    ^^^^^^^^^^^^^^^^ overload resolution selected an otherwise ambiguous candidate by preferring the single candidate with the fewest required generic parameters; this tie-breaker is removed in Slang 202c
*/
[Differentiable]
func substitutePrimalReplacement<T : __BuiltinFloatingPointType, let N : int>(value : vector<T, N>) -> vector<T, N>
{
    return value;
}
