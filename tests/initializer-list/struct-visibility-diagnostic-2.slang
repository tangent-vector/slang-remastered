//TEST:SIMPLE(diag=CHECK,exit-code=0):

public struct Visibility
{
  internal var x : int;
//CHECK:       ^ default initializer will not initialize field
//CHECK:       ^ default initializer for 'Visibility' will not initialize field 'x'
  public var y : int = 5;
  // will synthesize a constructor
  // __init(int y = 0)
}

func test()
{
    var t1 : Visibility = Visibility();
}


