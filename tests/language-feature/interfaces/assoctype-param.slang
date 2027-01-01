//TEST:INTERPRET(filecheck=CHECK):

public interface IDataTrait {
    public associatedtype InputType;
    public static @Compile let kElementCount : int32_t;
}

public struct DataTrait0 : IDataTrait {
    public typealias InputType = float;
    public static @Compile let kElementCount : int32_t = 2;
}

public interface IGenericInterface<Ti : IFloat> {
    public func eval<Di : IDataTrait>(interface_input : Di.InputType) -> Array<Di.InputType, Di.kElementCount>;
}

public struct GenericImpl<T : IFloat> : IGenericInterface<T>
{
    public func eval<Dx : IDataTrait>(
        impl_input : Dx.InputType) -> Array<Dx.InputType, Dx.kElementCount>
    {
        return makeArrayFromElement<Dx.InputType, Dx.kElementCount>(impl_input);
    }
}

func main()
{
    var f : GenericImpl<float>;
    let rs = f.eval<DataTrait0>(1.0);
    printf("result is %f\n", rs[0]);
    // CHECK: result is 1.0
}
