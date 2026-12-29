using System;
using NUnit.Framework;
namespace Tests {
    [TestFixture] public class Numbers {
        int n;
        [SetUp] public void Up() { n = 2; }
        [Test] public void Adds() { Assert.AreEqual(4, n + 2); }
        [Test] public void Fails() { Assert.That(n * 2, Is.EqualTo(5), "두 배"); }
        [TestCase(1, 2, 3)] [TestCase(2, 2, 5)] public void Sums(int a, int b, int c) { Assert.AreEqual(c, a + b); }
        [Test, Ignore("later")] public void Skipped() { }
        [Test, Category("slow")] public void Throws() { Assert.Throws<FormatException>(() => int.Parse("x")); }
    }
}
