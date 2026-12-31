#language slang remastered
module errors;

// A function that throws states the type of its errors in its function type, and the
// function type of the IR has that type as an attribute. A `throw` that no `catch`
// clause takes is a `throw` instruction.

enum Failure
{
    case tooSmall;
    case tooLarge;
}

func checked(value : Int) throws Failure -> Int
{
    if (value < 0)
        throw Failure.tooSmall;
    return value;
}

// A call of a function that throws is a `tryCall` instruction, which ends its block.
// The call goes on in one block with its result, or in another with its error. In a
// function that throws errors of the same type, that second block throws the error.

func twice(value : Int) throws Failure -> Int
{
    let once = try checked(value);
    return once + once;
}

// A `do`-`catch` statement is a loop that runs once, around a loop that runs once for
// each clause. A `throw` and a call that throws jump from the `do` statement to the
// block of the clause that takes the error: with the error as the argument of the
// jump, for a clause that names the type of its errors, and without one, for a clause
// that takes every error.

struct Problem
{
    var code : Int;

    init(value : Int)
    {
        code = value;
    }
}

func recover(value : Int) -> Int
{
    var result = 0;
    do
    {
        result = try checked(value);
        if (result > 100)
            throw Problem(result);
    }
    catch (failure : Failure)
    {
        result = 1;
    }
    catch
    {
        result = 2;
    }
    return result;
}

// An error that no clause of a `do`-`catch` statement takes goes on to what is around
// the statement, which is the caller of the function here. The statement of a clause
// reads the error from the parameter of its block.

func passOn(value : Int) throws Failure -> Int
{
    do
    {
        throw Problem(try checked(value));
    }
    catch (problem : Problem)
    {
        return problem.code;
    }
}

// A function type that throws is a type like any other, also as a generic argument.

func countOf<T>() -> Int
{
    return 1;
}

func countOfThrowing() -> Int
{
    return countOf<() throws Failure -> Int>();
}
