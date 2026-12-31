// implied-conformances.slang

//
// A struct that conforms to an interface conforms to each base of that interface as
// well, whether or not it states the base itself. This test lowers structs that leave
// bases to be implied. The witness table of a conformance that a struct states holds,
// for the key of each base that the struct does not state, the witness table of the
// implied conformance, and a use of the implied conformance looks that table up.
//

interface Shape
{
    associatedtype Unit;

    func area() -> Unit;
}

interface Solid : Shape
{
    func volume() -> Unit;
}

interface Named
{
    func id() -> Int;
}

interface NamedSolid : Solid, Named
{
}

//
// `Cube` states `Solid` alone, so its conformance to `Shape` is implied.
//

struct Cube : Solid
{
    typealias Unit = Int;

    func area() -> Int
    {
        return 6;
    }

    func volume() -> Int
    {
        return 1;
    }
}

//
// `Crate` states `NamedSolid` and `Named`. Its conformances to `Solid` and to `Shape`
// are implied, the second by the first, and the conformance to `Named` that it states
// is what its witness table of `NamedSolid` holds for that base.
//

struct Crate : NamedSolid, Named
{
    typealias Unit = Int;

    func area() -> Int
    {
        return 24;
    }

    func volume() -> Int
    {
        return 8;
    }

    func id() -> Int
    {
        return 7;
    }
}

//
// The implied conformance of a generic struct lies in the IR generic of the
// conformance that implies it.
//

struct Scaled<T> : Solid
{
    typealias Unit = T;

    var unit: T;

    func area() -> T
    {
        return unit;
    }

    func volume() -> T
    {
        return unit;
    }
}

//
// Two bases that reach one interface share the first witness of that interface: the
// witness table of the conformance to `Left` holds the witness table of the implied
// conformance of `Both` to `Origin`, and the entry for `Origin` in the witness table
// of the conformance to `Right` is a lookup in the table of the conformance to `Left`.
//

interface Origin
{
    func origin() -> Int;
}

interface Left : Origin
{
}

interface Right : Origin
{
}

struct Both : Left, Right
{
    func origin() -> Int
    {
        return 0;
    }
}

func getArea<T : Shape>(shape: T) -> T.Unit
{
    return shape.area();
}

func getVolume<T : Solid>(solid: T) -> T.Unit
{
    // The call needs a witness that `T` conforms to `Shape`, which is the base of
    // `Solid` through the witness parameter of `T`.

    let area = getArea(solid);
    return solid.volume();
}

func getOrigin<T : Origin>(value: T) -> Int
{
    return value.origin();
}

func useImpliedConformances(cube: Cube, crate: Crate, scaled: Scaled<Bool>, both: Both) -> Int
{
    // The call below uses the implied conformance of `Scaled<Bool>` to `Shape`. Its
    // result type is the associated type `Unit` at that conformance, which is `Bool`,
    // as the type of the variable states.

    let areaOfScaled: Bool = getArea(scaled);
    return getArea(cube) + getVolume(cube) + getArea(crate) + getOrigin(both);
}
