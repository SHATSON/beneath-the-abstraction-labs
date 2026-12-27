-- work.lua - the Lua workload profiled and optimised in Labs 4, 5, 7 and 11.
-- Four tasks of different kinds: function calls and arithmetic, string building and pattern matching,
-- sorting with a comparison function, and counting words in a table.  Prints one checksum per task.
local function fib(n) if n < 2 then return n end return fib(n - 1) + fib(n - 2) end

local function strings()
  local parts = {}
  for i = 1, 200000 do parts[#parts + 1] = "item" .. i .. "=" .. (i * 7 % 1000) .. ";" end
  local s = table.concat(parts)
  local total = 0
  for k, v in s:gmatch("item(%d+)=(%d+);") do total = total + tonumber(v) end
  return total + #s:gsub("item", "x")
end

local function sorting()
  local t, x = {}, 1
  for i = 1, 300000 do x = (x * 1103515245 + 12345) % 2147483648; t[i] = { key = x, id = i } end
  table.sort(t, function(a, b) return a.key < b.key end)
  return t[1].id + t[#t].id
end

local function words()
  local syl = { "ka", "lo", "mi", "ne", "su", "ta", "ri", "vo" }
  local counts, x = {}, 7
  for i = 1, 400000 do
    x = (x * 69069 + 1) % 4294967296
    local w = syl[x % 8 + 1] .. syl[(x >> 3) % 8 + 1] .. syl[(x >> 6) % 8 + 1]
    counts[w] = (counts[w] or 0) + 1
  end
  local n, best = 0, 0
  for w, c in pairs(counts) do n = n + 1; if c > best then best = c end end
  return n * 1000 + best
end

print("fib", fib(30))
print("strings", strings())
print("sorting", sorting())
print("words", words())
