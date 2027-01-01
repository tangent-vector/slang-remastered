//TEST:SIMPLE(filecheck=PRODUCE):-target spirv -entry computeMain -profile cs_6_2 -line-directive-mode source-map -o tests/diagnostics/module-format-not-finalized/emit-source-map.zip
//PRODUCE: note[E00088]

param outputBuffer : RWStructuredBuffer<int>;

func doThing(a : int) -> int
{
    return a + a - 1;
}

[shader("compute")]
[numthreads(4, 4, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var x : int = int(dispatchThreadID.x);

    outputBuffer[x] = doThing(x);
}
