//TEST:SIMPLE: -no-codegen
//TEST:SIMPLE(filecheck=CHECK): -no-codegen -dump-ir

// A setter's value parameter and a subscript's index parameters are input-only, but they can use
// either the ordinary `In` mode or the immutable-borrow `BorrowIn` mode. Subscript parameters also
// retain the ordinary callable support for default arguments.

struct Storage
{
    var value : int;

    property item : int
    {
        get
        {
            return value;
        }
        set(replacement : borrow int)
        {
            value = replacement;
        }
    }

    subscript(offset : borrow int = 0) -> int
    {
        get
        {
            return value + offset;
        }
    }
}

// These parameters have no explicit mode spelling. Their non-copyable declared type adjusts the
// effective mode from `In` to `BorrowIn`, which is an allowed input-only mode for both accessors.
[__NonCopyableType]
struct NonCopyableInput
{
    var value : int;
}

struct NonCopyableStorage
{
    property item : NonCopyableInput
    {
        set(replacement : NonCopyableInput) {}
    }

    subscript(index : NonCopyableInput) -> int
    {
        get { return index.value; }
    }
}

func exerciseAccessorInputModes() -> int
{
    var storage : Storage = Storage(41);
    storage.item = 42;
    return storage[];
}

func exerciseNonCopyableSetter(
    storage : inout NonCopyableStorage,
    replacement : NonCopyableInput)
{
    storage.item = replacement;
}

// CHECK-LABEL: [nameHint("Storage.item.set")]
// CHECK: func {{.*}} : Func(Void, BorrowInOutParam(%Storage), BorrowInParam(Int

// The explicit const-reference setter argument is materialized and passed by address.
// CHECK-LABEL: [nameHint("exerciseAccessorInputModes")]
// CHECK: let [[SET_VALUE:%[0-9]+]] : Ptr(Int) = var
// CHECK-NEXT: store([[SET_VALUE]], 42 : Int)
// CHECK: call {{.*}}({{.*}}, [[SET_VALUE]])
// CHECK: let [[DEFAULT_INDEX:%[0-9]+]] : Ptr(Int) = var
// CHECK-NEXT: store([[DEFAULT_INDEX]], 0 : Int)
// CHECK: call {{.*}}({{.*}}, [[DEFAULT_INDEX]])

// The type-adjusted BorrowIn setter parameter is forwarded without loading and copying it.
// CHECK-LABEL: [nameHint("exerciseNonCopyableSetter")]
// CHECK: param [[REPLACEMENT:%[A-Za-z0-9_]+]] : BorrowInParam(%NonCopyableInput
// CHECK: call {{.*}}({{.*}}, [[REPLACEMENT]])
