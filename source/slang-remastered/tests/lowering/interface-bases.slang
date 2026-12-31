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

// A struct conforms to each base of an interface that it states. `Cube` states the
// bases `Shape` and `Named` of `Solid` itself, so each base has a conformance of its
// own, which the witness table of `Solid` refers to. The test
// `implied-conformances.slang` covers a struct that leaves a base to be implied.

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

// A witness for `Solid` holds a witness for `Shape`, under the key of the requirement
// that the base states. Generic code looks that witness up to reach a requirement of
// `Shape`, and to pass it as the generic argument that the call to `areaOf` needs.

func volumeOf<T : Solid>(solid : T) -> Int
{
    return solid.volume() + solid.area() + areaOf(solid);
}

// A base of a base is reached by one lookup for each base on the way.

func measure<T : Heavy>(heavy : T) -> Int
{
    return heavy.weight() + heavy.volume() + heavy.area() + heavy.name();
}

// `Solid` and `Light` both state the base `Shape`, so the witness of each of the two
// constraints of `T` holds a witness for `Shape`. Those two witnesses for `Shape`
// prove the same proposition, and the checker uses the one that the witness of the
// first constraint holds, so `area` is found once, through it.

func weigh<T>(item : T) -> Int where T : Solid where T : Light
{
    return item.area() + item.volume() + item.lift();
}

func use(cube : Cube) -> Int
{
    return areaOf(cube) + volumeOf(cube);
}

// Two bases of an interface can state one base. A type that conforms to the
// interface has one witness for the shared base, the one that it reaches through the
// first of the two, so an associated type of the shared base is one type: what a
// requirement of one base gives can be the argument of a requirement of the other.

interface Source
{
    associatedtype Item;
}

interface Producer : Source
{
    func produce() -> This.Item;
}

interface Consumer : Source
{
    func consume(item : This.Item) -> Int;
}

interface Pipe : Producer, Consumer
{
}

struct Counter : Pipe, Producer, Consumer, Source
{
    typealias Item = Int;

    var count : Int;

    func produce() -> Int
    {
        return count;
    }

    func consume(item : Int) -> Int
    {
        return item + count;
    }
}

func pump<T : Pipe>(pipe : T) -> Int
{
    return pipe.consume(pipe.produce());
}

func usePipe(counter : Counter) -> Int
{
    return pump(counter);
}
