var target = Argument("target", "Default");
Task("Clean").Does(() => Information("clean"));
Task("Default").IsDependentOn("Clean").Does(() => Information("hello {0}", 1 + 2));
RunTarget(target);
