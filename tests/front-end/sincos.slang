// sincos.slang
//TEST:SIMPLE:

// Just confirming that calls to the `sincos()` built
// in work in the front-end.

func test( m : float4x4, v : float4, a : float ) -> float
{
    var mc : float4x4; var ms : float4x4;
    sincos(m, mc, ms);

    var vc : float4; var vs : float4;
    sincos(v, vc, vs);

    var c : float; var s : float;
    sincos(a, c, s);
	
	return c + s + vc[0] + vs[0] + mc[0][0] + ms[0][0];
}
