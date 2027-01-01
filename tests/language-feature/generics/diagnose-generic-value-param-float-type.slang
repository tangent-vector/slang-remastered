//TEST:SIMPLE(diag=CHECK):

// Generic value parameters only support integer and enum types.
// Float, double, and half are all rejected.

func withFloat<let F : float>(x : int) {}
//CHECK:           ^ generic value parameter type 'float' is not supported; only integer and enum types are allowed

func withDouble<let D : double>(x : int) {}
//CHECK:            ^ generic value parameter type 'double' is not supported; only integer and enum types are allowed

func withHalf<let H : half>(x : int) {}
//CHECK:          ^ generic value parameter type 'half' is not supported; only integer and enum types are allowed

func main()
{
}
