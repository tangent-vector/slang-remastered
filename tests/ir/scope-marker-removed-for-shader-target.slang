//TEST:SIMPLE(filecheck=LOWER):-no-codegen -dump-ir

// Checks that the scope markers of local variables and the temp scopes of full expressions
// reach no pass of a target that has no class instances. Lowering marks the end of the scope
// of a local variable whose type is a generic parameter or an interface with
// `keepAliveUntilHere`, and holds the result of a call that has such a type in the temp scope
// of its full expression, because such a value can hold a class reference once the code is
// specialized. A shader target has no reference to release, and removes the markers and the
// scopes right after linking.

interface IScale
{
    func scale(x : float) -> float;
}

struct Twice : IScale
{
    func scale(x : float) -> float
    {
        return 2.0 * x;
    }
}

func identity<T>(value : T) -> T
{
    return value;
}

// LOWER-LABEL: nameHint("applyScale")
// LOWER: beginTempScope
// LOWER: holdLifetimeInTempScope(
// LOWER: endTempScope(
// LOWER: keepAliveUntilHere(
//
// LINKED: nameHint("applyScale")
// LINKED-NOT: keepAliveUntilHere
// LINKED-NOT: TempScope
// LINKED: return_val
func applyScale<T : IScale>(scaler : T, x : float) -> float
{
    var copy : T = scaler;
    return identity(copy).scale(x);
}

// A unit makes a value of its associated type and converts such a value to a float.
interface IUnit
{
    associatedtype Value;
    static func make() -> Value;
    static func toFloat(value : Value) -> float;
}

// The unit that `computeMain` uses: its values are plain floats, which hold no reference.
struct FloatUnit : IUnit
{
    typealias Value = float;

    static func make() -> float
    {
        return 1.0;
    }

    static func toFloat(value : float) -> float
    {
        return value;
    }
}

// A generic type with a static variable whose initializer calls the functions of `T`, so the
// type of the result of `make` depends on the generic parameter.
struct Units<T : IUnit>
{
    // The initial value of a global variable is a full expression as well, so its initializer
    // has a temp scope, which holds the result of `make`.
    //
    // LOWER-LABEL: nameHint("gUnit")
    // LOWER: beginTempScope
    // LOWER: holdLifetimeInTempScope(
    // LOWER: endTempScope(
    //
    // LINKED: nameHint("gUnit")
    // LINKED-NOT: TempScope
    // LINKED: return_val
    static @Strand var gUnit : float = T.toFloat(T.make());
}

param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var twice : Twice;
    outputBuffer[0] = applyScale(twice, 3.0) + Units<FloatUnit>.gUnit;
}
