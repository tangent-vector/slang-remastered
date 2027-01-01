//TEST:INTERPRET(filecheck=CHECK):

// A module names each further source file that it comprises with `include`. The test
// runs a program that calls a function which the included file declares.

module include_declaration;

include "include-declaration-part";

func main()
{
    // CHECK: 12
    printf("%d\n", tripled(4));
}
