//TEST:COMPARE_COMPUTE(targets=all):

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

interface IFoo
{
  static func myAdd(v : This, val : float) -> This;
}

extension<let N : int> vector<float, N> : IFoo
{
  static func myAdd(v : vector<float, N>, val : float) -> vector<float, N>
  {
    return v + vector<float, N>(val);
  }
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
  var index : int = int(dispatchThreadID.x);
  var v : float2 = float2(1.0);
  v = float2.myAdd(v, 2.0);
  outputBuffer[index] = int(v.x);
}

