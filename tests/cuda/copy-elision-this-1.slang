//TEST:SIMPLE(filecheck=PTX): -stage compute -entry computeMain -target spirv

struct Data {
    var input : StructuredBuffer<float>[2];
    var output : RWStructuredBuffer<float>;
    var input_tensor_count : uint;
    var index_buffer : StructuredBuffer<uint>;
    var index_count : uint;

    // CUDA: __device__ float Data_fetch{{.*}}(int {{.*}}, int {{.*}})
    // CUDA-NEXT: {
    // CUDA-NEXT: globalParams{{.*}}->data{{.*}}->input{{.*}}[{{.*}}]
    func fetch(buffer : int, index : int) -> float
    {
        return input[buffer][index];
    }
}

param data : ParameterBlock<Data>;

// PTX: computeMain

[shader("compute")]
[numthreads(8, 8, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    var result : float = 0.0;
    for (var i : int = 0; uint(i) < data.index_count; ++i) {
        var buffer : uint = data.index_buffer[i];
        result += data.fetch(int(buffer), int(tid.x * 1024 + tid.y));
    }
    data.output[tid.x * 1024 + tid.y] = result;
}
