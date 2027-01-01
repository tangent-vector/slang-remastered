//TEST:INTERPRET(filecheck=CHECK):

// Test recursive Optional<Optional<T>> -> Optional<Optional<U>> coercion

func main()
{
    // Nested some/some: Optional<Optional<int>> -> Optional<Optional<float>>
    var inner : Optional<int> = 5;
    var nested : Optional<Optional<int>> = inner;
    var coerced : Optional<Optional<float>> = nested;

    // CHECK: has-outer
    if (coerced.hasValue)
        printf("has-outer\n");
    // CHECK: has-inner
    if (coerced.hasValue && coerced.value.hasValue)
        printf("has-inner\n");
    // CHECK: 5.0
    if (coerced.hasValue && coerced.value.hasValue)
        printf("%.1f\n", coerced.value.value);

    // Outer-none propagates: Optional<Optional<int>>(none) -> Optional<Optional<float>>(none)
    var outerNone : Optional<Optional<int>> = none;
    var coercedOuterNone : Optional<Optional<float>> = outerNone;

    // CHECK: outer-none
    if (!coercedOuterNone.hasValue)
        printf("outer-none\n");
}
