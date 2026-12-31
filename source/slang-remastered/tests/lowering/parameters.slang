#language slang remastered
module parameters;

// A parameter of any mode but `in` is a pointer: to the place of its argument, or, for
// the mode `borrow`, to a temporary that holds the value of its argument.

func set(a : out Int)
{
    a = 1;
}

func swap(a : inout Int, b : inout Int)
{
    let t = a;
    a = b;
    b = t;
}

func increment(a : ref Int)
{
    a = a + 1;
}

func read(a : borrow Int) -> Int
{
    return a;
}

func caller() -> Int
{
    var x : Int;
    var y = 2;
    set(x);
    swap(x, y);
    increment(y);
    return read(x + y);
}
