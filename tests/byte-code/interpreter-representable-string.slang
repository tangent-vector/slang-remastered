//TEST:INTERPRET(filecheck=CHECK):

// A `NativeString` is a plain pointer, so the program prints a genuinely runtime `NativeString`
// selected by a runtime ternary; and a constant-foldable ternary folds to a string literal.

bool cmpF(float a, float b)
{
    return a < b;
}

void main()
{
    NativeString yes = "yes";
    NativeString no = "no";
    // CHECK: yes
    printf("%s\n", cmpF(1.0, 2.0) ? yes : no);

    // CHECK: true
    printf("%s\n", (1 < 2) ? "true" : "false");
}
