let rec fact n = if n = 0 then 1 else n * fact (n - 1)
printfn "%d %A" (fact 5) [ 1 .. 3 ]
