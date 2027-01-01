//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type
interface IFoo<T>
{
    associatedtype Parameters : IDifferentiablePtrType;
    property parametersDual : DifferentialPtrPair<Parameters> { get; }
}

extension<T: __BuiltinArithmeticType> T: IDifferentiablePtrType
{
    typealias Differential = T;
}

struct Foo<T:__BuiltinArithmeticType> : IFoo<T>
{
    typealias Parameters = Array<T, 1>;
    property parametersDual : DifferentialPtrPair<Parameters>
    {
        get
        {
            var primal : Parameters = Parameters(T(1));
            var diff : Parameters = Parameters(T(2));
            return DifferentialPtrPair<Parameters>(primal, diff);
        }
    }
}

//TEST_INPUT:ubuffer(data=[0 0], stride=4):out,name=output
param output : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var foo : Foo<float>;
    let res = foo.parametersDual;
    output[0] = res.p[0];
    output[1] = res.d[0];

    // CHECK: 1.0
    // CHECK: 2.0
}
