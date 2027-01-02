//TEST:SIMPLE(diag=diag): -target spirv

// Test that generic value parameters with float types are properly rejected

struct ColorDefiner<let TMult : float>
//diag:                 ^^^^^ generic value parameter type 'float' is not supported; only integer and enum types are allowed
{
    var color : float4 = float4(0.3, 0.7, 0.55, 1.0);

    func get_color() -> float4 { return color * TMult; }
}

struct DoubleDefiner<let TMult : double>
//diag:                  ^^^^^ generic value parameter type 'double' is not supported; only integer and enum types are allowed
{
    var color : float4 = float4(0.3, 0.7, 0.55, 1.0);

    func get_color() -> float4 { return color * float(TMult); }
}

// Integer types should work fine (no error expected)
struct IntDefiner<let TMult : int>
{
    var color : float4 = float4(0.3, 0.7, 0.55, 1.0);

    func get_color() -> float4 { return color * float(TMult); }
}

// Enum types should work fine (no error expected)
enum Color { Red = 1, Green = 2, Blue = 3 }

struct EnumDefiner<let TMult : Color>
{
    var color : float4 = float4(0.3, 0.7, 0.55, 1.0);

    func get_color() -> float4 { return color * int(TMult); }
}

func computeMain()
{
}
