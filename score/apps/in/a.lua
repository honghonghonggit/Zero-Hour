local t = {}
for i = 1, 200 do t[i] = (i * 7919) % 211 end
table.sort(t)
print(#t, t[1], t[200], 3 // 2, 7 / 2, 2 ^ 0.5)
print(string.format("%5.2f|%x|%q", math.pi, 255, "a\nb"), ("abc"):rep(3))
print(pcall(function() error("oops") end))
local f = io.open("out.txt", "w") f:write("written ", 42, "\n") f:close()
for l in io.lines("in.txt") do io.write(l:upper(), ";") end
print() print(select("#", 1, 2, 3), tostring(nil), 1e100, -0.0, 1 << 40)
