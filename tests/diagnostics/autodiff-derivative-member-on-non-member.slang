//TEST:SIMPLE(diag=CHECK,non-exhaustive):

// Test that [DerivativeMember] can only be used on members of a type (error 31132).

struct DiffTarget : IDifferentiable
{
    typealias Differential = DiffTarget;
    var y : float;
}

[DerivativeMember(DiffTarget.y)]
/*CHECK:
 ^^^^^^^^^^^^^^^^ [DerivativeMember] is allowed on members only.
*/
param globalVar : float;
