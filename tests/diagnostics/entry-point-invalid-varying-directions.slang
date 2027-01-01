// Test that invalid varying types are caught in `out` and `inout` parameters, with correct
// direction labelling in the diagnostic text.
// An `inout` parameter is both a stage input and a stage output, so it must
// not be labelled as only "output".

//TEST:SIMPLE(diag=OUT,non-exhaustive):-target spirv -entry outParam -stage fragment
//TEST:SIMPLE(diag=INOUT,non-exhaustive):-target spirv -entry inoutParam -stage fragment
//TEST:SIMPLE(diag=IN_OUT,non-exhaustive):-target spirv -entry inAndOutParam -stage fragment

[shader("fragment")]
entry_point outParam([SystemValue("Target", 0)] dp : out DifferentialPair<float>)
//OUT: used as output
{
}

[shader("fragment")]
entry_point inoutParam([SystemValue("Target", 0)] dp : inout DifferentialPair<float>)
//INOUT: used as input/output
{
}

// The two-keyword spelling `in out` declares the same passing mode as `inout`.
[shader("fragment")]
entry_point inAndOutParam([SystemValue("Target", 0)] dp : inout DifferentialPair<float>)
//IN_OUT: used as input/output
{
}
