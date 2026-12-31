// arrays.slang

//
// The type `T[N]` is the type of the arrays of `N` elements of the type `T`: the
// struct `Array` of the core module at the generic arguments `T` and `N`. This test
// lowers array types and the subscript terms that denote the elements of arrays. The
// IR has a type of its own for arrays, a `getElement` instruction for an element of an
// array that is a value, and a `getElementPtr` instruction for an element of an array
// that is a place with an address.
//

struct Grid
{
    var cells : Int[4];
    var scale : Float;
}

//
// An array that a parameter of the mode `in` holds is a value, and so are its
// elements.
//

func sumOfThree(values: Int[3]) -> Int
{
    return values[0] + values[1] + values[2];
}

//
// An array that a parameter of the mode `inout` holds is a place, and so are its
// elements, which a write and a compound assignment change.
//

func fill(values: inout Int[3], value: Int)
{
    var i = 0;
    while (i < 3)
    {
        values[i] = value;
        i = i + 1;
    }
    values[0] += 1;
}

//
// The element count of an array type can be a generic value parameter, and the
// element type a generic type parameter.
//

func total<let N : Int>(values: Int[N]) -> Int
{
    var result = 0;
    var i = 0;
    while (i < N)
    {
        result = result + values[i];
        i = i + 1;
    }
    return result;
}

func first<T, let N : Int>(values: T[N]) -> T
{
    return values[0];
}

//
// The element type of an array type can be an array type. The type `Float[2][3]` is
// the type of the arrays of three elements of the type `Float[2]`, so the first index
// after such an array chooses among three arrays.
//

func getElementOfNestedArray(rows: Float[2][3]) -> Float
{
    return rows[2][1];
}

//
// A local variable and a field can have an array type. A call infers the element
// type and the element count from the type of an array that it passes, and the type
// `Array<Int, 3>` is the type `Int[3]`.
//

func useArrays(grid: inout Grid) -> Int
{
    var local : Int[3];
    fill(local, 7);
    grid.cells[2] = sumOfThree(local);
    let copy : Array<Int, 3> = local;
    return total(local) + total(grid.cells) + first(copy);
}

//
// A call whose callee is an array type creates an array from the values of its
// elements. The callee `T[]` is the type of the arrays of as many elements as the
// call states arguments.
//

func makeArrays(x: Float) -> Int
{
    let floats = Float[2](x, 2);
    var counts = Int[](4, 5, 6);
    counts[0] = Int[2](7, 8)[1];
    let rows = Int[2][2](Int[2](1, 2), Int[](3, 4));
    return counts[0] + rows[1][0];
}

func makePair<T>(first: T, second: T) -> T[2]
{
    return T[2](first, second);
}
