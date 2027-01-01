//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUFFER):-output-using-type

struct NonCStyle
{
  var x : int = 3;
  var y : float = 4.0f;
  var z : int[2] = int[2](5, 6);
  var w : float2 = float2(7.0f, 8.0f);

  init(x : int)
  {
    this.x = x;
  }

  init(x : int, y : float)
  {
    this.x = x;
    this.y = y;
  }

  init(arr : int[2])
  {
    this.z[0] = arr[0];
    this.z[1] = arr[1];
  }

  init(vec : float2)
  {
    this.w= vec;
  }
}

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0   0 0 0 0 0 0   0 0 0 0 0 0   0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;
func test()
{
  var idx : int = 0;
  var s1 : NonCStyle = NonCStyle(1);
  outputBuffer[idx++] = s1.x;
  // BUFFER: 1
  outputBuffer[idx++] = s1.y;
  // BUFFER: 4.0
  outputBuffer[idx++] = s1.z[0];
  // BUFFER: 5
  outputBuffer[idx++] = s1.z[1];
  // BUFFER: 6
  outputBuffer[idx++] = s1.w.x;
  // BUFFER: 7
  outputBuffer[idx++] = s1.w.y;
  // BUFFER: 8

  var s2 : NonCStyle = NonCStyle(1, 12.0);
  outputBuffer[idx++] = s2.x;
  // BUFFER: 1
  outputBuffer[idx++] = s2.y;
  // BUFFER: 12.0
  outputBuffer[idx++] = s2.z[0];
  // BUFFER: 5
  outputBuffer[idx++] = s2.z[1];
  // BUFFER: 6
  outputBuffer[idx++] = s2.w.x;
  // BUFFER: 7
  outputBuffer[idx++] = s2.w.y;
  // BUFFER: 8

  var s3 : NonCStyle = NonCStyle(Array<int, 2>(21u, 22u));
  outputBuffer[idx++] = s3.x;
  // BUFFER: 3
  outputBuffer[idx++] = s3.y;
  // BUFFER: 4.0
  outputBuffer[idx++] = s3.z[0];
  // BUFFER: 21
  outputBuffer[idx++] = s3.z[1];
  // BUFFER: 22
  outputBuffer[idx++] = s3.w.x;
  // BUFFER: 7
  outputBuffer[idx++] = s3.w.y;
  // BUFFER: 8

  var s4 : NonCStyle = NonCStyle(float2(31, 32));
  outputBuffer[idx++] = s4.x;
  // BUFFER: 3
  outputBuffer[idx++] = s4.y;
  // BUFFER: 4.0
  outputBuffer[idx++] = s4.z[0];
  // BUFFER: 5
  outputBuffer[idx++] = s4.z[1];
  // BUFFER: 6
  outputBuffer[idx++] = s4.w.x;
  // BUFFER: 31
  outputBuffer[idx++] = s4.w.y;
  // BUFFER: 32
}

[shader("compute")]
entry_point computeMain()
{
    test();
}
