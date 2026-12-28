//TEST:SIMPLE_EX(diag=CHECK): -lang glsl tests/glsl-intrinsic/atomic/atomicErrorTest3.slang -stage compute -entry computeMain -target spirv -DTARGET_SPIRV
#version 430

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0], stride=4):name=one
layout(offset = 4) uniform atomic_uint one;
/*CHECK:
       ^^^^^^ missing 'binding' modifier
       ^^^^^^ Expecting 'binding' modifier in the layout qualifier here
*/

void computeMain()
{

}
