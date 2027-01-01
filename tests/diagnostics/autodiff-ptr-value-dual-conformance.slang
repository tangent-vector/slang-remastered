//TEST:SIMPLE(diag=CHECK,non-exhaustive):

// Test that a type cannot conform to both IDifferentiable and IDifferentiablePtrType (error 30311).

struct BadType : IDifferentiable, IDifferentiablePtrType
/*CHECK:
       ^^^^^^^ type cannot conform to both value and pointer differentiation interfaces
       ^^^^^^^ type 'BadType' should conform only to one of IDifferentiable or IDifferentiablePtrType, not both.
*/
{
    typealias Differential = BadType;
    static func dzero() -> Differential { return BadType(); }
    init() {}
    static func dadd(a : Differential, b : Differential) -> Differential { return a; }
}

[Differentiable]
func useBadType(x : BadType) -> float
{
    return 0.0;
}
