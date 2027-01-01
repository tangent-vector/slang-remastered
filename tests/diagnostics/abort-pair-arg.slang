// Regression test for the `pair`-flavor branch of legalizeAbort in
// slang-ir-legalize-types.cpp: a struct containing both ordinary data and a
// resource legalizes into a (ordinary, special) pair, and legalizeAbort must
// forward only the ordinary half without crashing. The forwarded ordinary
// half is itself a struct, so the SPIR-V legalization pass then rejects it
// with the clean E55211 diagnostic instead of emitting an invalidly laid out
// message payload.

//TEST:SIMPLE(diag=CHECK,non-exhaustive):-target spirv -capability abort

struct Mixed
{
    var x : uint;
    var tex : Texture2D;
}

param gMixed : Mixed;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    if (tid.x > 100)
    {
        abort("x=%u", gMixed);
    }
}

//CHECK: E55211
