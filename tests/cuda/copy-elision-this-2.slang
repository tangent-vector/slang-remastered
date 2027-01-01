//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUF):

struct Data
{
    var val : int;


    init(val : int)
    {
        this.val = val;
    }
}

struct DataWrapped
{
    var field : Data;
    var element : Data[2];

    init(val : int)
    {
        field.val = val;
        element[0].val = val;
        element[1].val = val;
    }
}

//TEST_INPUT:uniform(data=[1]):name=globalData
param globalData : Data;

//TEST_INPUT: set input = ubuffer(data=[1 2 3 4], stride=4)
param input : RWStructuredBuffer<int>;

//TEST_INPUT: set output = out ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0], stride=4)
param output : RWStructuredBuffer<int>;

// CUDA: addCopyElision{{.*}}Data{{.*}}*{{.*}}data
func addCopyElision(data : Data, val : int) -> int
{
    // ensure we do not introduce a temporary
    // CUDA-NOT: Data{{.*}};
    return data.val + val;
}

// CUDA: nested{{.*}}Data{{.*}}*{{.*}}data
func nested(data : Data, val : int) -> int
{

    return addCopyElision(data, val);
}

// CUDA: addCopyElision{{.*}}FixedArray{{.*}}*{{.*}}data
func addCopyElision(data : int[10], val : int) -> int
{
// ensure we do not introduce a temporary
// CUDA-NOT: {{.*}}FixedArray{{.*}};
    return data[1] + val;
}

// CUDA: nested{{.*}}Array{{.*}}*{{.*}}data
func nested(data : int[10], val : int) -> int
{
    return addCopyElision(data, val);
}

func modify(data : inout int[10])
{
    data[1] = input[0];
}
// CUDA: notDirectlyUsingParam{{.*}}Array{{.*}}*{{.*}}data
func notDirectlyUsingParam(data : int[10], val : int) -> int
{
    var data : int[10] = data;
// ensure we create a temporary for the array
// CUDA: FixedArray{{.*}};
    modify(data);
    return data[1] + val;
}


// CUDA:computeMain
[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{

    // struct
    var data : Data = Data(input[0]);
    var structVal : int = addCopyElision(data, input[1]);

    // struct which is globalParam
    var globalParamStructVal : int = addCopyElision(globalData, input[1]);

    // passing nested struct
    var nestedStructVal : int = nested(data, input[1]);

    // field
    var dataWrapped : DataWrapped = DataWrapped(input[0]);
    var fieldVal : int = addCopyElision(dataWrapped.field, input[1]);

    // element
    var elementVal : int = addCopyElision(dataWrapped.element[0], input[1]);

    // A non-variable
    var nonVariableVal : int = addCopyElision(Data(input[0]), input[1]);

    // array
    var val : int[10];
    val[1] = input[0];
    var arrayVal : int = addCopyElision(val, input[1]);

    // passing nested array
    var nestedArrayVal : int = nested(val, input[1]);

    // not directly using param
    var notDirectlyUsingParamVal : int = notDirectlyUsingParam(val, input[1]);

    output[0] =
        structVal == 3 &&
        globalParamStructVal == 3 &&
        nestedStructVal == 3 &&
        fieldVal == 3 &&
        elementVal == 3 &&
        nonVariableVal == 3 &&
        arrayVal == 3 &&
        nestedArrayVal == 3 &&
        notDirectlyUsingParamVal == 3
        ? 1 : 0;

    // For debugging
    //output[1] = structVal;
    //output[2] = globalParamStructVal;
    //output[3] = nestedStructVal;
    //output[4] = fieldVal;
    //output[5] = elementVal;
    //output[6] = nonVariableVal;
    //output[7] = arrayVal;
    //output[8] = nestedArrayVal;
    //output[9] = notDirectlyUsingParamVal;
}

//BUF: 1