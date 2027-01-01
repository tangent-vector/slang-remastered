//TEST:SIMPLE(diag=CHECK):

struct Foo {
    var a : int;

    static func func() -> int {
        return this.a;
//CHECK:            ^ static function cannot refer to non-static member via `this`
//CHECK:            ^ static function cannot refer to non-static member `a` via `this`
    }
}
