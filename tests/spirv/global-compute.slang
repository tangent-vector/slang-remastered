//TEST:SIMPLE(filecheck=CHECK): -stage compute -target spirv -entry main

param output : RWStructuredBuffer<float>;
@Compile let vmin : int = min(1,2);

// CHECK: OpEntryPoint

[shader("compute")]
[numthreads(1,1,1)]
entry_point main()
{
    output[0] = float(vmin);
}
