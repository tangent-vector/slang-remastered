//TEST:SIMPLE(diag=CHECK):

func readAt<T, TArray : IArray<T>>(values : TArray, index : int) -> T
{
    return values[index];
}

param values : RWBuffer<float>;

func test() -> float
{
    return readAt<float, RWBuffer<float>>(values, 0);
//CHECK:   ^^^^^^ type argument doesn't conform to interface
//CHECK:   ^^^^^^ type argument 'RWBuffer<float>' does not conform to the required interface 'IArray<float>'
}
