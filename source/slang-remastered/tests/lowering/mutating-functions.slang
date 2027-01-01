#language slang remastered
module mutatingFunctions;

// This test shows the IR of functions that state `[mutating]`, and of the calls of
// such functions.

// A function that changes its instance takes the address of the place of the instance
// as its first parameter, and a function that only reads the instance takes its value.
// The body of the first reaches a field of the instance through that address.

struct Counter
{
    var count : Int;

    [mutating]
    func increment()
    {
        count = count + 1;
    }

    // A call that names such a function alone passes the address that the body itself
    // has taken.

    [mutating]
    func add(amount : Int) -> Int
    {
        count += amount;
        increment();
        return count;
    }

    func get() -> Int
    {
        return count;
    }
}

// A call through a field passes the address of the field.

struct Pair
{
    var first : Counter;

    [mutating]
    func bump()
    {
        first.increment();
    }
}

// A call on a local variable passes the address of the variable, and a call of a
// function that only reads its instance loads the instance first.

func callsOnVariable() -> Int
{
    var pair : Pair;
    pair.first.count = 0;
    pair.bump();
    let sum = pair.first.add(3);
    return sum + pair.first.get();
}

// A requirement that states `[mutating]` takes the address of the instance too, and a
// call through a constraint passes the place of a value of the type parameter.

interface IResettable
{
    [mutating]
    func reset();
}

extension Counter : IResettable
{
    [mutating]
    func reset()
    {
        this.count = 0;
    }
}

func resetTwice<T : IResettable>(value : inout T)
{
    value.reset();
    value.reset();
}

func callsThroughConstraint() -> Int
{
    var counter : Counter;
    resetTwice<Counter>(counter);
    return counter.get();
}
