//TEST:SIMPLE(diag=CHECK):-target spirv

// A ConstantBuffer<A> vs ConstantBuffer<B> argument mismatch must produce a
// LOCATED E30019 (caret + "expected/got" detail), like the plain-struct and
// StructuredBuffer cases below. Regression for issue #12911.
//
// The ConstantBuffer message reports the dereferenced element type ('B'), not
// the full 'ConstantBuffer<B>', because the buffer is implicitly dereferenced
// before the failing coercion.

struct A { var field : float; }
struct B { var field : int; }

func directConsumer(a : A) {}
func directCaller(b : B)
{
    directConsumer(b);
//CHECK:           ^ type mismatch in expression
//CHECK:           ^ expected an expression of type 'A', got 'B'
}

func constantConsumer(abuf : ConstantBuffer<A>) {}
func constantCaller(bbuf : ConstantBuffer<B>)
{
    constantConsumer(bbuf);
//CHECK:             ^^^^ type mismatch in expression
//CHECK:             ^^^^ expected an expression of type 'ConstantBuffer<A, DefaultDataLayout>', got 'B'
}

func structuredConsumer(abuf : StructuredBuffer<A>) {}
func structuredCaller(bbuf : StructuredBuffer<B>)
{
    structuredConsumer(bbuf);
//CHECK:               ^^^^ type mismatch in expression
//CHECK:               ^^^^ expected an expression of type 'StructuredBuffer<A, DefaultDataLayout>', got 'StructuredBuffer<B, DefaultDataLayout>'
}
