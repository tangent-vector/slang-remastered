//TEST:SIMPLE(filecheck=CHECK): -target spirv
// CHECK: OpEntryPoint

module test;

public enum MaterialID : uint { invalid = 0xffffffff }

public struct Material : IDifferentiable
{
    var x : float;
}

public struct Hit
{
    var material : MaterialID;
}

public struct Scene
{
    var materials : StructuredBuffer<Material>;
    var grads : RWStructuredBuffer<Material>;

    [Differentiable]
    func load(id : MaterialID) -> Material { return materials[uint(id)]; }

    func accumulate(id : MaterialID, d : Material) { grads[uint(id)].x += d.x; }

    [Differentiable] [BackwardDerivative(_get_material_bwd)]
    public func get_material(id : MaterialID) -> Material { return load(id); }

    public func _get_material_bwd(id : MaterialID, d : Material) { accumulate(id, d); }

    [Differentiable]
    public func get_material(hit : Hit) -> Material { return get_material(hit.material); }
}

[Differentiable]
func trace(scene : Scene, hit : Hit) -> float
{
    var m : Material = scene.get_material(hit);
    return m.x;
}


[shader("compute")]
entry_point main(
    @Uniform scene : Scene,
    @Uniform input : StructuredBuffer<uint>,
    @Uniform output : RWStructuredBuffer<float>,
    @Uniform grads : RWStructuredBuffer<float>
)
{
    var hit : Hit;
    hit.material = MaterialID(input[0]);
    output[0] = trace(scene, hit);
    bwd_diff(trace)(scene, hit, grads[0]);
}