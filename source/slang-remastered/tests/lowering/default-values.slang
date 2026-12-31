#language slang remastered
module defaultValues;

// A call that leaves out an argument evaluates the default value of the parameter
// where the call stands, after the arguments that it states, and passes the result.

func base() -> Int
{
    return 2;
}

func scaled(value : Int, factor : Int = base() + 1, offset : Int = 0) -> Int
{
    return value * factor + offset;
}

struct Counter
{
    var count : Int;

    init(start : Int = 7)
    {
        count = start;
    }

    func plus(amount : Int = 1) -> Int
    {
        return count + amount;
    }
}

func callers() -> Int
{
    let counter = Counter();
    return scaled(base()) + scaled(1, 2) + scaled(1, 2, 3) + counter.plus();
}
