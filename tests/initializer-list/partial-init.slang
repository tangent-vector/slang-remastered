//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUFFER):

struct PartialInit {
  // warning: not all members are initialized.
  // members should either be all-uninitialized or all-initialized with
  // default expr.
  var x : int;
  var y : int = 1;
  // compiler synthesizes:
  // __init(int x = {}, int y = 1);
}

struct PartialInit2 {
  var x : int = 1;
  var y : int;
  // __init(int x, int y = {});
}
//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;
func test()
{
  var p1 : PartialInit = PartialInit(2); // calls `__init`, result is `{2,1}`.
  // BUFFER: 2
  outputBuffer[0] = p1.x;
  // BUFFER-NEXT: 1
  outputBuffer[1] = p1.y;


  var p2 : PartialInit = PartialInit(2, 3); // calls `__init`, result is {2, 3}
  // BUFFER-NEXT: 2
  outputBuffer[2] = p2.x;
  // BUFFER-NEXT: 3
  outputBuffer[3] = p2.y;

  var p3 : PartialInit2 = PartialInit2(4, 5); // calls `__init`, result is {4, 5}
  // BUFFER-NEXT: 4
  outputBuffer[4] = p3.x;
  // BUFFER-NEXT: 5
  outputBuffer[5] = p3.y;

  var p4 : PartialInit = PartialInit(); // calls `__init`, result is {0, 1}
  // BUFFER-NEXT: 0
  outputBuffer[6] = p4.x;
  // BUFFER-NEXT: 1
  outputBuffer[7] = p4.y;

  var p5 : PartialInit2 = PartialInit2(); // calls `__init`, result is {1, 0}
  // BUFFER-NEXT: 1
  outputBuffer[8] = p5.x;
  // BUFFER-NEXT: 0
  outputBuffer[9] = p5.y;
}

[shader("compute")]
entry_point computeMain()
{
    test();
}
