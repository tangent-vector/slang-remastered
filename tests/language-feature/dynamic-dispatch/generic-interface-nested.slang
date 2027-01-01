// Nested generic interfaces where both levels use dynamic dispatch.
// ITransform<T> receives an IScaler<T> parameter, and both the
// transform and scaler implementations are resolved at runtime.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

interface IScaler<T : IArithmetic>
{
    func scale(input : T, factor : T) -> T;
}

interface ITransform<T : IArithmetic>
{
    func apply(scaler : IScaler<T>, input : T) -> T;
}

struct MulScaler : IScaler<float>
{
    func scale(input : float, factor : float) -> float { return input * factor; }
}

struct AddScaler : IScaler<float>
{
    func scale(input : float, factor : float) -> float { return input + factor; }
}

struct SingleApply : ITransform<float>
{
    func apply(scaler : IScaler<float>, input : float) -> float
    {
        return scaler.scale(input, 2.0);
        // REPORT: {{.*}} generated {{.*}} dispatch code{{.*}} 2 possible types:
    }
}

struct DoubleApply : ITransform<float>
{
    func apply(scaler : IScaler<float>, input : float) -> float
    {
        return scaler.scale(scaler.scale(input, 2.0), 3.0);
        // REPORT: {{.*}} generated {{.*}} dispatch code{{.*}} 2 possible types:
        // REPORT: {{.*}} generated {{.*}} dispatch code{{.*}} 2 possible types:
    }
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : int3)
{
    var id : int = tid.x;

    var scaler : IScaler<float>;
    if (id == 0)
        scaler = MulScaler();
    else
        scaler = AddScaler();

    var xform : ITransform<float>;
    if (id == 0)
        xform = SingleApply();
    else
        xform = DoubleApply();

    // SingleApply + MulScaler: 5.0 * 2.0 = 10.0
    outputBuffer[0] = xform.apply(scaler, 5.0);
    // CHECK: 10.0
    // REPORT: {{.*}} generated {{.*}} dispatch code{{.*}} 2 possible types:

    // Test with other combination: DoubleApply + AddScaler
    var xform2 : ITransform<float> = DoubleApply();
    var scaler2 : IScaler<float> = AddScaler();
    // DoubleApply + AddScaler: (5.0 + 2.0) + 3.0 = 10.0
    outputBuffer[1] = xform2.apply(scaler2, 5.0);
    // CHECK: 10.0

    // DoubleApply + MulScaler: (5.0 * 2.0) * 3.0 = 30.0
    var scaler3 : IScaler<float> = MulScaler();
    outputBuffer[2] = xform2.apply(scaler3, 5.0);
    // CHECK: 30.0
}
