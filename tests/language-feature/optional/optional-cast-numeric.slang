//TEST:INTERPRET(filecheck=CHECK):

// Test implicit Optional<int> -> Optional<float> coercion

func main()
{
    // Test coercion of some value inline
    var some : Optional<int> = 7;
    var f : Optional<float> = some; // implicit coercion: Optional<int> -> Optional<float>
    // CHECK: some
    if (f.hasValue)
        printf("some\n");
    // CHECK: 7.0
    if (f.hasValue)
        printf("%.1f\n", f.value);

    // Test coercion of none inline
    var none_val : Optional<int> = none;
    var none_f : Optional<float> = none_val; // implicit coercion: Optional<int>(none) -> Optional<float>
    // CHECK: none
    if (!none_f.hasValue)
        printf("none\n");
}
