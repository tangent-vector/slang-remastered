//TEST:INTERPRET(filecheck=CHECK,exit-code=1):
//TEST:INTERPRET(filecheck=CHECK,exit-code=1): -entry mainWithOneParameter
//TEST:INTERPRET(filecheck=CHECK,exit-code=1): -entry mainWithFloatCount
//TEST:INTERPRET(filecheck=CHECK,exit-code=1): -entry mainWithIntArguments
//TEST:INTERPRET(filecheck=CHECK,exit-code=1): -entry mainWithOutCount
//TEST:INTERPRET(filecheck=CHECK,exit-code=1): -entry mainWithInOutArguments
//TEST:INTERPRET(filecheck=RESULT): -entry mainWithIntResult

// `slangi` calls the entry point of a program as a C function, and it can do so only for a
// fixed set of signatures. It reports an entry point with any other signature, and does not
// call it. Each entry point below but the last has a signature that `slangi` does not support, for
// the reason that the comment above it gives, and each has a test line of its own.

// CHECK: slangi cannot call
// CHECK-NOT: unreachable

// The result type is neither `void` nor `int`.
func main() -> float
{
    printf("unreachable\n");
    return 1.0;
}

// The entry point declares one parameter, and not two or none.
func mainWithOneParameter(count : int)
{
    printf("unreachable\n");
}

// The first parameter is not an `int`.
func mainWithFloatCount(count : float, arguments : NativeString*)
{
    printf("unreachable\n");
}

// The second parameter is not a pointer.
func mainWithIntArguments(count : int, arguments : int)
{
    printf("unreachable\n");
}

// The first parameter is an `out` parameter. The machine code of the entry point receives
// such a parameter as a pointer, where `slangi` would pass the count of the arguments.
func mainWithOutCount(count : out int, arguments : NativeString*)
{
    count = 0;
    printf("unreachable\n");
}

// The second parameter is an `inout` parameter.
func mainWithInOutArguments(count : int, arguments : inout NativeString*)
{
    printf("unreachable\n");
}

// `slangi` calls this entry point, and discards its result: the entry point returns 3, and the
// test line expects the exit code 0.

// RESULT: called
func mainWithIntResult() -> int
{
    printf("called\n");
    return 3;
}
