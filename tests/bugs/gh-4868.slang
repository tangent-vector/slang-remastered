//TEST:SIMPLE(filecheck=CHECK):-target spirv -stage compute -entry computeMain

param buf : RWStructuredBuffer<uint32_t>;

// CHECK: E41034
// CHECK: left shift on narrow integer type 'uint8_t'
func set_byte32(i : uint32_t, n : uint32_t, byte : uint8_t) -> uint32_t
{
    return (i & ~(0xFF << (n * 8))) | (byte << (n * 8));
}

// CHECK: E41034
// CHECK: left shift on narrow integer type 'uint16_t'
func f_u16_warn(x : uint16_t, n : uint32_t) -> uint32_t { return x << n; }

// CHECK: E41034
// CHECK: left shift on narrow integer type 'vector<uint8_t,4>'
func f_u8x4_warn(x : vector<uint8_t, 4>, n : uint32_t) -> vector<uint8_t, 4> { return x << n; }

// The following should NOT produce E41034:
//   - uint8_t << uint8_t:                        same-width operands; result staying narrow is expected
//   - uint8_t << 4:                              literal shift; overflow handled separately by E41030
//   - uint8_t >> uint32_t:                       right shifts are not diagnosed by E41034
//   - vector<uint8_t,4> << uint8_t:              RHS not wider than element type
//   - vector<uint8_t,4> << vector<uint8_t,4>:    same element width on both sides
//   - matrix<uint8_t,2,2> << uint8_t:            RHS not wider than element type
//   - matrix<uint8_t,2,2> << matrix<uint8_t,2,2>: same element width on both sides
// CHECK-NOT: E41034
func f_same_width(x : uint8_t, n : uint8_t) -> uint8_t { return x << n; }
func f_literal(x : uint8_t) -> uint8_t { return x << 4; }
func f_rsh(x : uint8_t, n : uint32_t) -> uint8_t { return x >> n; }
func f_u8x4_same_width(x : vector<uint8_t, 4>, n : uint8_t) -> vector<uint8_t, 4> { return x << n; }
func f_u8x4_vec_rhs(x : vector<uint8_t, 4>, n : vector<uint8_t, 4>) -> vector<uint8_t, 4> { return x << n; }
func f_u8x2x2_same_width(x : matrix<uint8_t, 2, 2>, n : uint8_t) -> matrix<uint8_t, 2, 2> { return x << n; }
func f_u8x2x2_mat_rhs(x : matrix<uint8_t, 2, 2>, n : matrix<uint8_t, 2, 2>) -> matrix<uint8_t, 2, 2> { return x << n; }

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    buf[0] = set_byte32(buf[0], 1, uint8_t(123));
    buf[0] += f_u16_warn(uint16_t(buf[0]), 1);
}
