// The compiler should notice that View is already decorated as `Block` or
// `BufferBlock` due to main_view; shadow_views would have an array of View,
// which would count as nesting `Block`s and is not valid SPIR-V.
//TEST:SIMPLE(filecheck=CHECK): -target spirv
struct View {
    var foo : float;
}

param main_view : ParameterBlock<View>;
// The compiler needs to duplicate the View_std140 type for main_view and not
// annotate the original one with `Block`.
//CHECK-NOT: OpDecorate %View_std140 Block
param shadow_views : ParameterBlock<View[3]>;

[shader("fragment")]
entry_point main(result : out float) {
    { result = main_view.foo + shadow_views[0].foo; return; }
}
