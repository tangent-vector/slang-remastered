// Regression test for #13273: an array index read before a store to the index
// variable must not be re-evaluated after that store in textual targets.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

// We also check the generated source, because a wrong fold of `pop`, `popTwoUses`,
// `popBelow`, `popField` or `loopPop` does not change the results of the CPU and CUDA runtime
// tests above, so only the source checks would catch it there.
// TODO: Remove `no-downstream-validation` when FXC accepts the output. FXC: error X3508: 'pop_0': output parameter 's_1' not completely initialized

//TEST_INPUT:ubuffer(data=[16 83 0 0 0 0 0 0 0 0], stride=4):out,name=buf
param buf : RWStructuredBuffer<uint>;

struct Stack
{
    var a : uint[8];
    var top : int;
}

// Each function reads or writes an element indexed by `s.top` and also changes `s.top`. A
// wrong fold emits the index expression after that change, so it uses the wrong element.

// The element load is deferred past the store to `s.top`, and the index reaches it through
// an always-folded `getElementPtr`.
// SRC-LABEL: pop_0(
// SRC: [[POP_IDX:_S[0-9]+]] {{.*}}= {{.*}}top_0;
// SRC: top_0 = {{.*}}top_0 -
// SRC: a_0{{\[}}[[POP_IDX]]{{\]}} /
func pop(s : inout Stack) -> uint
{
    var f : uint = s.a[s.top];
    s.top -= 1;
    return f / 16u;
}

// The same shape with two uses of the deferred load.
// SRC-LABEL: popTwoUses_0(
// SRC: [[TWO_IDX:_S[0-9]+]] {{.*}}= {{.*}}top_0;
// SRC: top_0 = {{.*}}top_0 -
// SRC: handle_0{{.*}} = {{.*}}a_0{{\[}}[[TWO_IDX]]{{\]}} /
func popTwoUses(s : inout Stack, handle : out uint, depth : out uint)
{
    var f : uint = s.a[s.top];
    s.top -= 1;
    handle = f / 16u;
    depth = f & 15u;
}

func bump(s : inout Stack) -> uint
{
    s.top += 1;
    return 7;
}

// No load is deferred: the element address is emitted in the store, after the call that
// changes `s.top`. Slang evaluates the destination `s.a[s.top]` before the right-hand side.
// SRC-LABEL: push_0(
// SRC: [[PUSH_IDX:_S[0-9]+]] {{.*}}= {{.*}}top_0;
// SRC: bump_0(
// SRC: a_0{{\[}}[[PUSH_IDX]]{{\]}} =
func push(s : inout Stack)
{
    s.a[s.top] = bump(s);
}

// The index goes through a `sub`, which is folded only after passing the same check.
// SRC-LABEL: popBelow_0(
// SRC: [[BELOW_IDX:_S[0-9]+]] {{.*}}= {{.*}}top_0 -
// SRC: top_0 = {{.*}}top_0 -
// SRC: a_0{{\[}}[[BELOW_IDX]]{{\]}};
func popBelow(s : inout Stack) -> uint
{
    var f : uint = s.a[s.top - 1];
    s.top -= 1;
    return f;
}

struct Entry
{
    var node : uint;
    var pad : uint;
}

struct EntryStack
{
    var e : Entry[4];
    var top : int;
}

// The index reaches the load through two always-folded instructions, a `getElementPtr` and a
// `FieldAddress`.
// SRC-LABEL: popField_0(
// SRC: [[FIELD_IDX:_S[0-9]+]] {{.*}}= {{.*}}top_{{[0-9]+}};
// SRC: top_{{[0-9]+}} = {{.*}}top_{{[0-9]+}} -
// SRC: e_0{{\[}}[[FIELD_IDX]]{{\]}}{{.*}}node_0
func popField(s : inout EntryStack) -> uint
{
    var f : uint = s.e[s.top].node;
    s.top -= 1;
    return f;
}

// The load is used by the loop exit condition as well as after the loop.
// SRC-LABEL: loopPop_0(
// SRC: [[LOOP_IDX:_S[0-9]+]] {{.*}}= {{.*}}top_0;
// SRC: top_0 = {{.*}}top_0 -
// SRC: a_0{{\[}}[[LOOP_IDX]]{{\]}}{{.*}} < {{.*}}20
func loopPop(s : inout Stack) -> uint
{
    var f : uint;
    for (;;)
    {
        f = s.a[s.top];
        s.top -= 1;
        if (f < 20u)
            break;
    }
    return f;
}

func makeStack(top : int) -> Stack
{
    var s : Stack;
    s.a[0] = buf[0];
    s.a[1] = buf[1];
    s.top = top;
    return s;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var s0 : Stack = makeStack(1);
    buf[2] = pop(s0);

    var s1 : Stack = makeStack(1);
    var handle : uint; var depth : uint;
    popTwoUses(s1, handle, depth);
    buf[3] = handle;
    buf[4] = depth;

    var s2 : Stack = makeStack(0);
    push(s2);
    buf[5] = s2.a[0];
    buf[6] = s2.a[1];

    var s3 : Stack = makeStack(2);
    buf[7] = popBelow(s3);

    var es : EntryStack;
    es.e[0].node = buf[0];
    es.e[1].node = buf[1];
    es.top = 1;
    buf[8] = popField(es);

    var s4 : Stack = makeStack(1);
    buf[9] = loopPop(s4);
}

// buf[2]: pop gives 83 / 16; a wrong fold gives 16 / 16 = 1.
// buf[3], buf[4]: popTwoUses gives 83 / 16 and 83 & 15.
// buf[5], buf[6]: push writes 7 to a[0]; a wrong fold writes it to a[1].
// buf[7]: popBelow gives a[1]; a wrong fold gives a[0].
// buf[8]: popField gives e[1].node; a wrong fold gives e[0].node.
// buf[9]: loopPop gives a[0] on the second iteration; a wrong fold exits the first with a[1].
// CHECK: 16
// CHECK-NEXT: 83
// CHECK-NEXT: 5
// CHECK-NEXT: 5
// CHECK-NEXT: 3
// CHECK-NEXT: 7
// CHECK-NEXT: 83
// CHECK-NEXT: 83
// CHECK-NEXT: 83
// CHECK-NEXT: 16
