//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUFFER):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

interface IFoo
{
  property bar1 : float {get; set;}
}

struct Foo : IFoo
{
  var data : uint4 = uint4(0);
  property bar1 : float
  {
    get { return asfloat(data.w); }
    set { data.w = asuint(newValue); }
  }
}

func doThing(foo : inout Foo, ipos : uint2)
{
  foo.bar1 = 2;
  foo.bar1 += 1.0f;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] ipos : uint2)
{
  var foo : Foo = Foo();
  doThing(foo, ipos);
  // BUFFER: 3
  outputBuffer[0] = int(foo.bar1);
}
