//TEST:INTERPRET(filecheck=CHECK):

module include_literate;

include "include-literate-impl";

func main() -> int
{
    // CHECK: 142
    printf("%d\n", literateIncludedFunc(42));
    return 0;
}
