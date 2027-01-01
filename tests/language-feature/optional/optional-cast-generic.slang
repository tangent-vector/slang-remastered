//TEST:INTERPRET(filecheck=CHECK):

interface IValue
{
    func get() -> int;
}

struct ConcreteValue : IValue
{
    var x : int;
    func get() -> int { return x; }
}

// Generic function that returns Optional<IValue> from Optional<T : IValue>
func wrap<T : IValue>(v : Optional<T>) -> Optional<IValue>
{
    return v; // implicit coercion: Optional<T> -> Optional<IValue>
}

func main()
{
    // Test coercion with a value — function call works for the some case
    var cv : ConcreteValue = ConcreteValue(42);
    var optCv : Optional<ConcreteValue> = cv;
    var iv : Optional<IValue> = wrap(optCv);

    // CHECK: 42
    if (iv.hasValue)
        printf("%d\n", iv.value.get());

    // Test none path inline — avoid the pre-existing interpreter limitation
    // with Optional<interface> returned from conditional-return functions
    var empty : Optional<ConcreteValue> = none;
    var emptyIV : Optional<IValue> = empty; // inline implicit coercion

    // CHECK: empty
    if (!emptyIV.hasValue)
        printf("empty\n");
}
