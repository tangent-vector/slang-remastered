//TEST:SIMPLE(diag=diag):

interface IThing
{
    [mutating]
    func f();

    func g();
}

struct MyThing: IThing
{
    var a : int = 0;

    [mutating]
    func f()
    {
        a = 10;
    }

    func g() {}
}

func g(x : IThing)
{
    x.g();
}

func f(x : inout IThing)
{
    x.f();
}

func h<T:IThing>(x : inout T)
{
    x.f();
}

func entry()
{
    var concrete : MyThing;
    var interfaceTyped : IThing = MyThing();

    g(interfaceTyped); // No error
    g(concrete); // No error
    f(interfaceTyped); // No error
    h(concrete); // No error
    f(concrete); // ERROR!
/*diag:
     ^ concrete type passed to interface-typed output parameter
     ^ argument passed to parameter 'x' is of concrete type 'MyThing', but interface-typed output parameters require interface-typed arguments. To allow passing a concrete type to this function, you can replace 'IThing x' with a generic 'T x' and a 'where T : IThing' constraint.
*/
}
