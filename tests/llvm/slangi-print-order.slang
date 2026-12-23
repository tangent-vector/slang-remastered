//TEST:INTERPRET(filecheck=CHECK):

// `slangi` writes the lines that a program prints in the order in which the program printed
// them.
//
// The program below prints through three functions of the C runtime library. LLVM replaces a
// call of `printf` whose format string is one line of plain text with a call of `puts`, and a
// call whose format string is a single character with a call of `putchar`, and it keeps the
// other calls of `printf`. The output is in order only if all three functions write to the
// same buffer, and on Windows they do so only because `slangi` exports the three functions.

void main()
{
    // CHECK: first
    // CHECK-NEXT: second 2
    // CHECK-NEXT: 3
    // CHECK-NEXT: fourth 4
    // CHECK-NEXT: fifth
    printf("first\n");
    printf("second %d\n", 2);
    printf("3");
    printf("\n");
    printf("fourth %d\n", 4);
    printf("fifth\n");
}
