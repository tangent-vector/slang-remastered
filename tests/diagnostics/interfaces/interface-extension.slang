//TEST:SIMPLE(diag=CHECK,non-exhaustive):-target spirv -stage compute -entry main

interface IFoo{}

extension IFoo
//CHECK:  ^^^^ error E30852
//CHECK:  ^^^^ cannot extend interface type 'IFoo'. consider using a generic extension: `extension<T:IFoo> T {...}`
{
    func f() -> int { return 0; }
}