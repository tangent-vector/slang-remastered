//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUF): -output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer

interface From<X> {
  init(x : X);
}
extension float: From<float> {
  init(x : float) { this = x; }
}
func test<T : From<float>>(v : float) -> T
{
    var u : T;
    u = T(5.0f);
    return u;
}

param outputBuffer : RWStructuredBuffer<float>;
[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    var v : float = test<float>(5.0);
    //BUF: 5.0
    outputBuffer[0] = v;
}