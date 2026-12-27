-- churn.lua: replace COUNT random keys of k:0..k:N-1 with values of LO..HI bytes
local n, count, lo, hi = tonumber(ARGV[1]), tonumber(ARGV[2]), tonumber(ARGV[3]), tonumber(ARGV[4])
for i = 1, count do
  local k = 'k:' .. math.random(0, n - 1)
  redis.call('DEL', k)
  redis.call('SET', k, string.rep('x', math.random(lo, hi)))
end
return count
