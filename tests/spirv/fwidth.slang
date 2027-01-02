//TEST:SIMPLE(filecheck=CHECK): -stage fragment -target spirv -entry main

param output : RWStructuredBuffer<float>;

[shader("fragment")]
entry_point main()
{
    {
        // CHECK: OpFwidth
        var w : float = 1.0;
        var b : float = fwidth(w);
        output[0] = b;

        // CHECK: OpDPdx
        var b1 : float = ddx(w);
        output[1] = b1;
        // CHECK: OpDPdy
        var b2 : float = ddy(w);
        output[2] = b2;

        // CHECK: OpFwidthCoarse
        var b3 : float = fwidth_coarse(w);
        output[3] = b3;

        // CHECK: OpDPdxCoarse
        var b4 : float = ddx_coarse(w);
        output[4] = b4;

        // CHECK: OpDPdyCoarse
        var b5 : float = ddy_coarse(w);
        output[5] = b5;

        // CHECK: OpFwidthFine
        var b6 : float = fwidth_fine(w);
        output[6] = b6;

        // CHECK: OpDPdxFine
        var b7 : float = ddx_fine(w);
        output[7] = b7;

        // CHECK: OpDPdyFine
        var b8 : float = ddy_fine(w);
        output[8] = b8;
    }

    {
        // CHECK: OpFwidth
        var w : float3 = float3(1.0);
        var b : float3 = fwidth(w);
        output[9] = b.x;

        // CHECK: OpDPdx
        var b1 : float3 = ddx(w);
        output[10] = b1.x;
        // CHECK: OpDPdy
        var b2 : float3 = ddy(w);
        output[11] = b2.x;

        // CHECK: OpFwidthCoarse
        var b3 : float3 = fwidth_coarse(w);
        output[12] = b3.x;

        // CHECK: OpDPdxCoarse
        var b4 : float3 = ddx_coarse(w);
        output[13] = b4.x;

        // CHECK: OpDPdyCoarse
        var b5 : float3 = ddy_coarse(w);
        output[14] = b5.x;

        // CHECK: OpFwidthFine
        var b6 : float3 = fwidth_fine(w);
        output[15] = b6.x;

        // CHECK: OpDPdxFine
        var b7 : float3 = ddx_fine(w);
        output[16] = b7.x;

        // CHECK: OpDPdyFine
        var b8 : float3 = ddy_fine(w);
        output[17] = b8.x;
    }
}
