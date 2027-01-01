//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUFFER):

struct DefaultMember {
  var x : int = 0;
  var y : int = 1;
  // compiler synthesizes:
  // __init(int x = 0, int y = 1);
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;
func test()
{
   var m1 : DefaultMember = DefaultMember(1); // calls `__init(1)`, initialized to `{1,1}`.

   // BUFFER: 1
   outputBuffer[0] = m1.x;

   // BUFFER-NEXT: 1
   outputBuffer[1] = m1.y;

   var m2 : DefaultMember = DefaultMember(1,2); // calls `__init(1,2)`, initialized to `{1,2}`.

   // BUFFER-NEXT: 1
   outputBuffer[2] = m2.x;
   // BUFFER-NEXT: 2
   outputBuffer[3] = m2.y;
}

[shader("compute")]
entry_point computeMain()
{
    test();
}
