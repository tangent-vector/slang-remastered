//TEST:INTERPRET(filecheck=CHECK):

// A type declares a constructor with `init` and a subscript with `subscript`, and each
// takes parameters of the form `name : Type`. The test runs a program that creates a
// value with the constructor and reads and writes its elements with the subscript.
//
// This test is for the legacy front end, whose parser reads the form as a form of the
// legacy language.

struct Pair
{
    var first : int;
    var second : int;

    init(first : int, second : int)
    {
        this.first = first;
        this.second = second;
    }

    subscript(index : int) -> int
    {
        get { return index == 0 ? first : second; }
        set { if (index == 0) first = newValue; else second = newValue; }
    }
}

func main()
{
    var pair = Pair(3, 4);
    pair[1] = pair[0] + pair[1];

    // CHECK: 3 7
    printf("%d %d\n", pair[0], pair[1]);
}
