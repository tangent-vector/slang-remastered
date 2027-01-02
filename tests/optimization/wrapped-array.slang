//TEST:SIMPLE(filecheck=CHECK):-target spirv

// CHECK: OpEntryPoint

// Make sure we never load the entire TensorList struct to local registers,
// instead, we should specialize the fetch function to directly load the
// element tensor from gTensors.

// CHECK-NOT: OpLoad %TensorList_std140

struct RWTensor<T, let D : int>
{
    var dims : int[D];
    var buffer : RWStructuredBuffer<T>;
    func getv(index : vector<uint, D>) -> T
    {
        var flat_index : int = 0;
        var stride : int = 1;
        for (var i : int = D - 1; i >= 0; --i)
        {
            flat_index += index[i] * stride;
            stride *= dims[i];
        }
        return buffer[flat_index];
    }
}
struct TensorList<let N : int>
{
    var tensors : RWTensor<float, 2>[N];

    func fetch(tensor_index : int, index : uint2) -> float
    {
        return tensors[tensor_index].getv(index);
    }
}

func sum_indirect<let N : int>(tid : uint2, tensor_list : TensorList<N>, tensor_indices : uint[N]) -> float
{
    var result : float = 0.0;
    for (var i : int = 0; i < N; i++)
    {
        result += tensor_list.fetch(int(tensor_indices[i]), tid);
    }
    return result;
}

param gTensors : TensorList<32>;
param gTensorIndices : uint[32];

param result : float*;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint2)
{
    *result = sum_indirect(tid, gTensors, gTensorIndices);
}
