//TEST:INTERPRET(filecheck=CHECK):

// A parameter states its passing mode after its colon, as in `quotient : out int`. The
// test runs a program whose functions write through `out`, `inout`, and `ref` parameters
// and read through a `borrow` parameter, and whose parameters have names that are also
// modifier keywords of the legacy language.
//
// This test is for the legacy front end, whose parser reads the form as a form of the
// legacy language.

func divide(numerator : int, denominator : int, quotient : out int, remainder : inout int)
{
    quotient = numerator / denominator;
    remainder += numerator % denominator;
}

func weigh(sample : int, payload : in int, linear : int) -> int
{
    return sample + payload * linear;
}

struct Counter
{
    var count : int;
}

func increment(counter : ref Counter)
{
    counter.count += 1;
}

func getCount(counter : borrow Counter) -> int
{
    return counter.count;
}

func main()
{
    var quotient : int;
    var remainder : int = 100;
    divide(17, 5, quotient, remainder);

    // CHECK: 3 102 7
    printf("%d %d %d\n", quotient, remainder, weigh(1, 2, 3));

    var counter : Counter;
    counter.count = 5;
    increment(counter);

    // CHECK: 6
    printf("%d\n", getCount(counter));
}
