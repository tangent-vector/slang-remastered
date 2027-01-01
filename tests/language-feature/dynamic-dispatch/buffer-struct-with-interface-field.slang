// RWStructuredBuffer of a struct that contains an interface-typed field.
// This pattern models a material descriptor or scene object where
// the struct has both concrete fields and a dynamically-dispatched
// behavior field.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

[anyValueSize(8)]
interface IMaterial
{
    func evaluate(input : float) -> float;
}

struct Lambertian : IMaterial
{
    var albedo : float;
    func evaluate(input : float) -> float { return albedo * input; }
}

struct Mirror : IMaterial
{
    var reflectance : float;
    func evaluate(input : float) -> float { return reflectance * input * input; }
}

//TEST_INPUT: type_conformance Lambertian:IMaterial = 1
//TEST_INPUT: type_conformance Mirror:IMaterial = 2

struct SceneObject
{
    var weight : float;
    var material : IMaterial;
}

//TEST_INPUT: set objectBuffer = ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0], stride=4)
param objectBuffer : RWStructuredBuffer<SceneObject>;

//TEST_INPUT: ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

func createLambertian(albedo : float) -> Lambertian { var l : Lambertian; l.albedo = albedo; return l; }
func createMirror(reflectance : float) -> Mirror { var m : Mirror; m.reflectance = reflectance; return m; }

func createSceneObject(weight : float, mat : IMaterial) -> SceneObject
{
    var obj : SceneObject;
    obj.weight = weight;
    obj.material = mat;
    return obj;
}

//TEST_INPUT: ubuffer(data=[2 3 4 5], stride=4):name=inputParams
param inputParams : StructuredBuffer<uint>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    objectBuffer[0] = createSceneObject(float(inputParams[0]), createLambertian(float(inputParams[1])));
    objectBuffer[1] = createSceneObject(float(inputParams[2]), createMirror(float(inputParams[3])));

    // Read back and verify both concrete and interface fields
    var loaded0 : SceneObject = objectBuffer[0];
    var loaded1 : SceneObject = objectBuffer[1];

    // weight * material.evaluate(2.0)
    // Lambertian: 2.0 * (3.0 * 2.0) = 2.0 * 6.0 = 12.0
    outputBuffer[0] = loaded0.weight * loaded0.material.evaluate(2.0);

    // Mirror: 4.0 * (5.0 * 2.0 * 2.0) = 4.0 * 20.0 = 80.0
    outputBuffer[1] = loaded1.weight * loaded1.material.evaluate(2.0);

    // Verify the concrete weight field independently
    outputBuffer[2] = loaded0.weight;  // 2.0
    outputBuffer[3] = loaded1.weight;  // 4.0

    // CHECK: 12.0
    // CHECK: 80.0
    // CHECK: 2.0
    // CHECK: 4.0
}
