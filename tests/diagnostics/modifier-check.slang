//TEST:SIMPLE(diag=diag):

public internal func v() -> int
//diag:^^^^^^^^ duplicate modifier
//diag:^^^^^^^^ modifier 'internal' is redundant or conflicting with existing modifier 'public'
{}
