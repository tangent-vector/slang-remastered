//TEST:INTERPRET(filecheck=CHECK):

func main(argc : int, argv : NativeString*) -> int
{
    printf("hello world\n");
    for (var i : int = 0; i < argc; ++i)
    {
        printf("%s\n", argv[i]);
    }
    return 100;
}

// CHECK: hello world
// CHECK: {{.*}}hello.slang
