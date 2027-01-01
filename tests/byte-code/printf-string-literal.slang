//TEST:INTERPRET(filecheck=CHECK):

func main() -> int
{
    var stringValue : String = "string";
    var nativeStringValue : NativeString = "native";
    var condition : bool = true;

    // CHECK: literal
    printf("%s\n", "literal");
    // CHECK: string
    printf("%s\n", stringValue);
    // CHECK: native
    printf("%s\n", nativeStringValue);
    // CHECK: T
    printf("%s\n", condition ? "T" : "F");

    return 0;
}

