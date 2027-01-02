// parameter-groups.slang

//
// A parameter group holds one value, its element, which a program reads. The core
// module declares two generic structs for parameter groups, `ConstantBuffer` and
// `ParameterBlock`, and the IR has a type of its own for each. This test lowers the two
// types, the terms that name a part of the element of a parameter group, the terms that
// use the whole element, and a parameter group that is an argument of a call.
//

struct Settings
{
    var scale : Float;
    var offsets : Int[4];
}

//
// A parameter group is a value like any other, so a struct can hold one in a field.
//

struct Scene
{
    var settings : ConstantBuffer<Settings>;
    var count : ConstantBuffer<Int>;
    var output : RWStructuredBuffer<Float>;
}

//
// The IR type of a constant buffer states the element type and the layout of the
// element, which is the default layout. The IR type of a parameter block states the
// element type alone.
//

param settings : ConstantBuffer<Settings>;
param scene : ParameterBlock<Scene>;
param table : ParameterBlock<StructuredBuffer<Int>>;

//
// The IR uses the value of a parameter group as the address of its element. A member
// term whose base is a parameter group names a field of the element, whose address the
// IR computes from the parameter group with `get_field_addr`, and a subscript term
// whose base is a parameter group applies to the element of the group.
//

func getScale() -> Float
{
    return settings.scale;
}

func getOffset(index: Int) -> Int
{
    return settings.offsets[index] + table[index];
}

//
// A parameter group stands where a value of the type of its element is expected, and
// the IR then loads the element from the parameter group. For a field that holds a
// parameter group, the IR first loads the field from the element that holds it, and
// then loads the element of the field.
//

func getSettings() -> Settings
{
    return settings;
}

func getCount() -> Int
{
    return scene.count;
}

func writeScaled(index: Int)
{
    scene.output[index] = scene.settings.scale * Float(scene.count + 1);
}

//
// An argument that is a parameter group is passed as the parameter group itself to a
// parameter whose declared type is a parameter group type, and as its element to a
// parameter whose declared type is a generic parameter.
//

func getScaleOf(group: ConstantBuffer<Settings>) -> Float
{
    return group.scale;
}

func identity<T>(value: T) -> T
{
    return value;
}

func passGroups() -> Float
{
    return getScaleOf(settings) + identity(settings).scale;
}
