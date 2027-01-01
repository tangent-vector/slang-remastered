//TEST:SIMPLE(diag=diag):

func foo() -> int{
    var x : int;
    return x[0];
//diag:     ^ invalid subscript expression
//diag:     ^ no subscript declarations found for type 'int'
}
