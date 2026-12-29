Module Program
    Sub Main()
        Dim x = Aggregate i In {1, 2, 3} Into Sum()
        System.Console.WriteLine("sum " & x)
    End Sub
End Module
