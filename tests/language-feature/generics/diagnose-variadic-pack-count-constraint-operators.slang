//TEST:SIMPLE(diag=CHECK):

func badNotEqual<let N : int, each T>() where countof(T) != N
//CHECK:                                                 ^^ `countof(...)` pack-count constraint requires '=='
//CHECK:                                                 ^^ use '==' for a `countof(...)` pack-count constraint
{
}

func badGreaterEqualLeft<let N : int, each T>() where countof(T) >= N
//CHECK:                                                         ^^ `countof(...)` pack-count constraint requires '=='
//CHECK:                                                         ^^ use '==' for a `countof(...)` pack-count constraint
{
}

func badRightHandCountOf<let N : int, each T>() where N == countof(T)
//CHECK:                                                   ^^^^^^^ `countof(...)` pack-count constraint must be written with `countof(...)` on the left side
//CHECK:                                                   ^^^^^^^ write this constraint as `countof(Pack) == IntExpr`
{
}

func badGreaterEqualRight<let N : int, each T>() where N >= countof(T)
//CHECK:                                                    ^^^^^^^ `countof(...)` pack-count constraint must be written with `countof(...)` on the left side
//CHECK:                                                    ^^^^^^^ write this constraint as `countof(Pack) == IntExpr`
{
}

func badRightHandCountOfWithTrailingExpr<let N : int, each T>()
    where N == countof(T) + 1
//CHECK:       ^^^^^^^ `countof(...)` pack-count constraint must be written with `countof(...)` on the left side
//CHECK:       ^^^^^^^ write this constraint as `countof(Pack) == IntExpr`
    where countof(T) == N
{
}
