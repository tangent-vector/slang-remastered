//TEST:SIMPLE(diag=CHECK):

// Passing a type argument that does not conform to the required interface
// constraint produces error 38029.

interface ITransformable
{
    func transform(x : float) -> float;
}

struct PlainData
{
    var value : float;
}

func applyTransform<T : ITransformable>(obj : T, x : float) -> float
{
    return obj.transform(x);
}

func test() -> float
{
    var p : PlainData = PlainData(1.0);
    return applyTransform<PlainData>(p, 1.0);
//CHECK:   ^^^^^^^^^^^^^^ type argument doesn't conform to interface
//CHECK:   ^^^^^^^^^^^^^^ type argument 'PlainData' does not conform to the required interface 'ITransformable'
}
