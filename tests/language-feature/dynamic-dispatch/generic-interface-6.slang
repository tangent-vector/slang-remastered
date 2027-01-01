// Generic interfaces specialized with a user-defined struct should support
// dynamic dispatch. Tests ITransform<T> where T is a Vec2 struct, verifying
// that non-builtin type arguments work through dynamic dispatch.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

struct Vec2
{
    var x : float;
    var y : float;
}

interface ITransform<T>
{
    func apply(v : T) -> T;
    func reduce(v : T) -> float;
}

struct ScaleTransform : ITransform<Vec2>
{
    func apply(v : Vec2) -> Vec2 { return Vec2(v.x * 2.0, v.y * 2.0); }
    func reduce(v : Vec2) -> float { return v.x + v.y; }
}

struct NegateTransform : ITransform<Vec2>
{
    func apply(v : Vec2) -> Vec2 { return Vec2(-v.x, -v.y); }
    func reduce(v : Vec2) -> float { return v.x * v.y; }
}

func makeTransform(id : int) -> ITransform<Vec2>
{
    if (id == 0) return ScaleTransform();
    else return NegateTransform();
}

func test(id : int, x : float, y : float) -> float
{
    let t = makeTransform(id);
    var v : Vec2 = Vec2(x, y);
    let result = t.apply(v);
//REPORT: generated dynamic dispatch code for this site. 2 possible types
    return t.reduce(result);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    // ScaleTransform: apply(3,4) = (6,8), reduce(6,8) = 6+8 = 14
    outputBuffer[0] = test(0, 3.0, 4.0); // CHECK: 14.0
    // NegateTransform: apply(3,4) = (-3,-4), reduce(-3,-4) = (-3)*(-4) = 12
    outputBuffer[1] = test(1, 3.0, 4.0); // CHECK: 12.0
}
