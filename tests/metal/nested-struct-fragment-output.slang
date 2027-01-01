//TEST:SIMPLE(filecheck=WGSLSPIRV): -target spirv -stage fragment -entry fragmentMain

//METAL-DAG: color(0)
//METAL-DAG: color(1)
//METAL-DAG: color(2)
//METAL-DAG: color(3)
//METAL-DAG: color(4)
//METAL-DAG: color(5)
//METAL-DAG: color(6)
//METAL-NOT: color(7)

//WGSL-DAG:@location(0) [[VAR0:[A-Za-z_0-9]+]]
//WGSL-DAG:@location(1) [[VAR1:[A-Za-z_0-9]+]]
//WGSL-DAG:@location(2) [[VAR2:[A-Za-z_0-9]+]]
//WGSL-DAG:@location(3) [[VAR3:[A-Za-z_0-9]+]]
//WGSL-DAG:@location(4) [[VAR4:[A-Za-z_0-9]+]]
//WGSL-DAG:@location(5) [[VAR5:[A-Za-z_0-9]+]]
//WGSL-DAG:@location(6) [[VAR6:[A-Za-z_0-9]+]]
//WGSL-NOT:@location(7)

//WGSLSPIRV: %fragmentMain = OpFunction %void None

param outputBuffer : RWStructuredBuffer<float>;

struct BottomFragment1
{
    var p1 : float;
}
struct BottomFragment2
{
    var p1 : float;
}

struct MiddleFragment1
{
    var p1 : float;
    var p2 : BottomFragment1;
    var p3 : BottomFragment2;
}
struct TopFragment
{
    var p1 : float;
    var p2 : MiddleFragment1;
    var p3 : MiddleFragment1;
}

struct FragmentStageInput
{
	var coarseVertex : float4;
}

struct FragmentStageOutput
{
	[SystemValue("Target")] var fragment : TopFragment;
}

//WGSL: fn fragmentMain{{.*}}-> [[ReturnType:FragmentStageOutput[_0-9]+]]
[shader("fragment")]
entry_point fragmentMain(input : FragmentStageInput, result : out FragmentStageOutput)
{
    var output : FragmentStageOutput;
    output.fragment.p1 = 1;

    output.fragment.p2.p1 = 3;
    output.fragment.p2.p2.p1 = 4;
    output.fragment.p2.p3.p1 = 5;

    output.fragment.p3.p1 = 8;
    output.fragment.p3.p2.p1 = 9;
    output.fragment.p3.p3.p1 = 10;

    // METAL-DAG: ={{.*}}.p1

    // METAL-DAG: ={{.*}}.p2{{.*}}.p1
    // METAL-DAG: ={{.*}}.p2{{.*}}.p2{{.*}}.p1
    // METAL-DAG: ={{.*}}.p2{{.*}}.p3{{.*}}.p1

    // METAL-DAG: ={{.*}}.p3{{.*}}.p1
    // METAL-DAG: ={{.*}}.p3{{.*}}.p2{{.*}}.p1
    // METAL-DAG: ={{.*}}.p3{{.*}}.p3{{.*}}.p1

    // WGSL: var [[ReturnVar:[A-Za-z_0-9]+]] : [[ReturnType]]
    // WGSL-DAG: [[ReturnVar]].[[VAR0]]{{.*}} = {{.*}};
    // WGSL-DAG: [[ReturnVar]].[[VAR1]]{{.*}} = {{.*}};
    // WGSL-DAG: [[ReturnVar]].[[VAR2]]{{.*}} = {{.*}};
    // WGSL-DAG: [[ReturnVar]].[[VAR3]]{{.*}} = {{.*}};
    // WGSL-DAG: [[ReturnVar]].[[VAR4]]{{.*}} = {{.*}};
    // WGSL-DAG: [[ReturnVar]].[[VAR5]]{{.*}} = {{.*}};
    // WGSL-DAG: [[ReturnVar]].[[VAR6]]{{.*}} = {{.*}};

    outputBuffer[0] = 1;
    { result = output; return; }
}
