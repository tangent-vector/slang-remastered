#language slang remastered
module genericInterfaces;

// This test shows the IR of an interface with generic parameters, of the conformances
// to one, and of the constraints that name one.

// An interface with generic parameters becomes an interface type in a generic. The
// type of a requirement can name a generic parameter of the interface. The conforming
// type, which a function that is called on an instance takes, is the type `this_type`
// of the interface at its own generic parameters, which is a `specialize` of the
// generic.

interface Source<T>
{
    func next() -> T;

    func skip(count : Int = widthOf<T>()) -> Int;
}

func widthOf<T>() -> Int
{
    return 1;
}

// A conformance names the interface at the generic arguments that its base states, so
// the type of its witness table is the type of the witness tables of that
// `specialize`.

struct Counter : Source<Int>
{
    func next() -> Int
    {
        return 1;
    }

    func skip(count : Int) -> Int
    {
        return count;
    }
}

// The base of a generic struct can pass a generic parameter of the struct on to the
// interface.

struct Repeat<E> : Source<E>
{
    var element : E;

    func next() -> E
    {
        return element;
    }

    func skip(count : Int) -> Int
    {
        return count;
    }
}

// A constraint can name the interface at fixed generic arguments or at a generic
// parameter of its own declaration. A call of a requirement looks the function up in
// the witness table, and the default value of a parameter of the requirement uses the
// generic argument that the constraint states for the generic parameter of the
// interface.

func draw<S : Source<Int>>(source : S) -> Int
{
    return source.next() + source.skip();
}

func drawAny<E, S : Source<E>>(source : S) -> E
{
    return source.next();
}

func drawFromBoth(counter : Counter, repeat : Repeat<Int>) -> Int
{
    return draw(counter) + draw(repeat) + drawAny<Int, Counter>(counter) +
           drawAny<Int, Repeat<Int>>(repeat);
}

// A generic parameter of an interface can state a constraint, and the generic around
// the interface type then takes a witness table for it. An associated type can state a
// base that names the interface itself, at its own generic parameters.

interface Shape
{
    func area() -> Int;
}

interface Holder<E : Shape>
{
    associatedtype Next : Holder<E>;

    func held() -> E;

    func next() -> Next;
}

struct Square : Shape
{
    var side : Int;

    func area() -> Int
    {
        return side * side;
    }
}

struct Box<E : Shape> : Holder<E>
{
    typealias Next = Box<E>;

    var content : E;

    func held() -> E
    {
        return content;
    }

    func next() -> Box<E>
    {
        return this;
    }
}

func areaOfNext<E : Shape, H : Holder<E>>(holder : H) -> Int
{
    return holder.next().next().held().area();
}

func areaOfNextInBox(box : Box<Square>) -> Int
{
    return areaOfNext<Square, Box<Square>>(box);
}

// The generic arguments of the interface of a constraint can mention the witness of
// another constraint of the same declaration, which can stand later in the generic
// parameters clause. Here the type `Tagged<T>` takes the witness that `T` conforms to
// `Shape`.

struct Tagged<T : Shape>
{
    var shape : T;
}

struct TaggedSource<T : Shape> : Source<Tagged<T>>
{
    var tagged : Tagged<T>;

    func next() -> Tagged<T>
    {
        return tagged;
    }

    func skip(count : Int) -> Int
    {
        return count;
    }
}

func areaOfTagged<S : Source<Tagged<T>>, T : Shape>(source : S) -> Int
{
    return source.next().shape.area();
}

func areaOfTaggedSquare(source : TaggedSource<Square>) -> Int
{
    return areaOfTagged<TaggedSource<Square>, Square>(source);
}

// Lowering a conformance to an interface with generic arguments can lead back to the
// same conformance. The conformance of `Knot` to `Link<Wrap<Knot>>` needs `Wrap<Knot>`,
// which takes the witness that `Knot` conforms to `Tie`. That witness table names the
// function `tie` of `Knot`, whose type mentions `Loop<Knot>`, which takes the first
// conformance as its witness.

interface Link<E>
{
}

interface Tie
{
    func tie(loop : Loop<Knot>) -> Int;
}

struct Wrap<T : Tie>
{
}

struct Loop<T : Link<Wrap<Knot>>>
{
}

struct Knot : Link<Wrap<Knot>>, Tie
{
    func tie(loop : Loop<Knot>) -> Int
    {
        return 1;
    }
}
