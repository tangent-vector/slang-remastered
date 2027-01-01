//TEST:SIMPLE(filecheck=CHECK):-target spirv -profile spirv_1_6 -stage compute -entry cs_main

// This calls the core module's [__unsafeForceInlineEarly] vector<T, N> float
// constructor. Since that constructor is imported, lowering queues its definition
// for pre-link cloning. The generic T/N context exercises cloning witness-table
// dependencies while building generic full types and bodies.

func f<T, let N : int>(v : vector<T, N>) -> vector<T, N> where T : __BuiltinFloatingPointType
{
    return vector<T, N>(0.0f);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point cs_main()
{
}

// CHECK: OpEntryPoint
