//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):

// CHECK: 5
// CHECK-NEXT: 5
// CHECK-NEXT: 5
// CHECK-NEXT: 1
// CHECK-NEXT: 1
// CHECK-NEXT: 1
// CHECK-NEXT: 1

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

interface IFoo
{
    property value : uint { get; }
}

struct Foo : IFoo
{
    property value : uint
    {
        get { return _value; }
    }

    var _value : uint;
}

func issue1(foo : Foo)
{
    var array : int[10] = int[10](0,1,2,3,4,5,6,7,8,9);
    outputBuffer[0] = array[foo._value]; // ok
    outputBuffer[1] = array[uint(foo.value)]; // ok
    outputBuffer[2] = array[foo.value]; // Used to cause error, 'value' was not resolved before checking that it's an integer
}

func issue2(foo : Foo, arg : uint)
{
    var b1 : bool = foo._value < arg; // ok
    var b2 : bool = uint(foo.value) < arg; // ok
    var b3 : bool = foo.value < arg; // Used to crash the compiler
    var b4 : bool = foo.value > arg; // ok
    if (b1) outputBuffer[3] = 1;
    if (b2) outputBuffer[4] = 1;
    if (b3) outputBuffer[5] = 1;
    if (!b4) outputBuffer[6] = 1;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var foo : Foo;
    foo._value = 5;
    issue1(foo);
    foo._value = 42;
    issue2(foo, 43);
}
