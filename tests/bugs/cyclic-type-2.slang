//TEST:SIMPLE(diag=CHECK):-target spirv

interface IFoo {}
struct TA<T:IFoo> : IFoo
/*CHECK:
       ^^ type contains cyclic reference
       ^^ type 'TA' contains cyclic reference to itself.
*/
{
    var tb : TB<T>;
}

struct TB<T:IFoo>
{
    var ta : TA<T>[2];
}

struct TC : IFoo {}

[shader("compute")]
[numthreads(1,1,1)]
entry_point main()
{
    var ta : TA<TC>;
    ta.tb.ta[0] = ta;
//CHECK:        ^ use of uninitialized variable
//CHECK:        ^ use of uninitialized variable 'ta'
}