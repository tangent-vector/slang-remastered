//TEST:INTERPRET(filecheck=CHECK):

// A module that declares `public import` of another module exports the declarations of
// that module. The test runs a program that calls a function which it can reach only
// through the `public import` in the module that it imports.

import public_import_middle;

func main()
{
    // CHECK: 42
    printf("%d\n", doubled(21));
}
