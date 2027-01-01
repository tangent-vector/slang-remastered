#language slang remastered
module enums;

// An enum becomes an enum type whose tag type is `Int`. A case has no instruction of
// its own: a use of a case is the number of the cases before it in its enum, as a value
// of the enum.

enum Color { red, green, blue }

func favorite() -> Color
{
    return Color.green;
}

func chosen(warm : Bool) -> Color
{
    let cool = Color.blue;
    return warm ? Color.red : cool;
}

// An enum states its conformances among its bases and holds functions and
// constructors, as a struct does. A conformance of an enum becomes a witness table, a
// function of an enum that is called on an instance takes the instance as its first
// parameter, and a constructor of an enum returns the instance that it fills in.

interface Ranked
{
    func rank() -> Int;
}

enum Medal : Ranked
{
    case gold;
    case silver;

    init()
    {
        this = Medal.silver;
    }

    func rank() -> Int
    {
        return 1;
    }
}

func rankOf<T : Ranked>(value : T) -> Int
{
    return value.rank();
}

func rankOfDefault() -> Int
{
    return rankOf(Medal());
}
