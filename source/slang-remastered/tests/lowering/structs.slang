#language slang remastered
module structs;

// A struct becomes a struct type with a key for each field, and a struct that is
// nested in another is named through the outer one. A function that is called on an
// instance takes the instance as its first parameter, and a `static` function takes
// none. A call of a function on an instance passes the instance to that first
// parameter: the value of the base, or the instance of the body when the call names the
// function alone. A constructor returns the instance that it fills in, whether its body
// ends without a `return`, with a bare `return`, or with `return ()`. A field is read
// out of a value, and written through the fields of a place that lead to it.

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

    init(a : Float, b : Float)
    {
        value = a + b;
        return ();
    }

    func doubled() -> Float
    {
        return value * 2;
    }

    func tripled() -> Float
    {
        return doubled() + value;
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

func stretched(pair : Meters.Pair) -> Float
{
    return pair.first.doubled() + Meters.one().tripled();
}

func replaced(pair : Meters.Pair) -> Meters.Pair
{
    var result = pair;
    result.first.value = Meters.one().value;
    return result;
}
