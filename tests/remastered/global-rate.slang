//TEST:INTERPRET(filecheck=CHECK):

// A variable of the rate `@Global` is one variable of the whole program, which a function
// can assign to. The test runs a program whose functions add to such a variable, and
// prints the value that the variable has in the end.
//
// This test is for the legacy front end, whose parser reads the form as a form of the
// legacy language.

@Global var total : int = 3;

func addToTotal(value : int)
{
    total += value;
}

func main()
{
    addToTotal(4);
    addToTotal(5);

    // CHECK: 12
    printf("%d\n", total);
}
