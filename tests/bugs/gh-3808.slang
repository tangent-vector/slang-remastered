//TEST:SIMPLE(filecheck=CHECK,exit-code=2): -target spirv

// CHECK: cyclic reference
interface IFoo { func ff(); }
interface I : IFoo,K { func doThing(); } // ': I' is the problem.
interface J : K {}
interface K : I { func doThingK(); }
struct S<T: I> {
 var t : T;
}

func t<T : I>(j : T)
{
    j.doThing();
}

[shader("compute")]
[numthreads(1,1,1)]
entry_point main()
{

}