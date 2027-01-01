//TEST:COMPARE_COMPUTE(targets=all):-output-using-type -g0

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer

param outputBuffer : RWStructuredBuffer<float>;

struct PathState
{
    var depth : uint;
    var terminated : bool;

    func isHit() -> bool { return !terminated; }
    func isTerminated() -> bool { return terminated; }
}

struct PathResult : IDifferentiable
{
    var thp : float;
    var L : float;
}
struct VisibilityQuery
{
    func test() -> bool;
}

struct ClosestHitQuery
{
    func test() -> bool;
}
func generatePath(pathID : uint, path : out PathState)
{
    path.terminated = false;
    path.depth = 0;
}

[BackwardDifferentiable]
func lightEval(depth : uint) -> float
{
    if (depth == 1)
    {
        return 5.0f;
    }
    else
    {
        return 0.0f;
    }
}

struct MaterialParam : IDifferentiable
{
    var roughness : float;
}

[BackwardDifferentiable]
func getParam(id : uint) -> MaterialParam
{
    var p : MaterialParam;
    p.roughness = 0.5f;
    return p;
}

[ForwardDerivativeOf(getParam)]
func d_getParam(id : uint) -> DifferentialPair<MaterialParam>
{
    var p : MaterialParam;
    p.roughness = 0.5f;
    var d : MaterialParam.Differential;
    d.roughness = 1.0f;
    return diffPair(p, d);
}

[BackwardDerivativeOf(getParam)]
func d_getParam(id : uint, diff : MaterialParam.Differential)
{
    outputBuffer[id] += diff.roughness;
}

//CHK-DAG: note: checkpointing context of 8 bytes associated with function: 'updatePathThroughput'
//CHK-DAG: note: 8 bytes (PathResult_0) used to checkpoint the following item:
[BackwardDifferentiable]
func updatePathThroughput(path : inout PathResult, weight : float)
{
    path.thp *= weight;
}

struct BSDFSample : IDifferentiable
{
    var val : float;
}

[BackwardDifferentiable]
func bsdfGGXSample(bsdfParams : MaterialParam, result : out BSDFSample) -> bool
{
    result.val = bsdfParams.roughness;
    return true;
}

[BackwardDifferentiable]
func generateScatterRay(bsdfParams : MaterialParam, path : inout PathState, pathRes : inout PathResult) -> bool
{
    var bsdfParams : MaterialParam = bsdfParams;
    var result : BSDFSample;
    var valid : bool = bsdfGGXSample(bsdfParams, result);
    return generateScatterRay(result, bsdfParams, path, pathRes, valid);
}

/** Generates a new scatter ray using BSDF importance sampling.
    \param[in] sd Shading data.
    \param[in] mi Material instance at the shading point.
    \param[in,out] path The path state.
    \return True if a ray was generated, false otherwise.
*/
[BackwardDifferentiable]
func generateScatterRay(bs : BSDFSample, bsdfParams : MaterialParam, path : inout PathState, pathRes : inout PathResult, valid : bool) -> bool
{
    var bsdfParams : MaterialParam = bsdfParams; var valid : bool = valid;
    if (valid) valid = generateScatterRay(bs, bsdfParams, path, pathRes);
    return valid;
}

/** Generates a new scatter ray given a valid BSDF sample.
    \param[in] bs BSDF sample (assumed to be valid).
    \param[in] sd Shading data.
    \param[in] mi Material instance at the shading point.
    \param[in,out] path The path state.
    \return True if a ray was generated, false otherwise.
*/

//CHK-DAG: note: checkpointing context of 16 bytes associated with function: 'generateScatterRay'
[BackwardDifferentiable]
func generateScatterRay(bs : BSDFSample, bsdfParams : MaterialParam, path : inout PathState, pathRes : inout PathResult) -> bool
{
    //CHK-DAG: note: 8 bytes (s_bwd_prop_updatePathThroughput_Intermediates_0) used to checkpoint the following item:
    //CHK-DAG: note: 8 bytes (PathResult_0) used to checkpoint the following item:
    updatePathThroughput(pathRes, bs.val);
    return true;
}

[BackwardDifferentiable]
func handleHit(path : inout PathState, rs : inout PathResult, vq : inout VisibilityQuery)
{
    var param = getParam(0);

    var lastVertex : bool = param.roughness > 0.8;
    if (lastVertex)
    {
        path.terminated = true;
        return;
    }

    generateScatterRay(param, path, rs);

    rs.L = rs.thp * lightEval(path.depth);

    // Decide on next hit
    if (path.depth < 1)
        path.terminated = false;
    else
        path.terminated = true;
}

[BackwardDifferentiable]
func bsdfEval(mparam : MaterialParam) -> float
{
    return mparam.roughness;
}

[BackwardDifferentiable]
func nextHit(path : inout PathState, rs : inout PathResult, cq : inout ClosestHitQuery)
{
    path.depth = path.depth + 1;
}

[BackwardDifferentiable]
func handleMiss(path : inout PathState, rs : inout PathResult)
{
    rs.L = 0.0f;
    path.terminated = true;
}

[BackwardDifferentiable]
func tracePath(pathID : uint, path : out PathState, pathRes : inout PathResult) -> bool
{
    generatePath(pathID, path);

    var thp : float = pathRes.thp;
    var L : float = pathRes.L;

    for (var i : int = 0; i < 3; ++i)
    {
        if (path.isHit())
        {
            var vq : VisibilityQuery;
            handleHit(path, pathRes, vq);

            if (path.isTerminated()) break;

            var chq : ClosestHitQuery;
            nextHit(path, pathRes, chq);
        }
        else
        {
            handleMiss(path, pathRes);
        }
    }

    return true;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var pathRes : PathResult;
        pathRes.L = 1.0f;
        pathRes.thp = 1.0f;

        var pathResD : PathResult.Differential;
        pathResD.L = 1.0f;
        pathResD.thp = 0.0f;

        var dpx = diffPair(pathRes, pathResD);
        __bwd_diff(tracePath)(1, dpx); // Expect: 5.0 in outputBuffer[3]
    }
}

//CHK-NOT: note