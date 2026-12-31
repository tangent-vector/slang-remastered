#language slang remastered
module errors;

// A function that throws states its error type, and the function type of the IR has
// that type as an attribute. A `throw` statement whose thrown error no `catch` clause
// takes is a `throw` instruction.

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
// Control goes on in one block with the result of the call, or in another with the
// thrown error of the call. No `catch` clause stands around this call, so that second
// block ends with a `throw` instruction.

func twice(value : Int) throws Failure -> Int
{
    let once = try checked(value);
    return once + once;
}

// Lowering turns a `do`-`catch` statement into loops that each run once: one for the
// whole statement, and inside it one for each clause. A `throw` statement, and the
// second block of a call that throws, end with a jump from the `do` statement to the
// block of the clause that takes the thrown error. The jump passes the thrown error as
// its argument for a clause with a parameter, and passes nothing for a clause without
// one.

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

// A thrown error that no clause of a `do`-`catch` statement takes goes on as if the
// statement did not stand around it. No other `do`-`catch` statement stands around
// this one, so the second block of the call ends with a `throw` instruction. The
// statement of a clause reads the thrown error from the parameter of its block.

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

// A thrown error goes to the innermost `do`-`catch` statement that has a clause for
// it: the first `throw` jumps to the clause of the inner statement, and the second
// block of the call, whose thrown error that clause does not take, jumps to the clause
// of the outer statement. The clauses of a statement take no thrown error of their own
// statements, so the `throw` of the inner clause jumps to the clause of the outer
// statement as well.

func nested(value : Int) -> Int
{
    do
    {
        do
        {
            if (value > 100)
                throw Problem(value);
            return try checked(value);
        }
        catch (problem : Problem)
        {
            throw Failure.tooLarge;
        }
    }
    catch (failure : Failure)
    {
        return 0;
    }
}

// Lowering adds nothing for a `defer` statement whose scope a thrown error leaves. The
// jump to the clause leaves the scope as any other jump does, and the pass `lowerDefer`
// of the IR finds it from the block at the end of the scope, which the `defer`
// instruction names.

func cleanUp(value : Int) -> Int
{
    var result = 0;
    do
    {
        defer
        {
            result = result + 1;
        }
        result = try checked(value);
    }
    catch
    {
        result = 2;
    }
    return result;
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
