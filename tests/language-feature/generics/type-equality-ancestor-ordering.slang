//TEST:SIMPLE(diag=CHECK):

struct Box<T>
{
    struct Nested<U> {}
}

// `Box<X>` is an ancestor of `Box<X>.Nested<X>`.
func triggerA<X>() where Box<X> == Box<X>.Nested<X>
{
}

func triggerB<X>() where Box<X>.Nested<X> == Box<X>
{
}

func useIt()
{
    triggerA<int>();
/*CHECK:
    ^^^^^^^^ E38029
    ^^^^^^^^ type argument 'Box<int>.Nested<int>' does not conform to the required interface 'Box<int>'
*/
    triggerB<int>();
/*CHECK:
    ^^^^^^^^ E38029
    ^^^^^^^^ type argument 'Box<int>.Nested<int>' does not conform to the required interface 'Box<int>'
*/
}
