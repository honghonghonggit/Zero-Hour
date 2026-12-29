using System;
using Xunit;
namespace Tests {
    public class Words {
        [Fact] public void Joins() { Assert.Equal("a-b", string.Join("-", "a", "b")); }
        [Fact(Skip = "later")] public void Skipped() { }
        [Theory] [InlineData("ab", 2)] [InlineData("", 0)] public void Length(string s, int n) { Assert.Equal(n, s.Length); }
        [Fact] public void Contains() { Assert.Contains("b", "abc"); Assert.Throws<ArgumentNullException>(() => string.Join("-", (string[])null)); }
    }
}
