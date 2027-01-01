// Division and remainder by -1 in array sizes that depend on a generic value parameter. The
// front end folds them in `BuiltinOperationIntVal::tryFoldImpl` once the generic is specialized,
// through `MathIntOps::div` and `MathIntOps::rem`, which do not use a host division instruction
// that would trap (SIGFPE) on `INT_MIN / -1`. For `N == INT_MIN`, the quotient does not fit in
// `int`, so both results are target-defined and the front end leaves them unfolded; the arguments
// below avoid that case.
//TEST:INTERPRET(filecheck=CHECK):

func divNeg1<let N : int>() -> int
{
    var a : int[N / -1]; // N / -1 == -N, unless N == INT_MIN
    return a.getCount();
}
func modNeg1<let N : int>() -> int
{
    var a : int[(N % -1) + 5]; // N % -1 == 0 unless N == INT_MIN  ->  size 5
    return a.getCount();
}

func main()
{
    printf("%d\n", divNeg1<-12>()); // -(-12) = 12
    //CHECK: 12
    printf("%d\n", modNeg1<99>()); // 0 + 5 = 5
    //CHECK: 5
}
