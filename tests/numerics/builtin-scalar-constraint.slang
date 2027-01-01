// Verify that a user-defined scalar capability does not satisfy a builtin representation
// constraint.

//TEST:SIMPLE(diag=CHECK, non-exhaustive): -experimental-feature

import slang.numerics;

struct CustomScalar : IScalarShapedType
{
    typealias Scalar = This;
    typealias Mask = bool;

    static func fromScalar(value : This) -> This
    {
        return value;
    }

    static func selectComponents(condition : Mask, ifTrue : This, ifFalse : This) -> This
    {
        return condition ? ifTrue : ifFalse;
    }
}

func requiresBuiltinScalar<T : IBuiltinScalarShapedType>(value : T) {}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    requiresBuiltinScalar(CustomScalar());
/*CHECK:
                         ^ type argument doesn't conform to interface
*/
}
