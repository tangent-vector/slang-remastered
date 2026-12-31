#language slang remastered
module interfaceBases;

// This test shows the IR of the bases of an interface. Each base is a requirement of
// the interface, whose entry has a key of its own and the type of a witness table of
// the interface of the base. The witness table of a conformance to the interface pairs
// that key with the witness table of the conformance of the same struct to the base,
// and generic code reaches a requirement of a base by looking that witness table up
// in the witness that it has.

interface Shape
{
    func area() -> Int;
}

interface Named
{
    func name() -> Int;
}

interface Solid : Shape, Named
{
    func volume() -> Int;
}

interface Heavy : Solid
{
    func weight() -> Int;
}

interface Light : Shape
{
    func lift() -> Int;
}

// A struct states each interface that it conforms to, the bases of an interface that
// it states among them.

struct Cube : Solid, Shape, Named
{
    var side : Int;

    func area() -> Int
    {
        return side * side;
    }

    func name() -> Int
    {
        return 1;
    }

    func volume() -> Int
    {
        return side * side * side;
    }
}

func areaOf<T : Shape>(shape : T) -> Int
{
    return shape.area();
}

// A witness for `Solid` gives the requirements of `Shape` through the requirement
// that the base states, and it stands for a witness for `Shape` as the generic
// argument that the call to `areaOf` needs.

func volumeOf<T : Solid>(solid : T) -> Int
{
    return solid.volume() + solid.area() + areaOf(solid);
}

// A base of a base is reached by one lookup for each base on the way.

func measure<T : Heavy>(heavy : T) -> Int
{
    return heavy.weight() + heavy.volume() + heavy.area() + heavy.name();
}

// `Solid` and `Light` both state the base `Shape`, so two witnesses of `T` give a
// witness for `Shape`. Both prove the same proposition, and `area` is found once,
// through the witness of the first constraint.

func weigh<T>(item : T) -> Int where T : Solid where T : Light
{
    return item.area() + item.volume() + item.lift();
}

func use(cube : Cube) -> Int
{
    return areaOf(cube) + volumeOf(cube);
}
