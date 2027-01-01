// Test for a bad capability requirement: bad capability name triggers an error
// regardless of restrictive/non-restrictive/ignore mode and whether it's compiled out

//TEST:SIMPLE(diag=CHECK):-stage compute -entry main -target spirv -profile sm_5_0 -restrictive-capability-check
//TEST:SIMPLE(diag=CHECK):-stage compute -entry main -target spirv -profile sm_5_0
//TEST:SIMPLE(diag=CHECK):-stage compute -entry main -target spirv -profile sm_5_0 -ignore-capabilities

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    if (false)
    {
        __requireCapability(ThisIsANonExistingCapability);
//CHECK:                    ^^^^^^^^^^^^^^^^^^^^^^^^^^^^ unknown capability
//CHECK:                    ^^^^^^^^^^^^^^^^^^^^^^^^^^^^ unknown capability name 'ThisIsANonExistingCapability'.
    }
}
