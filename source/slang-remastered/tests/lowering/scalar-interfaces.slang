// scalar-interfaces.slang

//
// The core module declares an interface for the scalar types of numbers and one for the
// scalar types of integers, which a module can name as the constraint of a generic
// parameter. This test lowers generic declarations with such constraints, and their
// uses at scalar types.
//

//
// The constraint becomes a parameter of the generic that takes a witness table of the
// interface type, and an operator of the core module on values of the generic parameter
// becomes the instruction of its operation at that type.
//

func maskWithItself<T : __BuiltinIntegerType>(a: T) -> T
{
    return a & a;
}

func sumOfThree<T : __BuiltinArithmeticType>(a: T, b: T, c: T) -> T
{
    return a + b + c;
}

//
// The interface of the integers has the interface of the numbers as its base, so an
// integer type has the arithmetic operators as well. The witness that an operator of
// the numbers needs is what the witness table of the integer type holds for that base.
//

func addAndMask<T : __BuiltinIntegerType>(a: T, b: T) -> T
{
    return (a + b) & a;
}

struct Wrapper<T : __BuiltinArithmeticType>
{
    var value: T;
}

//
// A use at a scalar type passes the witness table of the conformance of that type,
// which the module holds once for each interface and each scalar type that it uses.
//

func useScalarInterfaces(x: Int, y: Float, w: Wrapper<Float>) -> Float
{
    let a = maskWithItself(x);
    let b = maskWithItself(7u);
    let c = addAndMask(a, x);
    return sumOfThree(y, 1.0, w.value);
}
