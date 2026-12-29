--!nonstrict
-- GPS Tools, the live view: what auto drive sees and picks. On the road: the way it goes, the lanes beside it with why not, the gaps between cars. On the left: the road from above, the choice, what holds the speed down.
-- Everything comes from gps_tools_ui.luau, seven times a second and only while this script asks for it. The plugin says every half second that it is wanted ("gps_tools:live": Dev mode and the switch Live choices). Changes nothing in the game.
local UI = require("ui_kit")
local Draw = require("ui_kit_draw")
local GREEN, PINK, RED, GREY, WHITE, ORANGE, DARK = { 92, 232, 140 }, { 255, 105, 180 }, { 255, 92, 84 }, { 170, 176, 190 }, { 240, 242, 248 }, { 255, 176, 72 }, { 10, 12, 20 }
local function c(q, a) return { q[1], q[2], q[3], a } end
local function text(p) return (string.gsub(if type(p) == "table" then tostring(p[1] or p.text or "") else tostring(p), '"', "")) end
local m, age, wanted, ask, now = nil :: any, 99, -9, 0, 0
local past, last, since = {}, "", 0      -- the choices before this one
-- The game turns a slanting piece the other way round than the kit thinks (seen in the game 2026-12-28), so it is given mirrored: the same middle, the same length
local function slant(x1, y1, x2, y2, thick, q) Draw.line(x1, y2, x2, y1, thick, q) end
local function verdict(t)      -- "+free", "=62 km/h", "-a rail": its colour and its words
    local how, words = string.sub(t, 1, 1), string.sub(t, 2)
    if t == "" then return GREY, "", false end
    words = string.gsub(words, "^%s+", "")
    local far, fast = string.match(words, "^a car at (-?%d+) m, (-?%d+) m/s")
    if far then words = if tonumber(fast) < -1 then string.format("one comes, %s m", far) elseif tonumber(far) < 3 then "a car beside us" else string.format("a car in %s m", far) end
    words = string.gsub(string.gsub(words, "^something stands there after (%d+) m", "blocked in %1 m"), "^one comes round the corner", "one round the corner")
    words = string.gsub(string.gsub(words, "^not past it within.*", "takes too long"), "^back in after.*", "a turn too soon")
    return if how == "+" then GREEN elseif how == "=" then WHITE elseif words == "not looked at" then GREY else RED, words, how == "-" and words ~= "not looked at"
end
local h1 = vise.events.on("gps_tools:mind", function(p)
    local a = string.split(text(p), "|")
    if #a < 10 then return end
    local q = { v = tonumber(a[1]) or 0, may = tonumber(a[2]) or 0, why = a[3], now = tonumber(a[4]) or 0, off = tonumber(a[5]) or 0, act = a[6], left = a[7], right = a[8], base = tonumber(a[11]) or 0, cars = {}, path = {}, wide = {}, road = a[13] or "", lanes = a[14] or "", holes = {} }
    for _, s in string.split(a[15] or "", ";") do local w = string.split(s, ",") if #w == 5 then for i = 1, 5 do w[i] = tonumber(w[i]) end table.insert(q.holes, w) end end      -- the gaps between the others
    for _, s in string.split(a[9], ";") do local w = string.split(s, ",") if #w >= 5 then table.insert(q.cars, { tonumber(w[1]), tonumber(w[2]), tonumber(w[3]), tonumber(w[4]), tonumber(w[5]), tonumber(w[6] or "1") }) end end
    for _, s in string.split(a[10], ";") do local w = string.split(s, ",") if #w == 7 then for i = 1, 7 do w[i] = tonumber(w[i]) end table.insert(q.path, w) end end
    for _, s in string.split(a[12] or "", ";") do local o, w = string.match(s, "^(%-?[%d%.]+),(.*)$") if o then table.insert(q.wide, { tonumber(o), w }) end end      -- every lane it looked at
    local far, fast = string.match(q.why, "^cars around: (%-?%d+) m, (%-?%d+) m/s")
    if far then q.why = if tonumber(far) >= 225 then "nothing, free road" else string.format("a car near us, %s m", far) end
    if q.act ~= last then
        if last ~= "" and now - since > 0.4 then table.insert(past, 1, { last, now }) past[4] = nil end
        last, since = q.act, now
    end
    m, age = q, 0
end)
local h2 = vise.events.on("gps_tools:live", function() wanted = now end)
vise.on_tick(function(dt)
    UI.tick(dt)
    now += dt age += dt ask -= dt
    if ask <= 0 and now - wanted < 1.5 then ask = 2 vise.events.emit("gps_tools:mind?", "1") end
end)
if vise.on_unload then vise.on_unload(function() vise.events.off(h1) vise.events.off(h2) end) end

local bx, by = buffer.create(8), buffer.create(8)
local function seen(x, y, z)
    local ok, is = pcall(vise.native.call, "GRAPHICS::GET_SCREEN_COORD_FROM_WORLD_COORD", "v3,buf,buf->b", x, y, z, bx, by)
    if not ok or is ~= true then return nil end
    local sx, sy = buffer.readf32(bx, 0), buffer.readf32(by, 0)
    if not (sx > -0.1 and sx < 1.1 and sy > 0.2 and sy < 1.05) then return nil end
    return sx * Draw.width(), sy * Draw.height()
end
local function road(a)
    local P = m.path
    if #P < 3 then return end
    -- the lanes beside the one it goes for: only where there is something to say about them
    for k, t in { m.left, m.right } do
        local col, words, no = verdict(t)
        if words ~= "" and words ~= "here" and words ~= "not looked at" then
            local at = 3 + k * 2      -- x of that lane in a point
            for i = 1, math.min(#P - 1, 6) do
                local p, q = P[i], P[i + 1]
                local x1, y1 = seen(p[at - 1], p[at], p[3] + 0.1)
                local x2, y2 = seen(p[at - 1] + (q[at - 1] - p[at - 1]) * 0.45, p[at] + (q[at] - p[at]) * 0.45, p[3] + (q[3] - p[3]) * 0.45 + 0.1)      -- a dash
                if x1 and x2 then slant(x1, y1, x2, y2, math.max(2, 9 - i * 1.2), c(col, a * (if no then 0.55 else 0.8))) end
            end
            local p = P[4]
            if p then
                local x, y = seen(p[at - 1], p[at], p[3] + 1.6)
                if x then
                    local w = Draw.measure(words, 15, "bold")
                    Draw.rect(x - w / 2 - 8, y - 12, w + 16, 24, c(DARK, 0.72 * a)) Draw.rect(x - w / 2 - 8, y + 10, w + 16, 2, c(col, 0.9 * a))
                    Draw.text(words, x, y - 10, { size = 15, face = "bold", color = c(col, a), align = "center" })
                end
            end
        end
    end
    -- the way it goes: green while it can go on, orange when somebody holds it up
    local col = if m.may < m.v - 6 then RED elseif string.find(m.why, "behind", 1, true) then ORANGE else GREEN
    local x1, y1 = seen(P[1][1], P[1][2], P[1][3] + 0.1)
    for i = 2, #P do
        local x2, y2 = seen(P[i][1], P[i][2], P[i][3] + 0.1)
        if x1 and x2 then slant(x1, y1, x2, y2, math.max(3, 16 - i * 1.6), c(col, a * (0.85 - i * 0.04))) end
        x1, y1 = x2, y2
    end
end
-- Cut to its room here: a text with a width of its own is drawn letter by letter
local cut = {}
local function fit(t, size, face, w)
    local key = size .. "|" .. w .. "|" .. t
    if cut[key] == nil then
        local s = t
        while #s > 4 and Draw.measure(s, size, face) > w do s = string.gsub(string.sub(s, 1, -5), "%s+$", "") .. "..." if #s <= 7 then break end end
        local n = 0 for _ in cut do n += 1 end
        if n > 300 then cut = {} end
        cut[key] = s
    end
    return cut[key]
end
local BLUE = { 120, 200, 255 }
-- The gaps on the road itself: a gate between the two cars, with how wide it is. Bright: the one it takes. Red: too narrow for us
local function gates(a)
    local P = m.path
    if #P < 3 then return end
    for _, w in m.holes do
        if w[3] > 5 and w[3] < 78 then
            local i = math.clamp((w[3] - 6) / 8 + 1, 1, #P - 0.01)
            local p, q, f = P[math.floor(i)], P[math.floor(i) + 1], i % 1
            local function at(o, up)
                local k = (o - m.base + 3.6) / 7.2      -- from the lane on the right to the one on the left
                local x1, y1 = p[6] + (p[4] - p[6]) * k, p[7] + (p[5] - p[7]) * k
                local x2, y2 = q[6] + (q[4] - q[6]) * k, q[7] + (q[5] - q[7]) * k
                return seen(x1 + (x2 - x1) * f, y1 + (y2 - y1) * f, p[3] + (q[3] - p[3]) * f + up)
            end
            local lx, ly = at(w[2], 0.1) local rx, ry = at(w[1], 0.1) local _, ty = at(w[2], 1.5)
            if lx and rx and ty then
                local col, wide = if w[5] == 1 then GREEN elseif w[4] == 1 then BLUE else RED, if w[5] == 1 then 5 else 3
                local b = a * (if w[4] == 1 then 0.95 else 0.5)
                slant(lx, ly, rx, ry, wide, c(col, b))
                Draw.rect(lx - wide / 2, math.min(ty, ly), wide, math.abs(ly - ty), c(col, b)) Draw.rect(rx - wide / 2, math.min(ty, ly), wide, math.abs(ry - ty), c(col, b))
                Draw.text(string.format("%.1f m", w[2] - w[1]), (lx + rx) / 2, ty - 20, { size = 15, face = "bold", color = c(col, a), align = "center" })
            end
        end
    end
end
local W, H, K, MID = 280, 452, 9.6, 0      -- K: units a metre to the side
local function above(x, y, a)
    MID = x + W / 2
    local top, tall = y + 96, 190
    local function up(s) return top + tall - (math.clamp(s, -15, 105) + 15) / 120 * tall end      -- 15 m behind us to 105 m ahead
    local function side(o) return MID - math.clamp(o, -12.4, 12.4) * K end      -- left of the line is more than 0
    Draw.rect(x + 10, top, W - 20, tall, c({ 30, 33, 44 }, 0.9 * a))
    local lane = m.base
    Draw.rect(side(m.off) - 1.8 * K, top, 3.6 * K, tall, c(GREEN, 0.13 * a))
    for k, t in { m.left, m.right } do
        local col, words, no = verdict(t)
        if words ~= "" and words ~= "here" and words ~= "not looked at" then
            local o = lane + (if k == 1 then 3.6 else -3.6)
            if math.abs(o) < 11 then Draw.rect(side(o) - 1.8 * K, top, 3.6 * K, tall, c(col, (if no then 0.16 else 0.09) * a)) end
        end
    end
    for _, o in { 1.8, -1.8, 5.4, -5.4, 9, -9 } do Draw.rect(side(o) - 0.5, top, 1, tall, c(WHITE, 0.14 * a)) end
    for _, w in m.wide do      -- how fast each lane goes, or a cross
        local how, words = string.sub(w[2], 1, 1), string.sub(w[2], 2)
        if math.abs(w[1]) < 11.5 then
            local col = if how == "+" then GREEN elseif how == "=" then WHITE else RED
            if math.abs(w[1] - lane) > 5 then Draw.rect(side(w[1]) - 1.6 * K, top, 3.2 * K, tall, c(col, (if how == "+" then 0.12 else 0.07) * a)) end
            Draw.text(if words == "" or words == "beside" then "x" else words, side(w[1]), top + 3, { size = 13, face = "bold", color = c(col, a), align = "center" })
        end
    end
    local first = nil
    for _, q in m.cars do if q[1] > 1 and math.abs(q[2] - m.now) < 1.9 and (first == nil or q[1] < first[1]) then first = q end end
    for _, q in m.cars do
        local w, h = q[5] * 2 * K * 0.42, math.max(19, q[4] * 2 / 120 * tall * 2)
        local col = if q[3] < -5 or q[6] < -0.7 then RED elseif q == first then ORANGE elseif math.abs(q[3]) < 4 then { 120, 126, 140 } else GREY
        Draw.rect(side(q[2]) - w / 2, up(q[1]) - h / 2, w, h, c(col, 0.95 * a))
    end
    if first then Draw.text(string.format("%.0f", math.max(0, first[3])), side(first[2]) + 16, up(first[1]) - 9, { size = 14, face = "bold", color = c(ORANGE, a) }) end
    for _, w in m.holes do      -- the gaps: blue fits, green is the one it takes, red is too narrow
        local col = if w[5] == 1 then GREEN elseif w[4] == 1 then BLUE else RED
        local x1, x2, y1 = side(w[2]), side(w[1]), up(w[3])
        Draw.rect(x1, y1 - 9, x2 - x1, 18, c(col, (if w[4] == 1 then 0.45 else 0.3) * a))
        Draw.rect(x1, y1 - 12, 2, 24, c(col, a)) Draw.rect(x2 - 2, y1 - 12, 2, 24, c(col, a))
        Draw.text(string.format("%.1f", w[2] - w[1]), (x1 + x2) / 2, y1 - 28, { size = 13, face = "bold", color = c(col, a), align = "center" })
    end
    -- the way it goes, from where it is to where it wants to be
    local go = 18 + math.abs(m.off - m.now) * 8
    slant(side(m.now), up(2), side(m.off), up(go), 4, c(GREEN, 0.9 * a))
    slant(side(m.off), up(go), side(m.off), up(100), 4, c(GREEN, 0.5 * a))
    Draw.rect(side(m.now) - 7, up(0) - 11, 14, 22, c(PINK, a))
end
local function panel(a)
    local x, y = 34, 60
    Draw.round_rect(x, y, W, H, 8, c(DARK, 0.8 * a)) Draw.rect(x, y + 8, 3, H - 16, c(PINK, a))
    Draw.text("Live choices", x + 14, y + 10, { size = 13, face = "bold", color = c(PINK, a) })
    Draw.text(fit(m.act, 21, "bold", W - 24), x + 14, y + 28, { size = 21, face = "bold", color = c(WHITE, a) })
    -- how fast, and how fast it may
    local far = W - 28
    Draw.rect(x + 14, y + 60, far, 6, c(WHITE, 0.14 * a))
    Draw.rect(x + 14, y + 60, far * math.clamp(m.v / 220, 0, 1), 6, c(if m.may < m.v - 6 then RED else GREEN, a))
    Draw.rect(x + 13 + far * math.clamp(m.may / 220, 0, 1), y + 56, 3, 14, c(WHITE, a))
    Draw.text(string.format("%.0f km/h", m.v), x + 14, y + 72, { size = 14, face = "bold", color = c(WHITE, a) })
    Draw.text(string.format("may go %.0f", m.may), x + W - 14, y + 72, { size = 14, color = c(GREY, a), align = "right" })
    above(x, y, a)
    local b = y + 295
    for _, w in { { "Road", m.road }, { "Lanes", m.lanes } } do      -- which road it thinks this is
        Draw.text(w[1], x + 14, b, { size = 15, color = c(GREY, a) })
        Draw.text(fit(w[2], 15, "bold", W - 86), x + 74, b, { size = 15, face = "bold", color = c(BLUE, a) })
        b += 20
    end
    for k, t in { m.left, m.right } do
        local col, words = verdict(t)
        Draw.text(if k == 1 then "Left" else "Right", x + 14, b, { size = 15, color = c(GREY, a) })
        Draw.text(fit(if words == "" or words == "not looked at" then "no need" elseif words == "here" then "we are here" else words, 15, "bold", W - 86), x + 74, b, { size = 15, face = "bold", color = c(if words == "" then GREY else col, a) })
        b += 21
    end
    Draw.text("Limit", x + 14, b, { size = 15, color = c(GREY, a) })
    Draw.text(fit(m.why, 15, "bold", W - 86), x + 74, b, { size = 15, face = "bold", color = c(WHITE, a) })
    b += 26
    Draw.rect(x + 14, b, W - 28, 1, c(WHITE, 0.14 * a)) b += 6
    for i = 1, math.min(1, #past) do
        Draw.text(string.format("%.0f s ago", now - past[i][2]), x + 14, b, { size = 13, color = c(GREY, 0.8 * a) })
        Draw.text(fit(past[i][1], 13, nil, W - 96), x + 84, b, { size = 13, color = c(GREY, a) })
        b += 17
    end
end
UI.hud(function()
    if now - wanted > 1.5 or m == nil or age > 1.2 then return end
    local a = math.clamp((1.2 - age) / 0.5, 0, 1)
    road(a) gates(a) panel(a)
end)
vise.log("gps_tools_live: ready")
