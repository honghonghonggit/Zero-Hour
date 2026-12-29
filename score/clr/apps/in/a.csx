var words = "the quick brown fox".Split(' ');
Console.WriteLine(string.Join("|", words.OrderBy(w => w.Length).ThenBy(w => w)));
