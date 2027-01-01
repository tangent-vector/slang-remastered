//TEST:SIMPLE(diag=CHECK):-target spirv
struct Data {
    var input : StructuredBuffer<float>[2];
    var output : RWStructuredBuffer<float>;
    var input_tensor_count : uint;
    var index_buffer : StructuredBuffer<uint>;
    var index_count : uint;

    [mutating]
    func fetch(buffer : int, index : int) -> float
    {
        return input[buffer][index];
    }
}

[shader("compute")]
[numthreads(8, 8, 1)]
entry_point compute_main([SystemValue("DispatchThreadID")] tid : uint3, data : ParameterBlock<Data>)
{
    var result : float = 0.0;
    for (var i : int = 0; i < data.index_count; ++i) {
        var buffer : uint = data.index_buffer[i];
        result += data.fetch(buffer, tid.x * 1024 + tid.y);
//CHECK:                    ^ mutating method cannot be called on immutable value
//CHECK:                    ^ mutating method 'fetch' cannot be called on an immutable value
    }
    data.output[tid.x * 1024 + tid.y] = result;
}
