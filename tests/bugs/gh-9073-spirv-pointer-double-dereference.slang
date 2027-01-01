//TEST:SIMPLE(filecheck=POSITIVE): -entry main -stage closesthit -target spirv

// This is a minimal repro for issue 9073

struct Payload
{
    var volumeStackIndex : uint;
    var volumeStack : int[2];

    func GetVolume() -> int
    {
        // This function exercises the following transformation in
        // transformParamsToConstRef():
        //
        // IRGetElement(
        //   IRFieldExtract(...),
        //   IRFieldExtract(...))
        //
        //      =>
        //
        // IRGetElementPtr(
        //   IRFieldAddress(...),
        //   IRLoad(IRFieldAddress(...)))
        //
        // That is, that IRLoad() is correctly injected to
        // IRGetElementPtr() index when IRFieldExtract() is
        // transformed to IRFieldAddress()

        return volumeStack[volumeStackIndex];
    }

    func GetVolume2() -> int
    {
        // This function exercises the following transformation in
        // transformParamsToConstRef():
        //
        // IRGetElement(
        //   IRFieldExtract(...),
        //   IRGetElement(...))
        //
        //      =>
        //
        // IRGetElementPtr(
        //   IRFieldAddress(...),
        //   IRLoad(IRGetElementPtr(...)))
        //
        // That is, that IRLoad() is correctly injected to
        // IRGetElementPtr() index when IRGetElement() is
        // transformed to IRGetElementPtr()

        return volumeStack[volumeStack[volumeStackIndex]];
    }
}

param outputBuffer : RWStructuredBuffer<int>;

[shader("closesthit")]
entry_point main(payload : inout Payload)
{
// POSITIVE-NOT: {{(error|warning).*}}:
// POSITIVE-NOT: {{(error|warning).*}}:

    outputBuffer[0] = payload.GetVolume();

    outputBuffer[1] = payload.GetVolume2();
}
