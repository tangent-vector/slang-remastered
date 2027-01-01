//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUFFER):

struct ExplicitCtor
{
  var x : int;
  var y : int;
  init(x : int)
  {
    this.x = x;
    this.y = x + 5;
  }
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;
func test()
{
  // case 1: initialized with synthesized ctor call using legacy logic to form arguments,
  // and `c1` is now `{0,0}`.
  var c1 : ExplicitCtor = ExplicitCtor(4);

  // BUFFER: 4
  outputBuffer[0] = c1.x;
  // BUFFER-NEXT: 9
  outputBuffer[1] = c1.y;


  var c2 : ExplicitCtor = ExplicitCtor(10);

  // BUFFER: A
  outputBuffer[2] = c2.x;
  // BUFFER-NEXT: F
  outputBuffer[3] = c2.y;
}

[shader("compute")]
entry_point computeMain()
{
    test();
}
