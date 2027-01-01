// Regression test for https://github.com/shader-slang/slang/issues/8135.
// Using an associated type from an inherited generic interface in a child
// interface method signature previously crashed in hoistable IR placement.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type
//TEST:SIMPLE(filecheck=SPV): -target spirv-asm -stage compute -entry computeMain

// SPV: OpEntryPoint GLCompute

public interface IStorage<T>
{
    public associatedtype Address;
}

public interface IParameterStorage<T> : IStorage<T>
{
    public func add(address : Address, value : T);
    public func getAddress(value : T) -> Address;
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

struct DenseStorage : IParameterStorage<int>
{
    typealias Address = uint;

    func add(address : uint, value : int)
    {
        outputBuffer[address] = value;
    }

    func getAddress(value : int) -> uint
    {
        return uint(value - 7);
    }
}

func testStorage<T, S : IParameterStorage<T>>(storage : S, value : T)
{
    var address : S.Address = storage.getAddress(value);
    storage.add(address, value);
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var storage : DenseStorage;
    // CHECK: 7
    // CHECK-NEXT: 8
    // CHECK-NEXT: 9
    // CHECK-NEXT: 10
    testStorage(storage, int(dispatchThreadID.x) + 7);
}
