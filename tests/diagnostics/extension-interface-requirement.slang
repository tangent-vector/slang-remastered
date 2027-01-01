// extension-interface-requirement.slang

// Test that extension method declarations without bodies are properly diagnosed.
// Extensions cannot declare new interface requirements - they must provide implementations.
// See https://github.com/shader-slang/slang/issues/9198

//TEST:SIMPLE(filecheck=CHECK,exit-code=2):-target spirv

// Simple interface
public interface IROTensor<T, let D : int>
{
    func read_buffer(idx : int) -> T;
}

// Concrete type implementing the interface
public struct ROTensor<T, let D : int> : IROTensor<T, D>
{
    public var _data : StructuredBuffer<T>;
    public var _strides : uint[D];
    public var _offset : uint;

    public func read_buffer(idx : int) -> T
    {
        return _data[idx];
    }
}

// Helper function
func _idx(i0 : int, stride : uint[1], offset : uint) -> int
{
    return i0 * stride[0] + offset;
}

// This concrete extension works fine - it has a function body
public extension<T> ROTensor<T, 1>
{
    public func load(i0 : int) -> T
    {
        var idx : int = _idx(i0, this._strides, this._offset);
        return this.read_buffer(idx);
    }
}

// ERROR: Extension with generic type parameter that declares a method without a body.
// Extensions cannot declare new interface requirements.
public extension<T, TensorType : IROTensor<T, 1>> TensorType
{
    // CHECK: error[E45001]: unresolved external symbol
    public func loadGeneric(i0 : int) -> T;  // Error: function declaration without definition
}

// Test entry point
[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main()
{
    var tensor : ROTensor<float, 1>;
    var value : float = tensor.load(0);
    var value2 : float = tensor.loadGeneric(0);  // Uses the extension method
}
