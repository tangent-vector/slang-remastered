//TEST:COMPILE(id=compile): tests/modules/type-traits-module.slang -o tests/modules/type-traits-module.slang-module

import type_traits_module;

param outputBuffer : RWStructuredBuffer<int>;

[numthreads(32, 1, 1)]
[shader("compute")]
entry_point computeMain()
{
    var arr : int[TypeTrait<half,5, 4, 3>.Uint4AlignedK] = int[TypeTrait<half,5, 4, 3>.Uint4AlignedK]();

    // CHECK: 8
    outputBuffer[0] = arr.getCount();
    for (var i : int = 0; i < arr.getCount(); i++)
    {
        outputBuffer[i + 1] = arr[i];
    }
}
