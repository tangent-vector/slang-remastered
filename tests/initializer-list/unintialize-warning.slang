//TEST:SIMPLE(diag=CHECK,exit-code=0):

struct CLike
{
  var x : int;
  var y : int;
  // compiler synthesizes:
  // __init(int x, int y);
}

struct ExplicitCtor
{
   var x : int;
   var y : int;
   init(x : int)
   {
      this.x = x;
      this.y = 0;
   }
  // compiler does not synthesize any ctors.
}

struct DefaultMember {
  var x : int = 0;
  var y : int = 1;
  // compiler synthesizes:
  // __init(int x = 0, int y = 1);
}

struct PartialInit1 {
  var x : int;
  var y : int = 1;
  // compiler synthesizes:
  // __init(int x, int y = 1);
}

struct PartialInit2 {
  var x : int = 1;
  var y : int; // warning: not all members are initialized.
  // compiler synthesizes:
  // __init(int x, int y);
}

func func1(c : CLike)
{
}

func func2(e : ExplicitCtor)
{
}

func func3(d : DefaultMember)
{
}

func func4(p : PartialInit1)
{
}

func func5(p : PartialInit2)
{
}

func test()
{
    var c : CLike; // `c` is uninitialized.
    func1(c);
//CHECK: ^ use of uninitialized variable
//CHECK: ^ use of uninitialized variable 'c'

    var e : ExplicitCtor; // `e` is uninitialized.
    func2(e);
//CHECK: ^ use of uninitialized variable
//CHECK: ^ use of uninitialized variable 'e'

    var d : DefaultMember; // `d` is uninitialized.
    func3(d);
//CHECK: ^ use of uninitialized variable
//CHECK: ^ use of uninitialized variable 'd'

    var p1 : PartialInit1; // `p` is uninitialized.
    func4(p1);
//CHECK: ^ use of uninitialized variable
//CHECK: ^ use of uninitialized variable 'p1'

    var p2 : PartialInit2; // `p` is uninitialized.
    func5(p2);
//CHECK: ^ use of uninitialized variable
//CHECK: ^ use of uninitialized variable 'p2'
}
