//TEST:SIMPLE(filecheck=CHECK):-target spirv

Texture2DMS<float> tex;

// CHECK-NOT: OpCapability StorageImageMultisample

[shader("fragment")]
float main() {
    return tex.Load(0.xx, 0);
}