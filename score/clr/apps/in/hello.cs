using System;
using System.Collections.Generic;
using System.Linq;
class Program {
    static IEnumerable<int> Primes(int max) { for (int i = 2; i < max; i++) if (Enumerable.Range(2, i - 2).All(j => i % j != 0)) yield return i; }
    static void Main(string[] args) { Console.WriteLine("{0} {1}", args.Length, string.Join(",", Primes(30))); }
}
