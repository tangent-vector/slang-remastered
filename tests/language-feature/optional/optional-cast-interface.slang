//TEST:INTERPRET(filecheck=CHECK):

interface IShape
{
    func area() -> int;
}

struct Square : IShape
{
    var side : int;
    func area() -> int { return side * side; }
}

func main()
{
    // Coerce Optional<Square> with a value to Optional<IShape>
    var sq : Square = Square(3);
    var optSq : Optional<Square> = sq;
    var sh : Optional<IShape> = optSq; // implicit coercion: Optional<Square> -> Optional<IShape>

    // CHECK: 9
    if (sh.hasValue)
        printf("%d\n", sh.value.area());

    // Coerce Optional<Square>(none) to Optional<IShape> — must preserve hasValue=false
    var noSq : Optional<Square> = none;
    var noSh : Optional<IShape> = noSq; // implicit coercion: Optional<Square>(none) -> Optional<IShape>

    // CHECK: none
    if (!noSh.hasValue)
        printf("none\n");
}
