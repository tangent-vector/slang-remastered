//TEST:INTERPRET(filecheck=CHECK):

// A parameter states its passing mode after its colon, as in `quotient : out int`. The
// test runs a program whose functions write through `out` and `inout` parameters, and
// whose parameters have names that are also modifier keywords of the legacy language.

func divide(numerator : int, denominator : int, quotient : out int, remainder : inout int)
{
    quotient = numerator / denominator;
    remainder += numerator % denominator;
}

func weigh(sample : int, payload : in int, linear : int) -> int
{
    return sample + payload * linear;
}

func main()
{
    var quotient : int;
    var remainder : int = 100;
    divide(17, 5, quotient, remainder);

    // CHECK: 3 102 7
    printf("%d %d %d\n", quotient, remainder, weigh(1, 2, 3));
}
