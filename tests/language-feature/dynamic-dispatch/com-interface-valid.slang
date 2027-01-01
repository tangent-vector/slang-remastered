// Valid COM interface patterns: basic declaration, COM-to-COM inheritance,
// and multiple method signatures. These compile without errors, confirming
// that the COM validation rejects only invalid usage.

//TEST:SIMPLE(filecheck=CHECK): -target spirv

[COM("00000000-0000-0000-0000-000000000001")]
interface ICOMBase
{
    func getValue() -> float;
    func setValue(v : float);
}

[COM("00000000-0000-0000-0000-000000000002")]
interface ICOMDerived : ICOMBase
{
    func compute(x : float) -> float;
}

// CHECK: result code = 0

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
}
