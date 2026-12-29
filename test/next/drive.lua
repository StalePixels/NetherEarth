-- The harness's probe: it plays a list of steps, one line each, from the file NETHER_STEPS.
--   wait N          N seconds of the machine's time
--   frames N        N frames
--   hold K N        holds keys for N frames: q a o p, fire (symbol shift), 0 to 9, i. K can be q+p
--   snap            a picture of the screen
--   until V N       until the byte of the variable V is N. V can be V+OFFSET
--   not V N         until it is not N
--   show V ...      prints bytes of variables
--   poke V N        writes a byte
--   is V N          a check
--   lua CODE        runs CODE, with get(V), put(V, N), word(V), at.V, frames(N), hold(K, N) and mem
-- NETHER_MAP is the link map. Variables are in main memory, but for names of a bank, which
-- need that bank in place.
local pinesy = ...
PINESY = pinesy
local m = manager.machine
m0 = m
mem = m.devices[":maincpu"].spaces["program"]
at = {}
for l in io.lines(os.getenv("NETHER_MAP")) do
    local n, a = l:match("^_?([%w_]+)%s+= %$(%x+) ;")
    if n then at[n] = tonumber(a, 16) end
end
function address(v)
    local n, more = v:match("^([%w_]+)(.*)$")
    local a = assert(at[n], v .. " is not in the map")
    for o in more:gmatch("%+(%d+)") do a = a + tonumber(o) end
    return a
end
function get(v) return mem:read_u8(address(v)) end
function word(v) return mem:read_u16(address(v)) end
function put(v, n) mem:write_u8(address(v), n) end
-- the world and other pages, as they are in RAM
function page(p, offset, n) return pinesy.ram_read(0x40000 + p * 0x2000 + offset, n) end
function now() return m.time:as_double() end
function say(what, good) print("harness: expect " .. what .. ": " .. (good and "MATCH" or "DIFFERENT")) end
local keys = { q = { 2, 1 }, a = { 1, 1 }, o = { 5, 2 }, p = { 5, 1 }, i = { 5, 4 }, fire = { 7, 2 }, space = { 7, 1 }, enter = { 6, 1 },
    ["1"] = { 3, 1 }, ["2"] = { 3, 2 }, ["3"] = { 3, 4 }, ["4"] = { 3, 8 }, ["5"] = { 3, 16 },
    ["0"] = { 4, 1 }, ["9"] = { 4, 2 }, ["8"] = { 4, 4 }, ["7"] = { 4, 8 }, ["6"] = { 4, 16 } }
local function field(k)
    for _, f in pairs(m.ioport.ports[":LINE" .. keys[k][1]].fields) do
        if f.mask == keys[k][2] then return f end
    end
    error("no key " .. k)
end
function frames(n) for _ = 1, n do coroutine.yield() end end
function hold(k, n)
    local down = {}
    for one in k:gmatch("[^+]+") do down[#down + 1] = field(one) end
    for _, f in ipairs(down) do f:set_value(1) end
    frames(n)
    for _, f in ipairs(down) do f:clear_value() end
    frames(3)
end
-- Puts robot n (24 and more: the enemy's) on open ground, ready to go.
local high = { [0] = 11, 7, 8, 6, 6, 7, 7, 7 }
function robot(n, x, y, parts, order)
    local a, cell, h = at.g + 47 + 16 * n, 0x2000 + y * 512 + x, 0
    for k = 0, 7 do if parts >> k & 1 == 1 then h = h + high[k] end end
    local b = { cell & 255, cell >> 8, x & 255, x >> 8, y, 4, 3, parts, 4, h, n > 23 and 128 or 0, order, 100, 0, 255, 1 + n % 4 }
    for k = 1, 16 do mem:write_u8(a + k - 1, b[k]) end
    mem:write_u8(cell, mem:read_u8(cell) | 0x40)
end
function ship(x, y, z)
    local old = 0x2000 + get("g+7") * 512 + word("g+8")
    mem:write_u8(old, mem:read_u8(old) & 0x7F)
    mem:write_u16(at.g + 8, x) put("g+7", y) put("g+10", z)
end
function reg(n)
    local io = m.devices[":maincpu"].spaces["io"]
    local old = io:read_u8(0x243B)
    io:write_u8(0x243B, n)
    local v = io:read_u8(0x253B)
    io:write_u8(0x243B, old)
    return v
end
-- n bytes of a variable of a bank, whatever is mapped
function banked(bank, v, n)
    local a = address(v) & 0x3FFF
    return page(bank * 2 + (a >> 13), a & 0x1FFF, n)
end
function hex(s) return (s:gsub(".", function(c) return string.format("%02x ", c:byte()) end)) end
-- Times each part of a frame of play, in video lines of the machine, from the marks in `stage`.
-- 1 to the hardware, 2 rules, 3 panel, 4 radar, 5 ground, 6 movers, 0 rest
function timing()
    local names = { [0] = "rest", "out", "rules", "panel", "radar", "ground", "movers" }
    local sum, most, count, last, now_, busy, worst, over = {}, {}, 0, nil, 0, 0, 0, 0
    for k = 0, 6 do sum[k], most[k] = 0, 0 end
    local line = 0.02 / 312
    TIMING = mem:install_write_tap(at.stage, at.stage, "stage", function(_, v)
        local t = now()
        if last then
            local d = (t - now_) / line
            sum[last] = sum[last] + d
            if last ~= 0 then busy = busy + d if d > most[last] then most[last] = d end end
            if v == 0 then
                count = count + 1
                if busy > worst then worst = busy end
                if busy > 312 then over = over + 1 end
                busy = 0
            end
        end
        last, now_ = v, t
    end)
    return function()
        TIMING:remove()
        local s = {}
        for k = 1, 6 do s[#s + 1] = string.format("%s %.0f (%.0f)", names[k], sum[k] / count, most[k]) end
        print("harness: lines a frame, and most: " .. table.concat(s, ", ") .. string.format("; %d frames, %d over 312, worst %.0f", count, over, worst))
    end
end
-- Samples the program counter for N seconds, and prints which functions the time goes to.
function profile(n)
    local names, hits, total = {}, {}, 0
    for l in io.lines(os.getenv("NETHER_MAP")) do
        local name, a, bank = l:match("^(%S+)%s+= %$(%x+) ; addr, %a+, [^,]*, [^,]*, ([^,]*),")
        if name and not name:match("_l_") and bank and (bank:match("^BANK") or bank:match("^code") or bank:match("^PAGE")) then
            names[#names + 1] = { tonumber(a, 16) & 0xFFFF, name, bank }
        end
    end
    table.sort(names, function(a, b) return a[1] < b[1] end)
    local cpu, stop = m.devices[":maincpu"], now() + n
    local co = coroutine.create(function()
        while now() < stop do
            emu.wait(0.000131)
            local pc = cpu.state["PC"].value
            local bank = pc >= 0xC000 and reg(0x56) // 2 or 0
            local k = bank * 65536 + pc
            hits[k] = (hits[k] or 0) + 1
            total = total + 1
        end
    end)
    coroutine.resume(co)
    while now() < stop do coroutine.yield() end
    local by = {}
    for k, c in pairs(hits) do
        local bank, pc, best = k // 65536, k % 65536, nil
        for _, e in ipairs(names) do
            if e[1] > pc then break end
            local own = e[3]:match("BANK_(%d+)")
            if pc < 0xC000 and not own or own and tonumber(own) == bank then best = e[2] end
        end
        best = (best or "?") .. (bank > 0 and "/" .. bank or "")
        by[best] = (by[best] or 0) + c
    end
    local list = {}
    for name, c in pairs(by) do list[#list + 1] = { c, name } end
    table.sort(list, function(a, b) return a[1] > b[1] end)
    for k = 1, math.min(40, #list) do print(string.format("harness: %5.1f%% %s", 100 * list[k][1] / total, list[k][2])) end
end
-- goes on when the player sees the world: the title is gone
function game()
    hold("0", 6)
    local t = now() + 10
    while (get("demo") == 1 or get("ship_held") == 1) and now() < t do coroutine.yield() end
    frames(60)
end
-- taps keys, one after the other
function tap(...)
    for _, k in ipairs({ ... }) do hold(k, 5) frames(6) end
end
local lines = {}
for l in io.lines(os.getenv("NETHER_STEPS")) do
    if l:match("%S") and not l:match("^#") then lines[#lines + 1] = l end
end
local run = coroutine.create(function()
    while now() < 8 do coroutine.yield() end
    for i, l in ipairs(lines) do
        local what, rest = l:match("^(%S+)%s*(.*)$")
        print(string.format("harness: %.2f %s", now(), l))
        if what == "wait" then
            local t = now() + tonumber(rest)
            while now() < t do coroutine.yield() end
        elseif what == "frames" then
            frames(tonumber(rest))
        elseif what == "hold" then
            local k, n = rest:match("(%S+) (%d+)")
            hold(k, tonumber(n))
        elseif what == "snap" then
            m.video:snapshot()
        elseif what == "until" or what == "not" then
            local v, n = rest:match("(%S+) (%d+)")
            local t = now() + 30
            while (get(v) == tonumber(n)) ~= (what == "until") do
                if now() > t then
                    m.video:snapshot()
                    say("step " .. i .. " " .. l .. " (it is " .. get(v) .. ")", false)
                    m:exit()
                    return
                end
                coroutine.yield()
            end
        elseif what == "is" then
            local v, n = rest:match("(%S+) (%d+)")
            say(v .. " is " .. n .. " (" .. get(v) .. ")", get(v) == tonumber(n))
        elseif what == "show" then
            local s = {}
            for v in rest:gmatch("%S+") do s[#s + 1] = v .. "=" .. get(v) end
            print("harness: " .. table.concat(s, " "))
        elseif what == "poke" then
            local v, n = rest:match("(%S+) (%d+)")
            put(v, tonumber(n))
        elseif what == "lua" then
            assert(load(rest))()
        else
            error("no step " .. what)
        end
    end
    say("all steps", true)
    m:exit()
end)
STEP = emu.add_machine_frame_notifier(function()
    if EACH then EACH() end
    if coroutine.status(run) == "dead" then return end
    local ok, e = coroutine.resume(run)
    if not ok then
        say("steps: " .. e, false)
        m:exit()
    end
end)
