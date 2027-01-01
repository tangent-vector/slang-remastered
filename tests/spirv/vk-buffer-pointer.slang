//TEST:SIMPLE(filecheck=CHECK): -target spirv

// CHECK: OpEntryPoint

struct Globals_s
{
      var g_vSomeConstantA : float4;
      var g_vTestFloat4 : float4;
      var g_vSomeConstantB : float4;
}

typealias Globals_p = vk.BufferPointer<Globals_s>;

struct TestPushConstant_t
{
      var m_nBufferDeviceAddress : Globals_p;
}

[vk.push_constant] param g_PushConstants : TestPushConstant_t;

[shader("fragment")]
entry_point MainPs([SystemValue("Target", 0)] result : out float4)
{
      var vTest : float4 = float4(1.0,0.0,0.0,0.0);
      g_PushConstants.m_nBufferDeviceAddress.Get().g_vTestFloat4 = vTest;
      { result = vTest; return; }
}