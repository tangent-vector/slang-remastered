//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

// Test that decls with the same name as the module are allowed.

module MyModule;

struct MyModule
{
    func doThing() -> int
    {
        return 1;
    }
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=output
param output : RWStructuredBuffer<int>;

[shader("compute")]
entry_point computeMain()
{
    var m : MyModule;
    output[0] = m.doThing();
    // CHECK: 1
}
