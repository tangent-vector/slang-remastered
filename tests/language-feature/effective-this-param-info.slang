//TEST:SIMPLE(filecheck=CHECK): -target spirv-asm -stage compute -entry computeMain -dump-ir -O0 -o -

// This test checks the IR signatures directly because `in` and `constref` can have identical
// runtime behavior even though they are distinct parameter-passing modes.

struct Counter
{
    var value : int;

    func readByValue() -> int
    {
        return value;
    }

    [constref]
    func readByBorrow() -> int
    {
        return value;
    }

    [mutating]
    func increment()
    {
        value++;
    }

    [__ref]
    func incrementByReference()
    {
        value++;
    }

    property item : int
    {
        get
        {
            return value;
        }
        set
        {
            value = newValue;
        }
    }

    property nonMutatingItem : int
    {
        get
        {
            return value;
        }
        [nonmutating]
        set
        {}
    }
}

struct GenericCounter<T>
{
    var value : T;

    [mutating]
    func replace(newValue : T)
    {
        value = newValue;
    }
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var counter : Counter = Counter(0);
    var result : int = counter.readByValue();
    result += counter.readByBorrow();
    counter.increment();
    counter.incrementByReference();
    counter.item = result;
    counter.nonMutatingItem = result;

    var genericCounter : GenericCounter<int> = GenericCounter<int>(0);
    genericCounter.replace(result);
}

// CHECK-LABEL: [nameHint("Counter.$init")]
// CHECK-NEXT: [Artificial]
// CHECK-NEXT: func {{.*}} : Func(%Counter, Attributed(Int, {{.*}}))
// CHECK-LABEL: [nameHint("Counter.readByValue")]
// CHECK-NEXT: func {{.*}} : Func(Int, %Counter)
// CHECK-LABEL: [nameHint("Counter.readByBorrow")]
// CHECK-NEXT: func {{.*}} : Func(Int, BorrowInParam(%Counter{{.*}}))
// CHECK-LABEL: [nameHint("Counter.increment")]
// CHECK-NEXT: func {{.*}} : Func(Void, BorrowInOutParam(%Counter))
// CHECK-LABEL: [nameHint("Counter.incrementByReference")]
// CHECK-NEXT: func {{.*}} : Func(Void, RefParam(%Counter{{.*}}))
// CHECK-LABEL: [nameHint("Counter.item.set")]
// CHECK-NEXT: func {{.*}} : Func(Void, BorrowInOutParam(%Counter), Int)
// CHECK-LABEL: [nameHint("Counter.nonMutatingItem.set")]
// CHECK-NEXT: func {{.*}} : Func(Void, %Counter, Int)
