#language slang remastered
module structs;

// A struct becomes a struct type with a key for each field. A function that is called
// on an instance takes the instance as its first parameter, and a constructor returns
// the instance that it fills in.

struct Meters
{
    var value : Float;

    init(v : Float)
    {
        value = v;
    }

    init()
    {
        this.value = 0;
        return;
    }

    func doubled() -> Float
    {
        return value * 2;
    }

    static func one() -> Meters
    {
        return Meters(1);
    }

    struct Pair
    {
        var first : Meters;
        var second : Meters;

        init(a : Meters, b : Meters)
        {
            first = a;
            second = b;
        }
    }
}

func total(pair : Meters.Pair) -> Float
{
    return pair.first.value + pair.second.value;
}

func replaced(pair : Meters.Pair) -> Meters.Pair
{
    var result = pair;
    result.first.value = Meters.one().value;
    return result;
}
