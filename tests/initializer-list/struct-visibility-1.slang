
//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUFFER):

public struct Visibility
{
  internal var x : int = 1;
  public var y : int = 5;

  func getX() -> int { return x; }
}


//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;
func test(index : inout uint)
{
  var t1 : Visibility = Visibility(); // OK, initialized to {1,5} via ctor call.
  // BUFFER: 1
  outputBuffer[index++] = t1.getX();
  // BUFFER-NEXT: 5
  outputBuffer[index++] = t1.y;

  var t2 : Visibility = Visibility(1); // OK, initialized to {1,1} via ctor call.
  // BUFFER-NEXT: 1
  outputBuffer[index++] = t2.getX();
  // BUFFER-NEXT: 1
  outputBuffer[index++] = t2.y;
}

internal struct Visibility2
{
  // Visibility3 type is considered as C-style struct.
  // Because all members have the same visibility as the type.
  // Therefore we will attempt the legacy fallback logic for
  // initializer-list syntax.
  // Note that c-style structs can still have init exprs on members.
  internal var x : int;
  internal var y : int = 2;
  // compiler synthesizes:
  // internal __init(int x, int y = 2);
}

internal func test2(index : inout uint)
{
  var t : Visibility2 = Visibility2(3, 4); // OK, initialized to {3,4} via ctor call.
  // BUFFER-NEXT: 3
  outputBuffer[index++] = t.x;
  // BUFFER-NEXT: 4
  outputBuffer[index++] = t.y;

  var t1 : Visibility2 = Visibility2(1); // OK, initialized to {1,2} via ctor call.
  // BUFFER-NEXT: 1
  outputBuffer[index++] = t1.x;
  // BUFFER-NEXT: 2
  outputBuffer[index++] = t1.y;

  var t2 : Visibility2 = Visibility2(); // OK, initialized to {0, 2} via legacy logic.
  // BUFFER-NEXT: 0
  outputBuffer[index++] = t2.x;
  // BUFFER-NEXT: 2
  outputBuffer[index++] = t2.y;
}

internal struct Visibility3
{
  // Visibility4 type is considered as C-style struct.
  // And we still synthesize a ctor for member initialization.
  // Because Visibility4 has no public members, the synthesized
  // ctor will take 0 arguments.
  internal var x : int = 1;
  internal var y : int = 2;
  // compiler synthesizes:
  // internal __init(int x = 1, int y = 2);
}

internal func test3(index : inout uint)
{
  var t : Visibility3 = Visibility3(0, 0); // OK, initialized to {0,0} via ctor call.
  // BUFFER-NEXT: 0
  outputBuffer[index++] = t.x;
  // BUFFER-NEXT: 0
  outputBuffer[index++] = t.y;

  var t1 : Visibility3 = Visibility3(3); // OK, initialized to {3,2} via ctor call.
  // BUFFER-NEXT: 3
  outputBuffer[index++] = t1.x;
  // BUFFER-NEXT: 2
  outputBuffer[index++] = t1.y;

  var t2 : Visibility3 = Visibility3(); // OK, initialized to {1,2} via ctor call.
  // BUFFER-NEXT: 1
  outputBuffer[index++] = t2.x;
  // BUFFER-NEXT: 2
  outputBuffer[index++] = t2.y;
}

[shader("compute")]
entry_point computeMain()
{
    var index : uint = 0;
    test(index);
    test2(index);
    test3(index);
}
