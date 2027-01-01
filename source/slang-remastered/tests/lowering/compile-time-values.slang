// compile-time-values.slang

//
// The generic argument of a value parameter is a compile-time value, which the checker
// computes from the expression that states it. This test lowers the compile-time values
// that come from a call of an arithmetic operator or from a compile-time constant:
//
// - A call of an arithmetic operator with constant arguments is the constant that the
//   operator computes, and a compile-time constant is the value of its initial value.
// - A call whose result depends on a value parameter is a stuck call. Lowering gives it
//   a `constexpr` instruction of the IR, in the block of the innermost IR generic that
//   defines a value parameter on which the call depends. The passes over the IR compute
//   the instruction once a `specialize` instruction gives the generic its arguments.
// - A compile-time constant that a generic struct declares is an IR constant inside an
//   IR generic, and a use of it states the generic arguments of its reference.
//

struct Fixed<let N : Int>
{
    var value : Int;

    // The types of this function state the stuck call `N + 1` twice, and the IR generic
    // of the function holds one instruction for it.

    func next(other: Fixed<N + 1>) -> Fixed<N + 1>
    {
        return other;
    }

    // A stuck call can be an argument of another stuck call.

    func twiceNext(other: Fixed<(N + 1) * 2>) -> Int
    {
        return other.value;
    }
}

//
// The element count of an array type is a compile-time value as well. The loop over the
// array `cells` counts up to the value of the instruction of the stuck call `Width *
// Height`.
//

struct Grid<let Width : Int, let Height : Int>
{
    var cells : Int[Width * Height];
    var border : Fixed<-Width>;

    func sum() -> Int
    {
        var total = 0;
        for (cell in cells)
        {
            total += cell;
        }
        return total;
    }
}

//
// A type that names a compile-time constant has the value of the constant in place of
// the name, and a type that states a call of an operator with constant arguments has
// the result in place of the call: the types of the parameters `sized` and `cells`
// below are `Fixed<7>` and `Int[6]`.
//
// The call of `getNext` infers `N` from its first argument, because the stuck call
// `N + 1` in the type of the second parameter says nothing about `N`. The call is
// valid because `N + 1` is 4 for an `N` of 3.
//

@Compile let kBase = 3;
@Compile let kSize = kBase * 2 + 1;

func getNext<let N : Int>(fixed: Fixed<N>, next: Fixed<N + 1>) -> Fixed<N + 1>
{
    return fixed.next(next);
}

func useCompileTimeValues(
    a: Fixed<3>,
    b: Fixed<4>,
    c: Fixed<8>,
    grid: Grid<2, 3>,
    sized: Fixed<kSize>,
    cells: Int[kSize - 1]) -> Int
{
    let next = a.next(b);
    let inferred = getNext(a, b);
    return next.value + inferred.value + a.twiceNext(c) + grid.sum() + sized.value;
}

//
// A base of an interface can state a stuck call. A witness that a type conforms to
// `IOuter<3>` holds a witness that the type conforms to `IInner<N + 1>` for an `N` of
// 3. Lowering computes that stuck call from the argument of the reference `IOuter<3>`,
// so the `lookupWitness` instruction in `useOuter` has the type of a witness for
// `IInner` at the constant 4, which is the type that `useInner` takes.
//

interface IInner<let N : Int>
{
    func size() -> Int;
}

interface IOuter<let N : Int> : IInner<N + 1>
{
}

struct Sized : IOuter<3>
{
    func size() -> Int
    {
        return 4;
    }
}

func useInner<T : IInner<4>>(value: T) -> Int
{
    return value.size();
}

func useOuter<T : IOuter<3>>(value: T) -> Int
{
    return useInner(value);
}

//
// A compile-time constant that a generic struct declares has a value for each choice of
// generic arguments. Its IR constant stands inside an IR generic, as a function of the
// struct does, and a use of the constant is a `specialize` instruction with the generic
// arguments of its reference: those of `Ring<4>` in `useRing`, and the generic
// parameter of the struct itself in `wrap`.
//

struct Ring<let N : Int>
{
    @Compile static let capacity : Int = N + 1;

    func wrap(index: Int) -> Int
    {
        return index % capacity;
    }
}

func useRing(ring: Ring<4>, index: Int) -> Int
{
    return ring.wrap(index) + Ring<4>.capacity;
}
