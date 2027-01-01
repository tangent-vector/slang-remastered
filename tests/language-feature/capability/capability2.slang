//TEST:SIMPLE(diag=CHECK): -target spirv -entry main -stage compute
//TEST:SIMPLE(diag=CHECK_IGNORE_CAPS,exit-code=0): -target spirv -entry main -stage compute -ignore-capabilities
module test;

[require(spvAtomicFloat16AddEXT)]
interface IFoo
{
    [require(spvRayQueryKHR)]
    func method1();
//CHECK: ^^^^^^^ see declaration of 'method1'

    func method2();
//CHECK: ^^^^^^^ see declaration of 'method2'
}

interface IFoo2
{
    func method3();
}

[require(spvGroupNonUniformArithmetic)]
func useNonUniformArithmetic()
{}

[require(spvRayQueryKHR)]
func useRayQueryKHR()
{}

[require(spvAtomicFloat16AddEXT)]
func useAtomicFloat16()
{}

// This should be OK, uses nothing past what is declared in the interface.
struct Impl1 : IFoo
{
    func method1()
    {
        useAtomicFloat16();
        useRayQueryKHR();
    }

    func method2()
    {
        useAtomicFloat16();
    }
}

struct Impl2 : IFoo, IFoo2
{
    // error here because explicit requirement is on `method1`
    func method1()
//CHECK: ^^^^^^^ capability incompatible with interface
//CHECK: ^^^^^^^ 'method1' uses capability 'spvGroupNonUniformArithmetic' that is incompatable with the interface requirement
    {
        useRayQueryKHR();
        useNonUniformArithmetic();
    }

    // error here because capabilities are explicitly tagged on
    // the requirement parent `IFoo`
    func method2()
//CHECK: ^^^^^^^ capability incompatible with interface
//CHECK: ^^^^^^^ 'method2' uses capability 'spvGroupNonUniformArithmetic' that is incompatable with the interface requirement
    {
        useAtomicFloat16();
        useNonUniformArithmetic();
    }

    // do not error here because capabilities are not explicitly tagged
    // on the requirement parent `IFoo2` or requirment method
    func method3()
    {
        useAtomicFloat16();
        useNonUniformArithmetic();
    }
}

[shader("compute")]
entry_point main()
{}
