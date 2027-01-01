//TEST:SIMPLE(filecheck=CHECK): -target spirv

// CHECK: OpEntryPoint

struct SomeStruct<Real : __BuiltinFloatingPointType> {
    var color : vector<Real, 3>;
    init() {
        var _color : vector<float, 3> = vector<float, 3>(0);
        color = _color; // error 30019: expected an expression of type 'vector<Real,3>', got 'vector<float,3>'
        color = vector<Real, 3>(_color); // also does not work
    }
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain() {
    var s : SomeStruct<float>;
}