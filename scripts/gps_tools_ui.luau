--!nonstrict
-- gps_tools_ui.luau: the popup of GpsTools.asi (plugins/), and tells it where the player is.
-- When F11 switches between the mod's route and the game's, the plugin sends "gps_tools:popup":
--   { title, note }                              one line of text, or
--   { title, c0, c1, l0, l1, h0, h1, t0, t1 }    a table: corners, metres, highway %, seconds; 0: the other route, 1: this one
--                                                and via: how many stops (or map markers, without "stops":1) the mod's route passes
-- For the list of stops at the bottom right it sends "gps_tools:stops": { mode, s, since }
--   names: "name|name|...", the place each of them is at, empty when it is not known
--   colours: "RRGGBB|RRGGBB|...", the colour of the line to each of them, empty for the usual one
--   icons: "SSSSSSSSRRGGBBRRGGBB|...", the map icon each of them is on: its picture, the colour of the drawing and of the background, empty when on none
--   heights: "z|z|...", the height of each of them, only when they are to be shown in the world as well; held: 1 while the game shows its own markers
--   size: of those in the world, 0 small, 1 medium, 2 large
--   s: "x,y,number;...;x,y" in driving order, the number negative for a stop on an icon of the map, the end last, also when only that is left; mode 1: always there, 2: for LIST_SECONDS after the map was closed, since seconds ago
-- "gps_tools:trip": "3.7 km, about 4 min", what is left of the whole trip, once a second while that is known.
-- "gps_tools:name": the name of a saved route that gets another one: asks for it with the kit's own keyboard, and answers "gps_tools:named" with the text, empty when the player cancels.
-- "gps_tools:drive": "1" twice a second while the player wants auto drive, "2 <metres straight on> <1 left, -1 right after that>" for the fast style, "0" when not any more; answered with "gps_tools:driven" when it ends here.
-- "gps_tools:way": with it, "x,y;x,y;...": the next 300 m of the route line as far as that is highway, "" when it is not. "gps_tools:pace", from here: how fast the game's driver may go for a second.
-- "gps_tools:demo": only for the demo run of Dev mode. "fast", "real" and "slow": how auto drive drives. "roll": a little push when it has not begun yet, the game often waits for the car to move. "jump x y z heading ...": the car goes to the first of these places without another car. "car": a car on the nearest road with the player in it, answered with "gps_tools:demoed", "ok" or what went wrong.
-- Drawn by ourselves, as the game's own hint box stops the player moving.

local UI = require("ui_kit")
local Draw = require("ui_kit_draw")

local SECONDS, FADE = 6, 0.25
local TOP, PAD, ROW, SIZE, SMALL = 70, 8, 28, 16, 13   -- kit units: the screen is 1080 high
local COLUMNS = { 130, 90, 95, 95, 75 }                -- widths; the first is left-aligned, the others right
local HEADS = { "GPS Tools", "Corners", "Distance", "Highway", "Time" }
local WHITE, GREY, BLUE = { 255, 255, 255 }, { 175, 175, 186 }, { 31, 95, 174 }

-- the colours the plugin gives the stops on the map (kColours in src/stops.h), and the game's own for the end
local STOP_COLOURS = { { 255, 210, 46 }, { 255, 130, 26 }, { 240, 60, 60 }, { 255, 100, 200 }, { 160, 90, 255 }, { 65, 125, 255 }, { 90, 200, 90 }, { 245, 245, 245 } }
local END_COLOUR, DOT, ICON = { 34, 232, 205 }, 10, 18

local LIST_SECONDS, LIST_W, LIST_ROW, LIST_SIZE, LIST_EDGE = 8, 250, 23, 13, 40
local LIST_HEAD, LIST_SMALL, LIST_MOST = 25, 11, 5      -- the title; more places than that: the next three, how many more, and the end
-- the colours of the window on the open map (src/listpaint.h)
local SLATE, LIGHT, PINK, SOFT = { 31, 37, 46 }, { 58, 66, 78 }, { 226, 153, 184 }, { 169, 176, 186 }
local LIST_LOW = 232        -- from the bottom of the screen: clear of the game's own button hints there

local popup: any = nil
local age = 0

local function field(p: any, name: string): any
    if type(p) == "table" then return p[name] end
    if type(p) ~= "string" then return nil end
    local text = string.match(p, '"' .. name .. '"%s*:%s*"([^"]*)"')
    if text ~= nil then return text end
    return tonumber(string.match(p, '"' .. name .. '"%s*:%s*(%-?[%d%.]+)') or "")
end

local function clock(seconds: number): string
    local s = math.floor(seconds + 0.5)
    return string.format("%d:%02d", s // 60, s % 60)
end

local listener = vise.events.on("gps_tools:popup", function(p: any)
    local title = field(p, "title")
    if type(title) ~= "string" then return end
    local new: any = { title = title, note = field(p, "note") }
    if type(new.note) == "string" and string.find(new.note, "a mission is active", 1, true) then
        new.title = "GPS Tools disabled during missions"
        new.note = "Outside missions: " .. (if string.find(title, ": ON", 1, true) then "ON" else "OFF")
    end
    if new.note == nil then
        for _, k in ipairs({ "c0", "c1", "l0", "l1", "h0", "h1", "t0", "t1" }) do
            local v = field(p, k)
            if type(v) ~= "number" then return end
            new[k] = v
        end
        local function row(name: string, n: string): any
            return { name, string.format("%.1f", new["c" .. n]), string.format("%.1f km", new["l" .. n] / 1000),
                string.format("%.0f%%", new["h" .. n]), clock(new["t" .. n]) }
        end
        local via = field(p, "via")
        new.heads = table.clone(HEADS)
        if type(via) == "number" and via > 0 then 
            local what = if field(p, "stops") == 1 then " stop" else " marker"
            new.heads[1] = "Detour: " .. via .. what .. (if via == 1 then "" else "s")
        end
        -- ON is always the upper line; the plugin says in the title which one is active
        new.on = string.find(title, ": ON", 1, true) ~= nil
        new.rows = { row("ON", if new.on then "1" else "0"), row("OFF", if new.on then "0" else "1") }
    end
    -- a popup that is still up changes in place
    age = if popup ~= nil then math.min(age, FADE) else 0
    popup = new
end)

-- a name that is too long ends in dots, never in the middle of a letter
local function short(t: string, room: number, bold: boolean): string
    local face = if bold then "bold" else "plain"
    if Draw.measure(t, LIST_SIZE, face) <= room then return t end
    while #t > 0 and Draw.measure(t .. "...", LIST_SIZE, face) > room do
        local cut = #t - 1
        while cut > 0 and bit32.band(string.byte(t, cut + 1), 0xC0) == 0x80 do cut -= 1 end
        t = string.sub(t, 1, cut)
    end
    return t .. "..."
end

local list: { { number } } = {}
local places: any = {}
local colours: { string } = {}
local icons: { string } = {}
local heights: { number } = {}
local held = false
local pinSize = 0
local devMode = false                             -- the setting Dev mode: only then this script writes to the log what it draws
local listMode, listAge = 0, LIST_SECONDS
local trip, tripAge = "", 9
local me: { number }? = nil
local stopsListener = vise.events.on("gps_tools:stops", function(p: any)
    local mode, s, since = field(p, "mode"), field(p, "s"), field(p, "since")
    if type(mode) ~= "number" or type(s) ~= "string" then return end
    list = {}
    for x, y, n in string.gmatch(s, "(%-?%d+),(%-?%d+),?(%-?%d*)") do table.insert(list, { tonumber(x) :: number, tonumber(y) :: number, tonumber(n) or 0 }) end
    places = {}
    local names = field(p, "names")
    if type(names) == "string" then places = string.split(names, "|") end
    local tints = field(p, "colours")
    colours = if type(tints) == "string" then string.split(tints, "|") else {}
    local looks = field(p, "icons")
    icons = if type(looks) == "string" then string.split(looks, "|") else {}
    heights = {}
    local zs = field(p, "heights")
    if type(zs) == "string" and zs ~= "" then
        for i, z in ipairs(string.split(zs, "|")) do heights[i] = tonumber(z) or 0 end
    end
    held = field(p, "held") == 1
    devMode = field(p, "dev") == 1
    local keys = field(p, "auto")            -- what starts and stops auto drive, "B|LS|A": the key and the two buttons of a controller, empty for none
    places.keys = if type(keys) == "string" and keys ~= "" then string.split(keys, "|") else nil
    places.driving = field(p, "driving") == 1
    local size = field(p, "size")
    pinSize = if size == 1 or size == 2 then size else 0
    listMode = mode
    listAge = if type(since) == "number" and since >= 0 then since else LIST_SECONDS
end)

local function plain(p: any): string
    return if type(p) == "string" then (string.gsub(p, '"', "")) else ""
end
local function call(name: string, sig: string, ...: any): (any, any)
    local ok, a, b = pcall(vise.native.call, name, sig, ...)
    if ok then return a, b end
    return nil, nil
end
-- "12.4 km, about 14 min" with the time it will be in the game then: a game minute lasts a few seconds. Rounded to 5 minutes, the estimate is no better.
local function withArrival(t: string): string
    local far, minutes = string.match(t, "^(.-), about (%d+) min$")
    if far == nil then return t end
    local hour, minute, ms = call("CLOCK::GET_CLOCK_HOURS", "->i32"), call("CLOCK::GET_CLOCK_MINUTES", "->i32"), call("CLOCK::GET_MILLISECONDS_PER_GAME_MINUTE", "->i32")
    if type(hour) ~= "number" or type(minute) ~= "number" or type(ms) ~= "number" or ms < 100 then return t end
    local at = math.floor((hour * 60 + minute + tonumber(minutes) :: number * 60000 / ms) / 5 + 0.5) * 5 % 1440
    local h, m = math.floor(at / 60), at % 60
    if call("MISC::_SHOULD_USE_24_HOUR_CLOCK", "->b") == false then
        return string.format("%s, %s min, arrive %d:%02d %s", far, minutes, (h + 11) % 12 + 1, m, if h < 12 then "am" else "pm")
    end
    return string.format("%s, %s min, arrive %02d:%02d", far, minutes, h, m)
end
local tripListener = vise.events.on("gps_tools:trip", function(p: any)
    trip, tripAge = withArrival(plain(p)), 0
end)
local nameListener = vise.events.on("gps_tools:name", function(p: any)
    local function answer(t: string)
        vise.events.emit("gps_tools:named", t)
    end
    local ask = (UI :: any).keyboard
    local ok = type(ask) == "function" and pcall(function()
        ask({ title = "New route name", max = 32, on_done = answer, on_cancel = function() answer("") end }):open()
    end)
    if not ok then
        popup, age = { title = "GPS Tools", note = "This version of VISE has no keyboard to type a name with" }, 0
    end
end)

local function metres(d: number): string
    return if d < 995 then string.format("%d m", math.floor(d / 10 + 0.5) * 10) else string.format("%.1f km", d / 1000)
end

-- the colour of a stop: that of its line when the plugin gave one
local function colourOf(i: number): { number }
    local n = math.abs(list[i][3])
    local tint = if colours[i] ~= nil and #colours[i] == 6 then tonumber(colours[i], 16) else nil
    if tint ~= nil then return { math.floor(tint / 65536), math.floor(tint / 256) % 256, tint % 256 } end
    return if i == #list then END_COLOUR elseif n == 0 then WHITE else STOP_COLOURS[(n - 1) % #STOP_COLOURS + 1]
end

-- The game's own picture of a map icon, by its number, drawn from the set the map uses. False when it is not there: then the stop keeps its dot.
local ICONS_SET = "0x6D1CC0F2D54799BB"          -- vise-validate: ignore; the pictures of the map's icons
local known: { [string]: boolean } = {}
local askAt: { [string]: number } = {}
local clockNow, iconsTold = 0, false
local function hexColour(t: string, a: number): { number }
    local c = tonumber(t, 16) or 0
    return { math.floor(c / 65536), math.floor(c / 256) % 256, c % 256, a }
end
local function mapIcon(i: number, x: number, y: number, size: number, a: number): boolean
    local t = icons[i]
    if t == nil or not string.match(t, "^%x+$") or #t ~= 20 or Draw.GAME_PICTURES == nil or Draw.backend() ~= "game" then return false end
    local id = string.sub(t, 1, 8)
    local name = "gps_tools_" .. id
    if Draw.GAME_PICTURES[name] == nil then
        Draw.GAME_PICTURES[name] = { set = ICONS_SET, texture = id, w = 64, h = 64, hash = tonumber(id, 16) }
    end
    if not known[id] then
        if clockNow < (askAt[id] or 0) then return false end
        askAt[id] = clockNow + 1
        local g = (vise :: any).gameui
        local ok, loaded = pcall(g.texture_set, ICONS_SET)
        local okIn, there = pcall(vise.native.call, "0x42128CC45D5AE796", "u64,u32->b", ICONS_SET, tonumber(id, 16))      -- GRAPHICS::_IS_TEXTURE_IN_DICT
        known[id] = ok and loaded == true and okIn and there == true
        if devMode and (not iconsTold or known[id]) then
            iconsTold = true
            vise.log(string.format("GpsTools: picture %s of the map: set %s, picture %s", id, tostring(loaded), tostring(there)))
        end
        if not known[id] then return false end
    end
    Draw.round_rect(x, y, size, size, size * 0.26, { 10, 12, 16, a })
    Draw.round_rect(x + 1.5, y + 1.5, size - 3, size - 3, size * 0.2, hexColour(string.sub(t, 15, 20), a))
    return Draw.icon(name, x + 1.5, y + 1.5, size - 3, size - 3, hexColour(string.sub(t, 9, 14), a))
end

UI.hud(function(dt: number)
    listAge += dt
    tripAge += dt
    clockNow += dt
    if #list < 1 or listMode == 0 or (listMode == 2 and listAge >= LIST_SECONDS) then return end
    local a = if listMode == 2 then math.clamp(math.min(listAge / FADE, (LIST_SECONDS - listAge) / FADE), 0, 1) else 1
    local rows: { number } = {}                 -- the places to show; 0: a line that says how many are left out
    for i = 1, #list do
        if #list <= LIST_MOST or i < LIST_MOST - 1 or i == #list then table.insert(rows, i) elseif i == LIST_MOST - 1 then table.insert(rows, 0) end
    end
    local h = LIST_HEAD + #rows * LIST_ROW + 3 + (if places.keys ~= nil then LIST_ROW + 2 else 0)
    local x, top = Draw.width() - LIST_EDGE - LIST_W, Draw.height() - LIST_LOW - h
    local function shade(c: { number }, k: number): { number }
        return { c[1], c[2], c[3], a * k }
    end
    local function put(t: string, cy: number, size: number, c: { number }, bold: boolean, right: boolean?, indent: number?)
        Draw.text(t, if right then x + LIST_W - 10 else x + 10 + (indent or 0), cy - 0.7 * size,
            { size = size, face = if bold then "bold" else "plain", color = shade(c, 1), align = if right then "right" else "left" })
    end
    -- like the window on the open map, but only to look at: smaller, see-through and without anything to click
    Draw.round_rect(x, top, LIST_W, h, 6, shade(SLATE, 0.6))
    put("ROUTE", top + LIST_HEAD / 2 - 1, LIST_SMALL, WHITE, true)
    Draw.rect(x + 10, top + LIST_HEAD - 5, Draw.measure("ROUTE", LIST_SMALL, "bold"), 2, shade(PINK, 0.9))
    local whole = tripAge < 3 and trip ~= ""
    put(if whole then trip elseif #list == 1 then "last stop" elseif #list == 2 then "1 stop to go" else (#list - 1) .. " stops to go", top + LIST_HEAD / 2 - 1, LIST_SMALL, if whole then WHITE else SOFT, false, true)
    for k, i in ipairs(rows) do
        local y = top + LIST_HEAD + LIST_ROW * (k - 1)
        local cy = y + LIST_ROW / 2
        if k == 1 then                          -- the next one
            Draw.rect(x, y, LIST_W, LIST_ROW, shade(LIGHT, 0.6))
            Draw.rect(x, y, 3, LIST_ROW, shade(PINK, 1))
        end
        if i == 0 then
            put("+" .. (#list - LIST_MOST + 1) .. " more", cy, LIST_SMALL, SOFT, false, false, ICON + 6)
            continue
        end
        local p = list[i]
        local n = math.abs(p[3])
        local c = colourOf(i)
        if not mapIcon(i, x + 9, cy - ICON / 2, ICON, a) then
            Draw.shape(if p[3] < 0 then "ring" else "circle", x + 9 + (ICON - DOT) / 2, cy - DOT / 2, DOT, DOT, { c[1], c[2], c[3], a })
        end
        local name = if i == #list then "End" else "Stop " .. (if n > 0 then n else i)
        if places[i] ~= nil and places[i] ~= "" then
            name = short((if i == #list then "" else (if n > 0 then n else i) .. ". ") .. places[i], LIST_W - 104, k == 1)
        end
        put(name, cy, LIST_SIZE, if k == 1 then WHITE else SOFT, k == 1, false, ICON + 6)
        if me ~= nil then
            local d = math.sqrt((p[1] - me[1]) ^ 2 + (p[2] - me[2]) ^ 2)
            put(metres(d), cy, LIST_SIZE, if k == 1 then WHITE else SOFT, k == 1, true)
        end
    end
    if places.keys ~= nil then
        local y = top + h - LIST_ROW - 1
        local cy = y + LIST_ROW / 2
        local at = x + 10
        Draw.rect(at, y - 1, LIST_W - 20, 1, shade(LIGHT, 0.9))
        local function word(t: string)
            Draw.text(t, at, cy - 0.7 * LIST_SMALL, { size = LIST_SMALL, face = "plain", color = shade(SOFT, 1), align = "left" })
            at += Draw.measure(t, LIST_SMALL, "plain") + 5
        end
        local function button(t: string)
            local w = math.max(17, Draw.measure(t, LIST_SMALL, "bold") + 9)
            Draw.round_rect(at, cy - 8, w, 16, 8, shade(LIGHT, 1))
            Draw.text(t, at + w / 2, cy - 0.7 * LIST_SMALL, { size = LIST_SMALL, face = "bold", color = shade(WHITE, 1), align = "center" })
            at += w + 5
        end
        local key, first, second = places.keys[1] or "", places.keys[2] or "", places.keys[3] or ""
        if key ~= "" then button(key) end
        if key ~= "" and first ~= "" then word("or") end
        if first ~= "" then button(first); word("+"); button(second) end
        local what = if places.driving then "Stop auto drive" else "Start auto drive"
        if at + Draw.measure(what, LIST_SMALL, "plain") > x + LIST_W - 10 then what = if places.driving then "Stop" else "Start" end      -- long names of keys
        put(what, cy, LIST_SMALL, if places.driving then PINK else WHITE, false, true)
    end
end)

UI.hud(function(dt: number)
    if popup == nil then return end
    age += dt
    if age >= SECONDS then
        popup = nil
        return
    end
    local a = math.clamp(math.min(age / FADE, (SECONDS - age) / FADE), 0, 1)
    local function shade(c: { number }, k: number?): { number }
        return { c[1], c[2], c[3], a * (k or 1) }
    end
    -- text with its capitals centred on cy
    local function put(t: string, x: number, cy: number, size: number, face: string, c: { number }, align: string)
        Draw.text(t, x, cy - 0.7 * size, { size = size, face = face, color = shade(c), align = align })
    end
    if not popup.rows then
        local w = math.max(Draw.measure(popup.title, SIZE, "bold"), Draw.measure(popup.note, SIZE, "plain")) + 6 * PAD
        local mid = Draw.width() / 2
        Draw.round_rect(mid - w / 2, TOP, w, 2 * PAD + 2 * ROW, 8, { 12, 12, 18, 0.85 * a })
        put(popup.title, mid, TOP + PAD + ROW / 2, SIZE, "bold", WHITE, "center")
        put(popup.note, mid, TOP + PAD + ROW * 1.5, SIZE, "plain", GREY, "center")
        return
    end
    local w = 0
    for _, c in ipairs(COLUMNS) do w += c end
    local x = (Draw.width() - w) / 2
    Draw.round_rect(x - PAD, TOP, w + 2 * PAD, 2 * PAD + 3 * ROW, 8, { 12, 12, 18, 0.85 * a })
    Draw.rect(x, TOP + PAD + ROW * (if popup.on then 1 else 2), w, ROW, shade(BLUE))
    local function line(cells: { string }, n: number, size: number, active: boolean)
        local right = x
        for i, t in ipairs(cells) do
            right += COLUMNS[i]
            put(t, if i == 1 then x + 10 else right - 10, TOP + PAD + ROW * (n + 0.5), size,
                if active then "bold" else "plain", if active then WHITE else GREY, if i == 1 then "left" else "right")
        end
    end
    line(popup.heads, 0, SMALL, false)
    line(popup.rows[1], 1, SIZE, popup.on)
    line(popup.rows[2], 2, SIZE, not popup.on)
end)

-- For the plugin's drive times: "x y in-a-vehicle wanted-level height", 4 times a second.
local function tellPlayer()
    local ped = call("PLAYER::PLAYER_PED_ID", "->h")
    if ped == nil then return end
    local ok, x, y, z = pcall(vise.native.call, "ENTITY::GET_ENTITY_COORDS", "h,b->v3", ped, true)      -- call gives two values at most
    if not ok or type(x) ~= "number" or type(y) ~= "number" or type(z) ~= "number" then return end
    me = { x, y }
    local car = call("PED::IS_PED_IN_ANY_VEHICLE", "h,b,b,b->b", ped, false, false, false) == true
    local wanted = call("PLAYER::GET_PLAYER_WANTED_LEVEL", "h->i32", ped)
    vise.events.emit("gps_tools:player", string.format("%.2f %.2f %d %d %.2f", x, y, if car then 1 else 0, if type(wanted) == "number" then wanted else 0, z))
end

-- Auto drive: the game's own, without its cinematic camera. It begins as soon as the car can and there is a route; it is the game that drives.
-- What is switched on here is always switched off again: at the end, when the player takes over, when the plugin falls silent, and when this script goes.
-- in lower case: that is how the game makes the number of a key
local BRAKES, BRAKE_HELD = { "input_veh_brake", "input_veh_car_brake" }, 0.7      -- a tap is the game's own "one speed down" (it has three), only holding it takes over
local HANDS = { "input_veh_handbrake", "input_veh_car_handbrake", "input_veh_exit", "input_veh_move_left_only", "input_veh_move_right_only" }
local HANDS_OURS = { "input_veh_exit", "input_veh_move_left_only", "input_veh_move_right_only" }      -- while we pull the handbrake ourselves
local DRIVE_START, DRIVE_HINT, DRIVE_LOST, DRIVE_SILENT, DRIVE_HANDS = 30, 4, 4, 2, 1      -- seconds: to begin (the game often waits until the car has moved a little); until we say so; without driving; without word from the plugin; before the keys count
local driving, driveAge, driveIdle, driveHeard, driveBegun, driveBrake, driveHinted = false, 0, 0, 0, false, 0, false
local function anyDown(names: { string }): string?      -- which one
    for _, k in ipairs(names) do
        if call("PAD::IS_CONTROL_PRESSED", "i32,u32->b", 0, vise.joaat(k)) == true then return k end
    end
    return nil
end
local street = { rough = nil, push = 1.7, raw = {}, age = 9, never = false, wait = 0, rest = 0 } :: any      -- the route line as the plugin sent it, seconds ago; whether our controls do not work
local function tell(note: string)
    if note == "Off" and popup ~= nil and popup.title == "Arrived" then return end      -- how far it was says more, and that it stands still can be seen
    popup, age = { title = if street.rough then "Yeet mode" else "Auto drive", note = note }, if popup ~= nil then math.min(age, FADE) else 0
end
local function inCar(): boolean
    local ped = call("PLAYER::PLAYER_PED_ID", "->h")
    return ped ~= nil and call("PED::IS_PED_IN_ANY_VEHICLE", "h,b,b,b->b", ped, false, false, false) == true
end
local demoEmpty = false                     -- and without traffic: asked for every frame, so it is over as soon as nobody asks
local demoFast, demoReal, demoFastWait = false, false, 0      -- the demo run drives faster than the law allows
local EMPTY = { "VEHICLE::SET_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME", "VEHICLE::SET_RANDOM_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME", "PED::SET_PED_DENSITY_MULTIPLIER_THIS_FRAME" }
local DEMO_SPEED, DEMO_START = 30, 25       -- metres a second; seconds to pick up again after a jump
local driveFast = false                     -- the plugin makes it fast, here it only gets more time to pick up again
-- Overtaking, for fast auto drive: the game's driver waits behind a car that stands still or crawls. When there is a lane free beside it, ours or
-- the oncoming one, long enough to get past and back in, we drive that bit and hand the wheel back to the game.
local PASS_LANE, PASS_SPEED, PASS_FAR, PASS_SEEN = 3.6, 22, 160, 200      -- metres to the side, metres a second, how far ahead there must be room again; how far we see the other cars
local PASS_SPACE = 8                     -- metres to a standing car in front while we wait for a gap: room to turn out
local PASS_MOVING = 22                   -- metres a second: faster ones we just follow
local PASS_ROOM = 14                     -- metres past a car before we go back in front of it
local PASS_STEER, PASS_ROAD = 0x44080A32, 0x44080A3E     -- while turning out it does not wait for the cars it goes round; it always looks out for people
local passTurn = 0                       -- and then: 1 to the left, -1 to the right, 0 not known
local passRoom = 0                       -- how many metres the route goes on straight, says the plugin
local cross = nil :: any                  -- while we drive in the city, see below
street.dev = false      -- Dev mode, from "gps_tools:dev"
function street.log(text: string) if street.dev then vise.log(text) end end      -- places and drives are only written down in Dev mode
function street.mood(rough: boolean)
    if rough == street.rough then return end
    local push = if rough then street.push else 1
    street.rough, street.PASS_PUSH = rough, push                -- how hard our own bits are driven
    street.pull = if rough then 5.2 else 3.5                    -- metres a second a second: what we count on while we pass
    street.HIGH_TOP = 45 * push                                 -- metres a second on a highway
    street.HIGH_GRIP = (if rough then 6.2 else 5.5) * push      -- to the side in a bend there
    street.HIGH_SLIDE = 7 * push                                -- the same with room around us: then it may slide a little
    street.HARD = if rough then 31 else 22                      -- slower than this in every lane, then it may go over the hard shoulder
    street.HARD_TOP = if rough then 36 else 24                  -- as fast as we go there at most
    street.TURN_GRIP = if rough then 12.5 else 7.5               -- metres a second a second to the side in the city
    street.TURN_BRAKE = if rough then 7 else 6                  -- and in braking
    street.YIELD = if rough then 9 else 6                      -- and in braking for others: the car itself does 17
    street.STREET_TOP = (if rough then 18 else 14) * push       -- metres a second on a straight street
    street.STREET_PASS = (if rough then 22 else 18) * push      -- and beside somebody
    if rough or street.told then street.told = true street.log("gps_tools: " .. (if rough then "Yeet mode" else "normal driving")) end
end
local high = nil :: any                   -- while we drive the highway, see below
local pass, passWait, passSlow, passRest, passBack = nil :: any, 0, 0, 0, nil :: number?
local passHeld = nil :: any              -- the car while we keep it standing
local function passLoose()
    if passHeld ~= nil and vise.native.handle_valid(passHeld) then call("VEHICLE::STOP_BRINGING_VEHICLE_TO_HALT", "h->", passHeld) end
    passHeld = nil
end
local function passEnd(ped: any)         -- our order has to go, or it stays in the way of the game's own driving
    if pass == nil then return end
    pass = nil
    call("TASK::CLEAR_PED_TASKS", "h->", ped)
    passRest = 1
end
-- Auto drive ended by itself: to a standstill, or the car rolls off the road with nobody at the wheel. Any driving key and it is the player's at once.
local PEDALS = { "input_veh_accelerate", "input_veh_car_accelerate", "input_veh_brake", "input_veh_car_brake" }
local haltCar, haltFor = nil :: any, 0
local function haltNow()
    local ped = call("PLAYER::PLAYER_PED_ID", "->h")
    local car = if ped ~= nil and inCar() then call("PED::GET_VEHICLE_PED_IS_USING", "h,b->h", ped, false) else nil
    if car == nil or not vise.native.handle_valid(car) then return end
    local speed = call("ENTITY::GET_ENTITY_SPEED", "h->f32", car) or 0
    if speed < 1 then return end
    call("VEHICLE::BRING_VEHICLE_TO_HALT", "h,f32,i32,b,b->", car, math.max(3, speed * speed / (14 * street.PASS_PUSH)), 1, false, false)      -- braking firmly, as a driver would
    haltCar, haltFor = car, 6
end
local function haltTick(dt: number)
    if haltCar == nil then return end
    haltFor -= dt
    local ours = street.roll ~= nil
    local pedal = if haltFor > 5.3 then (if ours then nil else anyDown(BRAKES)) else anyDown(if ours then { "input_veh_accelerate", "input_veh_car_accelerate" } else PEDALS)      -- at first the gas is still our own
    if haltFor > 0 and pedal == nil and anyDown(if haltFor > 5.3 then HANDS_OURS else HANDS) == nil then
        if ours and not street.rollOut(haltCar, dt) then street.roll = nil end
        return
    end
    street.roll = nil
    if haltFor > 0 and vise.native.handle_valid(haltCar) then call("VEHICLE::STOP_BRINGING_VEHICLE_TO_HALT", "h->", haltCar) end
    haltCar = nil
end
local function driveStop(note: string?, why: string?)
    demoFast, demoReal, demoEmpty, driveFast = false, false, false, false
    if not driving then return end
    driving, passBack, passSlow = false, nil, 0
    street.round, street.twoAt = nil, nil
    passLoose()
    street.roll = if cross ~= nil and cross.line ~= nil and cross.back == nil then { line = cross.line, now = cross.now, turn = cross.turn or 0 } else nil
    if high ~= nil or cross ~= nil then high = nil; cross = nil; call("TASK::CLEAR_PED_TASKS", "h->", call("PLAYER::PLAYER_PED_ID", "->h")) end
    if pass ~= nil then passEnd(call("PLAYER::PLAYER_PED_ID", "->h")) end
    if driveBegun and (note == nil or note == "Off" or why == "the game ended it") then haltNow() end
    street.marks, street.tarred = nil, nil
    street.log(string.format("gps_tools: auto drive stops: %s, %s after %.0f s", why or note or "?", if driveBegun then "driving" else "not begun", driveAge))
    call("PLAYER::_CLEAR_PLAYER_BEHAVIOUR_OVERRIDE_CAMERA", "->")
    call("PLAYER::_SET_PLAYER_AUTOPILOT_DISABLED", "b,b->", false, true)      -- not forbidden, but stop now
    if note ~= nil then tell(note) end
    vise.events.emit("gps_tools:driven", "0")
end
local driveListener = vise.events.on("gps_tools:drive", function(p: any)
    local how = plain(p)
    local room, turn = string.match(how, "^2 (%d+) ?(%-?%d*)$")
    passRoom, passTurn = tonumber(room) or 0, tonumber(turn) or 0
    how = string.sub(how, 1, 1)
    if how ~= "1" and how ~= "2" then
        driveStop("Off")
        return
    end
    driveHeard = 0
    driveFast = how == "2"
    if driving then return end
    if not inCar() then
        tell("Get in a car first, then choose it on the map again")
        vise.events.emit("gps_tools:driven", "0")
        return
    end
    if haltCar ~= nil then call("VEHICLE::STOP_BRINGING_VEHICLE_TO_HALT", "h->", haltCar); haltCar = nil end
    driving, driveAge, driveIdle, driveBegun, driveBrake, driveHinted = true, 0, 0, false, 0, false
    street.car, street.rolls = nil, 0
    if not pcall(vise.native.call, "PLAYER::_SET_PLAYER_BEHAVIOUR_OVERRIDE_CAMERA", "->") then
        driveStop("This version of the game does not have it")
    end
end)
-- Every other car from 30 m behind to 200 m ahead: metres ahead, metres to the left, metres a second our way. nil: not known.
local function vec(name: string, sig: string, ...): (any, any, any)
    local ok, x, y, z = pcall(vise.native.call, name, sig, ...)
    if not ok or x == nil then return nil, nil, nil end
    if type(x) ~= "number" then return x.x, x.y, x.z end
    return x, y, z
end
local sizes = {} :: any
local function sizeOf(h: any): (number, number, number)      -- half its length and half its width; an ordinary car when it is not known. And how far its middle lies before its own zero point
    local model = call("ENTITY::GET_ENTITY_MODEL", "h->u64", h)
    if model == nil then return 2.4, 1, 0 end
    local known = sizes[tostring(model)]
    if known == nil then
        local low, high = buffer.create(16), buffer.create(16)
        local ok = pcall(vise.native.call, "MISC::GET_MODEL_DIMENSIONS", "u64,buf,buf->", model, low, high)
        local wide, long = buffer.readf32(high, 0) - buffer.readf32(low, 0), buffer.readf32(high, 4) - buffer.readf32(low, 4)
        known = if ok and long > 1 and long < 120 and wide > 0.5 and wide < 120 then { long / 2, wide / 2, (buffer.readf32(high, 4) + buffer.readf32(low, 4)) / 2 } else { 2.4, 1, 0 }
        sizes[tostring(model)] = known
    end
    return known[1], known[2], known[3]
end
-- Yeet mode, held up for a moment: for three seconds whoever comes in the way becomes as good as air for our car, and for ours only. Measured in the game: asked for one frame it does nothing, so that one car stays air for ours until the game takes it away; it is let be then as well.
street.ghosts, street.through, street.held = {}, 0, 0
function street.air(h: any)
    local k = tostring(h)
    if street.ghosts[k] == nil then street.ghosts[k] = h; street.aired = (street.aired or 0) + 1 end
end
-- Yeet mode, not sure whether somebody will be in the way: at the last moment before we would brake for them, that one is air for us and we keep our speed. No failure, so counted apart
street.GHOST, street.PATIENCE, street.sure = 1, 0, 0      -- through others. 3: whoever slows us down, after so many seconds behind them; 2: only when not sure; 1: only when really stuck, below; 0: never
street.STUCK = 5      -- with 1: so many seconds standing still, and only then nothing is solid for a moment
function street.waits(v: number): number return if v < 4 then math.min(street.PATIENCE, 0.3) else street.PATIENCE end      -- hardly any patience when it nearly stands still
function street.doubt(v: number, fit: number): boolean return street.rough and street.GHOST >= 2 and fit < math.max(v - 0.5, 6) end
function street.pass(h: any, why: string, v: number)
    local k = tostring(h)
    if street.ghosts[k] ~= nil then return end
    street.ghosts[k] = h; street.sure += 1
    street.log(string.format("gps_tools: Yeet mode: not sure, %s: through it at %.1f m/s, %d so far", why, v, street.sure))
end
-- What such a car carries, and who is in it, is a thing of its own for the game: a load on the back stopped us dead inside a car that did let us through. Asked once is enough
street.loads, street.loaded = {}, 0
function street.load(car: any, k: string, x: number, y: number, z: number)
    if street.loads[k] ~= nil then return end
    if street.loaded > 400 then street.loads, street.loaded = {}, 0 end
    street.loads[k] = true; street.loaded += 1
    local me = call("PLAYER::PLAYER_PED_ID", "->h")
    for kind, from in { "MISC::_GET_PED_FROM_INDEXED_ITEM", "", "MISC::_GET_OBJECT_FROM_INDEXED_ITEM" } do
        local set = if from ~= "" then call("ITEMSETS::CREATE_ITEMSET", "b->i32", true) else nil
        if type(set) == "number" and set ~= 0 and set ~= -1 then
            call("ENTITY::_GET_ENTITIES_NEAR_POINT", "v3,f32,i32,i32->i32", x, y, z, 3.2, set, kind)
            for i = 0, math.min(call("ITEMSETS::GET_ITEMSET_SIZE", "i32->i32", set) or 0, 40) - 1 do
                local item = call("ITEMSETS::GET_INDEXED_ITEM_IN_ITEMSET", "i32,i32->i32", i, set)
                local h = if item ~= nil then call(from, "i32->h", item) else nil
                if h ~= nil and h ~= me and vise.native.handle_valid(h) then call("ENTITY::SET_ENTITY_NO_COLLISION_ENTITY", "h,h,b->", h, car, false) end
            end
            call("ITEMSETS::DESTROY_ITEMSET", "i32->", set)
        end
    end
end
-- A probe hit something: is it only an animal, dead or alive? Then it does not count: the user wants no reaction to them (2026-12-28). at: where it hit, side: which way that surface looks.
-- First whether the world itself is there as well: a wall behind the animal stays a wall
street.beasts = {}
function street.beast(own: any, at: buffer, side: buffer): boolean
    local x, y, z = buffer.readf32(at, 0), buffer.readf32(at, 4), buffer.readf32(at, 8)
    if x == 0 and y == 0 then return false end
    local k = string.format("%d %d", x // 2, y // 2)
    local known = street.beasts[k]
    if known ~= nil and math.abs((street.now or 0) - known[1]) < 2 then return known[2] end
    if known == nil then
        street.beastN = (street.beastN or 0) + 1
        if street.beastN > 200 then street.beasts, street.beastN = {}, 1 end
    end
    local is = false
    local set = call("ITEMSETS::CREATE_ITEMSET", "b->i32", true)
    if type(set) == "number" and set ~= 0 and set ~= -1 then
        call("ENTITY::_GET_ENTITIES_NEAR_POINT", "v3,f32,i32,i32->i32", x, y, z, 2.2, set, 1)
        for i = 0, math.min(call("ITEMSETS::GET_ITEMSET_SIZE", "i32->i32", set) or 0, 12) - 1 do
            local item = call("ITEMSETS::GET_INDEXED_ITEM_IN_ITEMSET", "i32,i32->i32", i, set)
            local h = if item ~= nil then call("MISC::_GET_PED_FROM_INDEXED_ITEM", "i32->h", item) else nil
            if h ~= nil and vise.native.handle_valid(h) and call("PED::IS_PED_HUMAN", "h->b", h) == false then is = true break end
        end
        call("ITEMSETS::DESTROY_ITEMSET", "i32->", set)
    end
    if is then
        local nx, ny, nz = buffer.readf32(side, 0), buffer.readf32(side, 4), buffer.readf32(side, 8)
        local id = call("SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE", "v3,v3,i32,h,i32->i32", x + nx * 0.4, y + ny * 0.4, z + nz * 0.4, x - nx * 0.4, y - ny * 0.4, z - nz * 0.4, 1, own, 4)
        if type(id) == "number" and id ~= 0 then
            local hit, a, b, c = buffer.create(4), buffer.create(16), buffer.create(16), buffer.create(16)
            if call("SHAPETEST::GET_SHAPE_TEST_RESULT", "i32,buf,buf,buf,buf,b->i32", id, hit, a, b, c, false) == 2 and buffer.readi32(hit, 0) ~= 0 then is = false end
        end
    end
    street.beasts[k] = { street.now or 0, is }
    if is and (known == nil or not known[2]) then street.log(string.format("gps_tools: an animal on the road at %.0f, %.0f: takes no notice of it", x, y)) end
    return is
end
-- Just put somewhere: for a few seconds nobody close by is solid for our car, until it is clear of them. A truck made inside another car shot off at 286 km/h and ended under water (2026-12-28)
function street.fresh(car: any, spot: any?) street.clear = { car = car, age = 0, spot = spot, n = 0 } end
function street.nearCars(own: any, x: number, y: number, z: number, far: number): any
    local out = {}
    local set = call("ITEMSETS::CREATE_ITEMSET", "b->i32", true)
    if type(set) ~= "number" or set == 0 or set == -1 then return out end
    call("ENTITY::_GET_ENTITIES_NEAR_POINT", "v3,f32,i32,i32->i32", x, y, z, far, set, 2)
    for i = 0, math.min(call("ITEMSETS::GET_ITEMSET_SIZE", "i32->i32", set) or 0, 60) - 1 do
        local item = call("ITEMSETS::GET_INDEXED_ITEM_IN_ITEMSET", "i32,i32->i32", i, set)
        local h = if item ~= nil then call("MISC::_GET_VEHICLE_FROM_INDEXED_ITEM", "i32->h", item) else nil
        if h ~= nil and h ~= own and vise.native.handle_valid(h) then
            local a, b, c = vec("ENTITY::GET_ENTITY_COORDS", "h,b->v3", h, true)
            if a ~= nil and math.abs(c - z) < 6 then
                local vx, vy = vec("ENTITY::GET_ENTITY_VELOCITY", "h->v3", h)
                table.insert(out, { h, a, b, vx or 0, vy or 0 })
            end
        end
    end
    call("ITEMSETS::DESTROY_ITEMSET", "i32->", set)
    return out
end
-- Is there a car at that place? Never with VEHICLE::GET_CLOSEST_VEHICLE: the game stumbled over it and stopped (2026-12-28 and 2026-12-29). One list serves all places within 30 m of where it was made
function street.looker(own: any): any
    local cars: any, cx, cy, cz = nil, 0, 0, 0
    return function(x: number, y: number, z: number, room: number): boolean
        if cars == nil or (x - cx) ^ 2 + (y - cy) ^ 2 > 900 or math.abs(z - cz) > 3 then cars, cx, cy, cz = street.nearCars(own, x, y, z, 42), x, y, z end
        for _, q in cars do if (q[2] - x) ^ 2 + (q[3] - y) ^ 2 < room * room then return true end end
        return false
    end
end
function street.clearing(dt: number)
    local c = street.clear
    if c == nil then return end
    c.age += dt
    local x, y, z = nil, nil, nil
    if vise.native.handle_valid(c.car) then x, y, z = vec("ENTITY::GET_ENTITY_COORDS", "h,b->v3", c.car, true) end
    if x == nil or c.age > 10 then street.clear = nil return end
    local v = call("ENTITY::GET_ENTITY_SPEED", "h->f32", c.car) or 0
    if c.spot ~= nil and c.age < 4 and v > 14 and not driveBegun and (c.back or 0) < 3 then      -- shot away all the same: back to its place, at rest
        c.back = (c.back or 0) + 1
        local s = c.spot
        call("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", "h,v3,b,b,b,f32->", c.car, s[1], s[2], s[3] + 0.3, false, false, false, 0)
        call("ENTITY::SET_ENTITY_HEADING", "h,f32->", c.car, s[4])
        call("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", "h,b,i32,b->b", c.car, true, 0, true)
        call("VEHICLE::SET_VEHICLE_FORWARD_SPEED", "h,f32,b->", c.car, 0, false)
        street.log(string.format("gps_tools: shot away at %.0f m/s after it was made: put back", v))
        x, y, z = s[1], s[2], s[3]
    end
    local near = 99
    for _, q in street.nearCars(c.car, x, y, z, 12) do
        local d = math.sqrt((q[2] - x) ^ 2 + (q[3] - y) ^ 2)
        near = math.min(near, d)
        if d < 10 then
            if street.ghosts[tostring(q[1])] == nil then street.ghosts[tostring(q[1])] = q[1]; c.n += 1 end
            call("ENTITY::SET_ENTITY_NO_COLLISION_ENTITY", "h,h,b->", q[1], c.car, false)
            if d < 6 then call("ENTITY::SET_ENTITY_NO_COLLISION_ENTITY", "h,h,b->", c.car, q[1], false) end
        end
    end
    if c.age > 3 and near > 6 then
        if c.n > 0 then street.log(string.format("gps_tools: clear of the others after %.1f s, %d were not solid", c.age, c.n)) end
        street.clear = nil
    end
end
-- In the water, and not getting out of it: to the road, before we drown in it
function street.water(dt: number)
    if not (street.rough and driving) then street.wet = 0 return end
    street.wetLook = (street.wetLook or 0) - dt
    if street.wetLook > 0 then return end
    street.wetLook = 0.5
    local ped = call("PLAYER::PLAYER_PED_ID", "->h")
    local car = if ped ~= nil and inCar() then call("PED::GET_VEHICLE_PED_IS_USING", "h,b->h", ped, false) else nil
    if car == nil or call("ENTITY::IS_ENTITY_IN_WATER", "h->b", car) ~= true or (call("ENTITY::GET_ENTITY_SPEED", "h->f32", car) or 0) > 5 then street.wet = 0 return end
    street.wet = (street.wet or 0) + 0.5
    if street.wet < 2 then return end
    street.wet = -4
    local x, y, z = vec("ENTITY::GET_ENTITY_COORDS", "h,b->v3", car, true)
    if x ~= nil and street.toRoad(car, x, y, z, 25) then
        street.log(string.format("gps_tools: in the water at %.0f, %.0f: back to the road", x, y))
        if cross ~= nil then street.ends(ped, "in the water", 8, 0.1) end
    end
end
function street.ghost(dt: number)
    if next(street.ghosts) == nil and not (street.rough and driving and driveBegun and (cross ~= nil or high ~= nil)) then street.held, street.through = 0, 0 return end
    local ped = call("PLAYER::PLAYER_PED_ID", "->h")
    local car = if ped ~= nil and inCar() then call("PED::GET_VEHICLE_PED_IS_USING", "h,b->h", ped, false) else nil
    if car == nil or not vise.native.handle_valid(car) then street.ghosts, street.through, street.held = {}, 0, 0 return end
    street.through -= dt
    street.clock = (street.clock or 0) + dt
    street.again = math.max(0, (street.again or 0) - dt)
    if street.through <= 0 and street.aired ~= nil then
        street.log(string.format("gps_tools: Yeet mode: held up, drove through %d", street.aired))
        street.aired = nil
    end
    local x, y, z = vec("ENTITY::GET_ENTITY_COORDS", "h,b->v3", car, true)
    local near, first = 144, nil :: any
    for k, h in street.ghosts do      -- forgotten once it is far away
        local ox, oy, oz = nil, nil, nil
        if vise.native.handle_valid(h) then ox, oy, oz = vec("ENTITY::GET_ENTITY_COORDS", "h,b->v3", h, true) end
        if ox == nil or x == nil or (street.through <= 0 and (ox - x) ^ 2 + (oy - y) ^ 2 > 22500) then street.ghosts[k] = nil
        else call("ENTITY::SET_ENTITY_NO_COLLISION_ENTITY", "h,h,b->", h, car, false)
            local d = (ox - x) ^ 2 + (oy - y) ^ 2
            if d < near then near, first = d, h end
            if d < 900 then street.load(car, k .. (if d < 49 then "near" else ""), ox, oy, oz) end      -- once from afar, once from close by
        end      -- them first: a car remembers only one it lets through, so each of them remembers us (ours first: with two in a row both were shoved 15 m)
    end
    if first ~= nil then call("ENTITY::SET_ENTITY_NO_COLLISION_ENTITY", "h,h,b->", car, first, false) end      -- and the nearest from our side as well: a few stay solid otherwise
    local v = call("ENTITY::GET_ENTITY_SPEED", "h->f32", car) or 0
    local c = cross
    street.stiff = if first ~= nil and near < 36 and v < 2 and c ~= nil and c.back == nil and c.go > 3 then (street.stiff or 0) + dt else 0
    if street.stiff > 0.5 and (street.stiffTold or -99) < (street.clock or 0) - 3 then
        street.stiffTold = (street.clock or 0)
        local touch = call("ENTITY::IS_ENTITY_TOUCHING_ENTITY", "h,h->b", car, first)
        street.log(string.format("gps_tools: Yeet mode: still solid at %.0f, %.0f: %.1f m, model %s, touches %s, attached %s", x or 0, y or 0, math.sqrt(near), tostring(call("ENTITY::GET_ENTITY_MODEL", "h->u64", first)), tostring(touch), tostring(call("ENTITY::IS_ENTITY_ATTACHED", "h->b", first))))
    end
    street.held = if street.through <= 0 and c ~= nil and v < 1.5 and c.back == nil and (c.over == nil or v < 0.7) and c.why ~= nil and c.why ~= "the bridge is open" then street.held + dt elseif street.through <= 0 and c == nil and high ~= nil and high.age > 3 and v < 3 then street.held + dt else 0
    if street.GHOST == 1 then      -- a bit back and forth is still stuck
        street.stuck = if street.through > 0 or v > 3 or (c ~= nil and c.why == "the bridge is open") then 0 elseif v < 1.5 or (c ~= nil and c.back ~= nil) then (street.stuck or 0) + dt else street.stuck or 0
        street.held = 0
        if street.stuck > (if street.again > 0 then 2 else street.STUCK) and x ~= nil then
            street.held = 99; street.stuck = 0
            local fx, fy = vec("ENTITY::GET_ENTITY_FORWARD_VECTOR", "h->v3", car)
            for _, on in { 0, 3 } do street.load(car, string.format("stuck%.0f %d", street.clock or 0, on), x + (fx or 0) * on, y + (fy or 0) * on, z or 0) end
        end
    end
    if street.GHOST >= 1 and street.held > (if street.again ~= nil and street.again > 0 then 0.2 else 1) then      -- still in the same queue: at once
        street.again = 8
        street.held, street.through = 0, 3
        street.log(string.format("gps_tools: Yeet mode: held up at %.0f, %.0f, through it: %s", x or 0, y or 0, if c ~= nil then tostring(c.why) else "on the highway"))
    end
end
-- Is it on our own road, or on one above or below it? Our road is followed over the ground from where we are; nil: not known there. Compared with our own height alone,
-- far ahead up to 19 m of difference had to pass for a hill, and so did the traffic on and under an overpass (the player, 2026-12-28)
function street.levels(px: number, py: number, pz: number, steep: number): any
    local line = if cross ~= nil then cross.line else nil
    if (line == nil and high == nil) or street.onWay == nil then return nil end
    local s0, o0 = street.onWay(px, py, line)
    if math.abs(o0) > 14 then return nil end
    local known, was, on, slope, missed = { [0] = pz }, pz, 0, steep, 0      -- each 8 m
    local groundAt = street.groundAt
    local first = groundAt(px, py, pz)
    local up = if first ~= nil and pz - first < 2 then pz - first else 0.5
    return function(x: number, y: number, z: number): boolean?
        local s, o = street.onWay(x, y, line)
        local d = s - s0
        if d < 0 or d > 330 or math.abs(o) > 40 then return nil end
        local want = math.floor(d / 8 + 0.5)
        while on < want and missed < 3 do
            on += 1
            local wx, wy = street.wayAt(s0 + on * 8, 0, line)
            local guess = was + slope * 8
            local g = groundAt(wx, wy, guess - up + 0.5)
            if g ~= nil and math.abs(g + up - guess) < 2.5 then
                slope = math.clamp((slope + (g + up - was) / 8) / 2, -0.3, 0.3)
                was = g + up; missed = 0
            else was = guess; missed += 1 end      -- a hole, or not loaded yet
            known[on] = if missed == 0 then was else nil
        end
        local at = known[want]
        return if at == nil then nil else math.abs(z - at) < 3 + 0.02 * math.max(0, d - 150) + 0.05 * math.max(0, math.abs(o) - 6)
    end
end
local function carsAround(own: any, reach: number?): any      -- from 30 m behind us to so many metres ahead
    local px, py, pz = vec("ENTITY::GET_ENTITY_COORDS", "h,b->v3", own, true)
    local fx, fy, fz = vec("ENTITY::GET_ENTITY_FORWARD_VECTOR", "h->v3", own)
    if px == nil or fx == nil then return nil end
    local l = math.sqrt(fx * fx + fy * fy)
    if l < 0.5 then return nil end
    fx /= l; fy /= l
    local steep = math.clamp((fz or 0) / l, -0.3, 0.3)      -- the slope we are on: down a hill the ones further on are much lower, and still on our road (2026-12-28)
    local set = call("ITEMSETS::CREATE_ITEMSET", "b->i32", true)
    if type(set) ~= "number" or set == 0 or set == -1 then return nil end
    local out = {}
    local level = street.levels(px, py, pz, steep)
    local mid = ((reach or 200) - 30) / 2
    call("ENTITY::_GET_ENTITIES_NEAR_POINT", "v3,f32,i32,i32->i32", px + fx * mid, py + fy * mid, pz, mid + 30, set, 2)
    for i = 0, math.min(call("ITEMSETS::GET_ITEMSET_SIZE", "i32->i32", set) or 0, if reach ~= nil then 300 else 160) - 1 do
        local item = call("ITEMSETS::GET_INDEXED_ITEM_IN_ITEMSET", "i32,i32->i32", i, set)
        local h = if item ~= nil then call("MISC::_GET_VEHICLE_FROM_INDEXED_ITEM", "i32->h", item) else nil
        if h ~= nil and vise.native.handle_valid(h) and h ~= own then
            local x, y, z = vec("ENTITY::GET_ENTITY_COORDS", "h,b->v3", h, true)
            local high_ = if x ~= nil and reach ~= nil then 4 + math.max(0, math.sqrt((x - px) ^ 2 + (y - py) ^ 2) - 60) * (if street.rough and street.isTwoWay() then 0.11 else 0.03) else 4      -- far off, a slope counts as well
            local vx, vy = nil, nil
            local onHill = false
            if x ~= nil and math.abs(steep) > 0.03 then
                local on = (x - px) * fx + (y - py) * fy
                onHill = on > 0 and math.abs(z - pz - steep * on) < 4 + 0.03 * on
            end
            local near = x ~= nil and (onHill or math.abs(z - pz) < high_)
            if x ~= nil and level ~= nil and math.abs(z - pz) > 2.5 and math.abs(z - pz) < 40 then
                local ours = level(x, y, z)
                if ours == false and near and street.dev and (street.levelTold or -9) < (street.now or 0) - 5 then
                    street.levelTold = street.now or 0
                    street.log(string.format("gps_tools: not on our road: one %.1f m %s us, %.0f m off, at %.0f, %.0f", math.abs(z - pz), if z > pz then "above" else "below", math.sqrt((x - px) ^ 2 + (y - py) ^ 2), x, y))
                end
                if ours ~= nil then near = ours end
            end
            if x ~= nil and (near or (math.abs(z - pz) < 12 and sizeOf(h) > 11)) then vx, vy = vec("ENTITY::GET_ENTITY_FORWARD_VECTOR", "h->v3", h) end
            if vx ~= nil and (street.through > 0 or street.ghosts[tostring(h)] ~= nil) then
                local dx, dy = x - px, y - py
                local ahead, left = dx * fx + dy * fy, dy * fx - dx * fy
                if street.through > 0 and ahead > -4 and math.abs(left) < 4 and (ahead < 18 or (ahead < 45 and (call("ENTITY::GET_ENTITY_SPEED", "h->f32", h) or 0) < 2)) then street.air(h) end      -- of a standing queue all of it
                if street.ghosts[tostring(h)] ~= nil then vx = nil end
            end
            if vx ~= nil then
                local _, _, before = sizeOf(h)
                x += vx * before; y += vy * before
                local dx, dy, way = x - px, y - py, vx * fx + vy * fy
                local going = call("ENTITY::GET_ENTITY_SPEED", "h->f32", h) or 0
                table.insert(out, { car = h, x = x, y = y, vx = vx * going, vy = vy * going, ahead = dx * fx + dy * fy, left = dy * fx - dx * fy, way = way, speed = way * going, across = (vy * fx - vx * fy) * going, hx = vx, hy = vy })
            end
        end
    end
    call("ITEMSETS::DESTROY_ITEMSET", "i32->", set)
    return out
end
local function halfLength(h: any): number      -- from the middle to the bumper; a car when it is not known
    local model = call("ENTITY::GET_ENTITY_MODEL", "h->u64", h)
    local low, high = buffer.create(16), buffer.create(16)
    if model == nil or not pcall(vise.native.call, "MISC::GET_MODEL_DIMENSIONS", "u64,buf,buf->", model, low, high) then return 2.4 end
    local l = (buffer.readf32(high, 4) - buffer.readf32(low, 4)) / 2
    return if l > 1 and l < 12 then l else 2.4
end
local function passGo(ped: any, car: any, x: number, y: number, z: number, speed: number, style: number)
    call("TASK::TASK_VEHICLE_DRIVE_STRAIGHT_TO_POINT", "h,h,v3,f32,f32,u32,b->", ped, car, x, y, z, speed, 2, style, false)
end
local function passAt(p: any, ahead: number, left: number): (number, number, number)
    if p.line ~= nil then      -- along the line of a road that bends
        local q = p.line[math.clamp(math.floor((p.s + ahead) / 2) + 1, 1, #p.line)]
        local x, y = street.wayAt(p.s + ahead, left, p.line)
        return x, y, q[3] + 0.5
    end
    return p.x + p.fx * ahead - p.fy * left, p.y + p.fy * ahead + p.fx * left, p.z
end
local function passOut(ped: any, car: any, sharp: boolean, speed: number)      -- the points lie far beyond the turn: it brakes for one it reaches
    local x, y, z = passAt(pass, if sharp then 20 else 20 + speed * 2, pass.side * (if sharp then 3.6 else 1.5))
    passGo(ped, car, x, y, z, if sharp then 10 else math.max(18, speed + 4), PASS_STEER)
end
-- Who is that on foot? No braking for animals: the user wants it so (2026-12-28). Only when the game says for sure that it is no person
function street.person(item: any): any
    local h = if item ~= nil then call("MISC::_GET_PED_FROM_INDEXED_ITEM", "i32->h", item) else nil
    if h ~= nil and vise.native.handle_valid(h) and call("PED::IS_PED_HUMAN", "h->b", h) == false then return nil end
    return h
end
-- Somebody on foot in our way, up to that far ahead?
local function peopleAhead(own: any, far: number): boolean
    local px, py, pz = vec("ENTITY::GET_ENTITY_COORDS", "h,b->v3", own, true)
    local fx, fy = vec("ENTITY::GET_ENTITY_FORWARD_VECTOR", "h->v3", own)
    local set = if px ~= nil and fx ~= nil then call("ITEMSETS::CREATE_ITEMSET", "b->i32", true) else nil
    if type(set) ~= "number" or set == 0 or set == -1 then return true end      -- not known: then as if there is
    local found = false
    call("ENTITY::_GET_ENTITIES_NEAR_POINT", "v3,f32,i32,i32->i32", px + fx * far / 2, py + fy * far / 2, pz, far / 2 + 4, set, 1)
    for i = 0, math.min(call("ITEMSETS::GET_ITEMSET_SIZE", "i32->i32", set) or 0, 96) - 1 do
        local item = call("ITEMSETS::GET_INDEXED_ITEM_IN_ITEMSET", "i32,i32->i32", i, set)
        local h = street.person(item)
        if h ~= nil and vise.native.handle_valid(h) and call("PED::IS_PED_IN_ANY_VEHICLE", "h,b,b,b->b", h, false, false, false) ~= true then
            local x, y, z = vec("ENTITY::GET_ENTITY_COORDS", "h,b->v3", h, true)
            if x ~= nil and math.abs(z - pz) < 4 then
                local dx, dy = x - px, y - py
                local ahead, left = dx * fx + dy * fy, dy * fx - dx * fy
                if ahead > 0 and ahead < far and math.abs(left) < 4 then found = true break end
            end
        end
    end
    call("ITEMSETS::DESTROY_ITEMSET", "i32->", set)
    return found
end
-- A car in the way, or one that will cross: in it now or within two seconds
local function carsCross(near: any, far: number): boolean
    for _, c in near do
        if c.ahead > -3 and c.ahead < far and math.abs(c.left) < 2.4 then return true end
        if c.ahead > -3 and c.ahead < far + 5 and math.abs(c.way) < 0.8 and math.abs(c.left) < 22 and (call("ENTITY::GET_ENTITY_SPEED", "h->f32", c.car) or 0) > 1 then return true end
    end
    return false
end
-- The height of the ground there; nil: not known
local function groundAt(x: number, y: number, z: number): number?
    local out, normal = buffer.create(16), buffer.create(16)
    if call("MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD", "v3,buf,buf->b", x, y, z + 2, out, normal) ~= true then return nil end
    return buffer.readf32(out, 0)
end
-- Something fixed or lying there on the way over to that side and along it, up to so far ahead? Barriers, poles, walls; not cars or people. Where, or nil
local function wayBlocked(p: any, own: any, side: number, far: number, more: number?): number?
    local out = math.min(12, far)
    local legs = { { 3, 0, out, side } }
    local step = if p.line ~= nil then 10 else 18
    for d = out, far - 1, step do table.insert(legs, { d, side, math.min(d + step, far), side }) end
    for _, leg in legs do
        for _, edge in { -0.95 - (if side < 0 then more or 0 else 0), 0.95 + (if side > 0 then more or 0 else 0) } do
            local x1, y1, z1 = passAt(p, leg[1], leg[2] + edge)
            local x2, y2, z2 = passAt(p, leg[3], leg[4] + edge)
            z1, z2 = groundAt(x1, y1, z1) or z1 - 0.5, groundAt(x2, y2, z2) or z2 - 0.5
            local id = call("SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE", "v3,v3,i32,h,i32->i32", x1, y1, z1 + 0.5, x2, y2, z2 + 0.5, 17, own, 4)
            if type(id) == "number" and id ~= 0 then
                local hit, a, b, c = buffer.create(4), buffer.create(16), buffer.create(16), buffer.create(16)
                if call("SHAPETEST::GET_SHAPE_TEST_RESULT", "i32,buf,buf,buf,buf,b->i32", id, hit, a, b, c, false) == 2 and buffer.readi32(hit, 0) ~= 0 and not street.beast(own, a, b) then return leg[1] end
            end
        end
    end
    return nil
end
-- Paint, not a kerb: as high as our own lane, and with road again beyond it
local function islandFlat(p: any, ahead: number, side: number): boolean
    local x, y, z = passAt(p, ahead, side * 2)
    if call("PATH::IS_POINT_ON_ROAD", "v3->b", x, y, z) ~= true then return false end
    x, y, z = passAt(p, ahead, 0)
    local own = groundAt(x, y, z)
    for _, part in { 0.5, 1 } do
        x, y, z = passAt(p, ahead, side * part)
        local there = groundAt(x, y, z)
        if own == nil or there == nil or math.abs(there - own) > 0.11 then return false end
    end
    return true
end
local THROUGH = 40                       -- metres: past the crossing, and the game knows the way again
local passCrawl = 0
local passSaid = 0                       -- why it does not overtake, in the log: once in ten seconds
local function passStays(why: string): boolean
    if passSaid <= 0 then passSaid = 10; street.log("gps_tools: stays behind: " .. why) end
    return false
end
-- On the highway we drive all of it: the game's driver stays behind whoever is in front. The plugin sends the next 300 m of the route line while that is highway;
-- we follow it at a distance to the side, in the lane that gets us on fastest, left or right. All calm: a point two seconds ahead, half a lane a second.
local HIGH_SEE, HIGH_AHEAD = 300, 10     -- metres ahead we look for cars; seconds ahead that count in choosing a lane
local HIGH_LANE = 4      -- metres, as the game has them
local HIGH_BRAKE = 7      -- metres a second a second
local highWay, highAge = {} :: any, 9      -- x, y of the line, the first one beside the car
-- high.off: where we want to be beside the line; high.now: on our way there
-- The corners of the game's line rounded a little. Not more: over 45 m it lay 2 m further in on a ramp, along the barrier. For that we keep the piece behind the car.
local WAY_STEP = 10                       -- metres between the points of the line we follow
local HIGH_NARROW = 5.5                  -- the same on a ramp of one lane
local SLIDE_EASE, SLIDE_MUCH = 6, 12     -- degrees between where it points and where it goes: off the throttle; slower
local wayRaw, wayNew, wayLong = {} :: any, 0, 0      -- the line as the game has it; how many points were sent, and their metres
local function waySmooth(list: any): any
    local n = #list
    if n < 3 then return list end
    local at = { 0 }
    for i = 2, n do at[i] = at[i - 1] + math.sqrt((list[i][1] - list[i - 1][1]) ^ 2 + (list[i][2] - list[i - 1][2]) ^ 2) end
    local all, out, k = at[n], {}, 1
    local function spot(s: number): (number, number)
        while k > 1 and at[k] > s do k -= 1 end
        while k < n - 1 and at[k + 1] < s do k += 1 end
        local f = if at[k + 1] > at[k] then (s - at[k]) / (at[k + 1] - at[k]) else 0
        return list[k][1] + (list[k + 1][1] - list[k][1]) * f, list[k][2] + (list[k + 1][2] - list[k][2]) * f
    end
    for step = 0, math.floor(all / WAY_STEP) do
        local s = step * WAY_STEP
        local wide = math.min(12, s, all - s)
        local x, y, sum = 0, 0, 0
        for q = -4, 4 do
            local w = 5 - math.abs(q)
            local a, b = spot(s + q * wide / 4)
            x += a * w; y += b * w; sum += w
        end
        out[step + 1] = { x / sum, y / sum }
    end
    return out
end
-- A line measured once: metres up to each point, and of each piece its direction and length. Asked for thousands of times when we look for a way past; walking along the line each time took so long
-- that the game stopped the script for it (2026-12-27)
street.measured = setmetatable({}, { __mode = "k" })
-- The game stops a script that goes round more than 120000 loops in one frame, for good. So the loops are counted, and what is left of looking for a way past waits for the next time
street.work = 0
street.MOST = 60000
function street.tired(): boolean return street.work > street.MOST end
function street.sums(line: any): any
    local m = street.measured[line]
    if m ~= nil and m.n == #line and m.last == line[#line] and m.first == line[1] then return m end
    local at, ux, uy, long = { 0 }, {}, {}, {}
    for i = 1, #line - 1 do
        local dx, dy = line[i + 1][1] - line[i][1], line[i + 1][2] - line[i][2]
        local l = math.sqrt(dx * dx + dy * dy)
        long[i] = l
        if l > 0.1 then ux[i], uy[i], at[i + 1] = dx / l, dy / l, at[i] + l else ux[i], uy[i], at[i + 1] = 0, 0, at[i] end
    end
    m = { n = #line, first = line[1], last = line[#line], at = at, ux = ux, uy = uy, long = long }
    street.measured[line] = m
    return m
end
-- How far along the line and how far to its left a place is
local function onWay(x: number, y: number, line: any?): (number, number, number, number)
    local highWay = line or highWay
    local best, s, o, fx, fy = 1e9, 0, 0, 1, 0
    if #highWay < 2 then return s, o, fx, fy end
    local m = street.sums(highWay)
    local at, ux, uy, long, last = m.at, m.ux, m.uy, m.long, #highWay - 1
    street.work += last
    for i = 1, last do
        local l = long[i]
        if l > 0.1 then
            local a, dx, dy = highWay[i], ux[i], uy[i]
            local px, py = x - a[1], y - a[2]
            local f = px * dx + py * dy
            if i > 1 and f < 0 then f = 0 end
            if i < last and f > l then f = l end
            local ox, oy = px - dx * f, py - dy * f
            local d = ox * ox + oy * oy
            if d < best then best, s, o, fx, fy = d, at[i] + f, oy * dx - ox * dy, dx, dy end
        end
    end
    return s, o, fx, fy
end
local wayListener = vise.events.on("gps_tools:way", function(p: any)
    local new, back = {}, {}
    for x, y in string.gmatch(plain(p), "(%-?[%d%.]+),(%-?[%d%.]+)") do table.insert(new, { tonumber(x), tonumber(y) }) end
    -- Up to a sharp turn only, a U-turn between the carriageways say: smoothed, that would go straight over the grass. The game's driver takes those
    local before = nil :: number?
    for i = 2, #new - 1 do
        local x1, y1, x2, y2 = new[i][1] - new[i - 1][1], new[i][2] - new[i - 1][2], new[i + 1][1] - new[i][1], new[i + 1][2] - new[i][2]
        local turn = math.atan2(x1 * y2 - y1 * x2, x1 * x2 + y1 * y2)
        if math.abs(turn) > 0.5 or (before ~= nil and math.abs(turn + before) > 0.96) then      -- tighter than some 42 m
            for k = #new, i, -1 do new[k] = nil end
            break
        end
        before = turn
    end
    wayNew, wayLong, highAge = #new, 0, 0
    if #new < 3 then highWay, wayRaw = new, {} return end
    for i = 2, #new do wayLong += math.sqrt((new[i][1] - new[i - 1][1]) ^ 2 + (new[i][2] - new[i - 1][2]) ^ 2) end
    local a, b = new[1], new[2]
    local l = math.max(0.1, math.sqrt((b[1] - a[1]) ^ 2 + (b[2] - a[2]) ^ 2))
    local dx, dy = (b[1] - a[1]) / l, (b[2] - a[2]) / l
    -- The game draws the line in the middle of the lane the car is in. In another lane the whole line lies a lane further: we stay where we are, and know the middle of that lane
    if #wayRaw > 2 then
        local _, o1 = onWay(new[2][1], new[2][2], wayRaw)
        local _, o2 = onWay(new[3][1], new[3][2], wayRaw)
        if math.abs(o1) > 1.5 and math.abs(o1) < 13 and math.abs(o1 - o2) < 1 then
            for _, q in wayRaw do q[1] -= dy * o1; q[2] += dx * o1 end
            if high ~= nil then
                high.off -= o1; high.now -= o1
                if street.twoO ~= nil then street.twoO -= o1 end
                if high.goal ~= nil then high.goal = math.floor((high.goal - o1) / HIGH_LANE + 0.5) * HIGH_LANE end
                if high.hard == nil or math.abs(high.off) < 1.5 then high.off = math.floor(high.off / HIGH_LANE + 0.5) * HIGH_LANE end
            end
        end
    end
    local last = 0
    for i = #wayRaw, 1, -1 do      -- what we have passed since, up to 100 m back
        local ox, oy = wayRaw[i][1] - a[1], wayRaw[i][2] - a[2]
        local along = ox * dx + oy * dy
        if along < last - 4 and along > -100 and math.abs(oy * dx - ox * dy) < 25 then table.insert(back, 1, wayRaw[i]); last = along end
    end
    for _, q in new do table.insert(back, q) end
    wayRaw = back
    highWay = waySmooth(back)
end)
local function wayAt(s: number, o: number, line: any?): (number, number)
    local highWay = line or highWay
    local last = #highWay - 1
    if last < 1 then return 0, 0 end
    local m = street.sums(highWay)
    street.work += 8
    local at, lo, hi = m.at, 1, last
    while lo < hi do      -- the first piece that ends at or after it
        local mid = (lo + hi) // 2
        if at[mid + 1] >= s then hi = mid else lo = mid + 1 end
    end
    while m.long[lo] <= 0.1 and lo < last do lo += 1 end
    if m.long[lo] > 0.1 then
        local a, ux, uy, f = highWay[lo], m.ux[lo], m.uy[lo], s - at[lo]
        return a[1] + ux * f - uy * o, a[2] + uy * f + ux * o
    end
    return 0, 0
end
-- How sharp the road bends in the next metres, 1 / radius, above 0 to the left
local function wayBend(s: number, far: number): number
    local x0, y0 = wayAt(s, 0)
    local x1, y1 = wayAt(s + far / 2, 0)
    local x2, y2 = wayAt(s + far, 0)
    local a, b = math.sqrt((x1 - x0) ^ 2 + (y1 - y0) ^ 2), math.sqrt((x2 - x1) ^ 2 + (y2 - y1) ^ 2)
    if a < 1 or b < 1 then return 0 end
    return math.atan2((x1 - x0) * (y2 - y1) - (y1 - y0) * (x2 - x1), (x1 - x0) * (x2 - x1) + (y1 - y0) * (y2 - y1)) / ((a + b) / 2)
end
-- As fast as the bends ahead and the end of the highway allow, from there on
local function wayTop(s: number, grip: number?, tight: ((number) -> boolean)?, tightGrip: number?): number
    local top = street.HIGH_TOP
    for i = 1, #highWay - 4 do      -- over 20 m each, one corner of the line alone says little
        local a, b, c = highWay[i], highWay[i + 2], highWay[i + 4]
        local x1, y1, x2, y2 = b[1] - a[1], b[2] - a[2], c[1] - b[1], c[2] - b[2]
        local l1, l2 = math.sqrt(x1 * x1 + y1 * y1), math.sqrt(x2 * x2 + y2 * y2)
        local along = (i + 1) * WAY_STEP      -- where b is
        if l1 > 0.1 and l2 > 0.1 and along > s - WAY_STEP then      -- not one we have passed
            local bend = math.abs(math.atan2(x1 * y2 - y1 * x2, x1 * x2 + y1 * y2)) / ((l1 + l2) / 2)
            if bend > 0.0005 then
                local narrow = bend > 0.004 and tight ~= nil and tight(along)      -- one lane between barriers, a ramp: no room for being a bit off, so calmer and in good time
                top = math.min(top, math.sqrt((if narrow then tightGrip or HIGH_NARROW else grip or street.HIGH_GRIP) / bend + 2 * (if narrow and tightGrip == nil then 4 else HIGH_BRAKE) * math.max(0, along - s - (if narrow then (if tightGrip ~= nil then 15 else 40) else 5))))
            end
        end
    end
    local along = (#highWay - 1) * WAY_STEP
    if wayLong < 285 then
        local cap = math.sqrt(24 ^ 2 + 2 * HIGH_BRAKE * math.max(0, along - s - 90))
        top = math.min(top, math.max(cap, street.exitCap(along - s) or 0))
    end
    return top
end
-- The car in front in a lane: metres between the bumpers and its speed. nil: nobody
local function laneFront(list: any, o: number, half: number?): (number?, number)      -- half: in a measured gap, only who really is in the way of a car that wide
    local gap, speed = nil :: number?, 0
    for _, c in list do if c.s > 2 and math.abs(c.o - o) < (if half ~= nil then half + (c.w or 1) + 0.1 else 2.3) and (gap == nil or c.s - 4.8 < gap) then gap, speed = c.s - 4.8, c.v end end
    return gap, speed
end
local function laneWide(s: number, z: number): (number, number)      -- the road beside the line there: metres to the left and to the right
    local wide = {}
    for i, side in { 1, -1 } do
        wide[i] = 0
        for o = 1.2, 18, 1.2 do
            local x, y = wayAt(s, o * side)
            if call("PATH::IS_POINT_ON_ROAD", "v3->b", x, y, z) ~= true then break end
            wide[i] = o
        end
    end
    return wide[1], wide[2]
end
-- The height at which the game knows the road there. It answers "no road" when asked too high or too low, so on a slope our own height is no good further on.
-- Our line always is on the road: the height where that is so. nil: not to be found, so nothing is known about the lanes there
local waySeen = {} :: any      -- for this moment only
local function wayHeight(s: number, z: number): number?
    local was = z
    for i = 0, math.max(0, math.floor(s / WAY_STEP + 0.5)) do
        local seen = waySeen[i]
        if seen == nil and i * WAY_STEP >= (waySeen.from or 0) then
            seen = false
            local x, y = wayAt(i * WAY_STEP, 0)
            for _, up in { 0, 1.5, -1.5, 3, -3, 4.5, -4.5, 6, -6 } do
                if call("PATH::IS_POINT_ON_ROAD", "v3->b", x, y, was + up) == true then seen = was + up break end
            end
            waySeen[i] = seen
        end
        if seen then was = seen end
    end
    return waySeen[math.max(0, math.floor(s / WAY_STEP + 0.5))] or nil
end
-- Where somebody drove our way there is road, whatever the game's road map says. "No road" was said 34 times about a lane with a car in it (the player saw it, 2026-12-28)
function street.mark(x: number, y: number, vx: number, vy: number)      -- all along where it went since the last look
    local t = street.marks
    if t == nil or t.n > 20000 then t = { n = 0 }; street.marks = t end
    for i = 0, 8 do
        local k = math.floor(x - vx * i * 0.025) * 100003 + math.floor(y - vy * i * 0.025)
        if t[k] == nil then t[k] = true; t.n += 1 end
    end
    street.work += 20
end
function street.marked(x: number, y: number): boolean      -- by a car whose middle came within a metre and a half: never the lane beside it
    local t = street.marks
    if t == nil then return false end
    for _, a in { 0, -0.7, 0.7 } do for _, b in { 0, -0.7, 0.7 } do if t[math.floor(x + a) * 100003 + math.floor(y + b)] then return true end end end
    return false
end
-- What the ground itself says. The road map said "no road" beside us in 287 of 508 looks with asphalt all the way there, 97 of those with somebody driving on it (Key Lento, 2026-12-28).
-- Asphalt and concrete the map calls road half the time or more; kerbs, pavements, verges and grass it never does
street.ASPHALT = { [0xa50fe0b2] = true, [0x3a8480d] = true, [0x5801750c] = true, [0xe99fc5c3] = true, [0xf1f1d301] = true }
function street.tarAt(x: number, y: number, z: number): number?      -- the height of the road there; nil when it is no road
    street.work += 60
    local id = call("SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE", "v3,v3,i32,h,i32->i32", x, y, z + 1.6, x, y, z - 2.5, 1, street.me or 0, 4)
    if type(id) ~= "number" or id == 0 then return nil end
    local hit, spot, slope, stuff, who = buffer.create(16), buffer.create(16), buffer.create(16), buffer.create(16), buffer.create(16)
    if call("SHAPETEST::GET_SHAPE_TEST_RESULT_INCLUDING_MATERIAL", "i32,buf,buf,buf,buf,buf->i32", id, hit, spot, slope, stuff, who) ~= 2 or buffer.readi32(hit, 0) == 0 or not street.ASPHALT[buffer.readu32(stuff, 0)] then return nil end
    return buffer.readf32(spot, 8)
end
function street.tarLevel(line: any, s: number, z: number): number return if line ~= nil then line[math.clamp(math.floor(s / 2) + 1, 1, #line)][3] else wayHeight(s, z) or z end
-- Something fixed between two spots, half a metre up? How many metres on, or nil
function street.ray(x1: number, y1: number, z1: number, x2: number, y2: number, z2: number): number?
    street.work += 40
    local id = call("SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE", "v3,v3,i32,h,i32->i32", x1, y1, z1 + 0.5, x2, y2, z2 + 0.5, 17, street.me or 0, 4)
    if type(id) ~= "number" or id == 0 then return nil end
    local hit, a, b, c = buffer.create(4), buffer.create(16), buffer.create(16), buffer.create(16)
    if call("SHAPETEST::GET_SHAPE_TEST_RESULT", "i32,buf,buf,buf,buf,b->i32", id, hit, a, b, c, false) ~= 2 or buffer.readi32(hit, 0) == 0 then return nil end
    return math.sqrt((buffer.readf32(a, 0) - x1) ^ 2 + (buffer.readf32(a, 4) - y1) ^ 2)
end
-- The gap between the one in front and the barrier, measured (the player, 2026-12-28): from its side outwards to the first thing that stands there, a kerb or the end of the road, at the narrowest spot of the way past it.
-- And how far on that spot is
function street.edgeFree(line: any, s0: number, from: number, way: number, z: number, far: number): (number, number)
    local free, at = 5, 0
    for d = 4, far, 6 do
        if street.tired() then return 0, d end
        local base = street.tarLevel(line, s0 + d, z)
        local x0, y0 = wayAt(s0 + d, from, line)
        local last = street.tarAt(x0, y0, base)
        if last == nil then return 0, d end
        local first, o = last, 0
        while o < free do
            local step = 0.5
            local x, y = wayAt(s0 + d, from + way * (o + step), line)
            local g = street.tarAt(x, y, base)
            if g == nil or math.abs(g - last) > 0.09 then      -- a bit nearer: to a quarter of a metre
                x, y = wayAt(s0 + d, from + way * (o + 0.25), line)
                g = street.tarAt(x, y, base)
                free, at = if g ~= nil and math.abs(g - last) <= 0.09 then o + 0.25 else o, d
                break
            end
            last = g; o += step
        end
        local x, y = wayAt(s0 + d, from + way * (free + 0.1), line)
        local hit = street.ray(x0, y0, first, x, y, last)
        if hit ~= nil and hit < free then free, at = hit, d end
        if free < 1.8 then return free, d end
    end
    return free, at
end
-- How many metres of road without anything on it there are for a car so wide on each side, there. A line of sight every quarter of a metre over its whole width: a post in the middle went unseen between two of them
function street.fits(line: any, s0: number, o: number, reach: number, z: number, far: number): number
    local was = nil :: any
    for d = 4, far + 5, 6 do
        if street.tired() then return math.max(0, d - 10) end
        local base = street.tarLevel(line, s0 + d, z)
        local x1, y1 = wayAt(s0 + d, o - reach, line)
        local x2, y2 = wayAt(s0 + d, o + reach, line)
        local a, b = street.tarAt(x1, y1, base), street.tarAt(x2, y2, base)
        if a == nil or b == nil then return d - 4 end
        local now = { x1, y1, a, x2, y2, b }
        if was ~= nil then for k = 0, 8 do
            local f = k / 8
            local function at(p: any, i: number): number return p[i] + (p[i + 3] - p[i]) * f end
            if street.ray(at(was, 1), at(was, 2), at(was, 3), at(now, 1), at(now, 2), at(now, 3)) ~= nil then return math.max(0, d - 10) end
        end end
        was = now
    end
    return far
end
-- Where to go through between that one and the edge: metres beside the line, or nil. gain: how much faster than it we go
function street.rim(line: any, s0: number, q: any, wide: number, way: number, z: number, far: number, half: number, gain: number): number?
    local free, at = street.edgeFree(line, s0, q.o + way * wide, way, z, far)
    local spare = 0.18 + math.clamp(gain * 0.01, 0, 0.22)      -- on both sides of us
    local need = 2 * (half + spare)
    local out = if free >= need then math.max(2.05, wide + math.min(free / 2, half + spare + 0.35)) else nil      -- not further out than it takes
    if out ~= nil and out - wide + half + 0.12 > free then out = nil end
    if out ~= nil and street.fits(line, s0, q.o + way * out, half + 0.1, z, far) < far then out = nil end
    if street.dev and free > 0.6 then
        street.rims = street.rims or {}; street.rims[way] = { at = street.now or 0, car = q.car, wide = wide, free = free, fits = out ~= nil }
        local key = if way > 0 then "rimL" else "rimR"
        if (street.now or 0) > (street[key] or 0) then street[key] = (street.now or 0) + 2 street.log(string.format("gps_tools: measured %.1f m between the one ahead and the edge on the %s, narrowest in %.0f m, needs %.1f: %s", free, if way > 0 then "left" else "right", at, need, if out ~= nil then "fits" else "no")) end
    end
    return if out ~= nil then q.o + way * out else nil
end
-- Road stuff all the way from our lane to there, without a kerb or a gap? To the left only when we saw somebody go our way beside us: 7 of 42 there were for the others
function street.paved(s: number, o: number, from: number, z: number): boolean
    if o > from + 0.5 and (high == nil or high.age - (high.withLeft or -99) > 20) then return false end
    local x, y = wayAt(s, o)
    local k = math.floor(x) * 100003 + math.floor(y)
    local t = street.tarred
    if t == nil or t.n > 6000 then t = { n = 0 }; street.tarred = t end
    if t[k] ~= nil then return t[k] end
    if street.tired() then return false end
    local n = math.max(1, math.ceil(math.abs(o - from) / 0.8))
    local ok, last = true, nil :: number?
    for i = if math.abs(o - from) < 0.5 then n else 0, n do
        local px, py = wayAt(s, from + (o - from) * i / n)
        local g = street.tarAt(px, py, z)
        if g == nil or (last ~= nil and math.abs(g - last) > 0.1) then ok = false break end
        last = g
    end
    if ok and last ~= nil then      -- and nothing on it: where the road splits the asphalt goes on under the barrier, 106 to 13 km/h in one hit (2026-12-28)
        for _, q in { 0, -0.8, 0.8 } do
            local x1, y1 = wayAt(math.max(0, s - 8), o + q)
            local x2, y2 = wayAt(s, o + q)
            if ok and street.ray(x1, y1, street.tarAt(x1, y1, z) or last, x2, y2, last) ~= nil then ok = false end
        end
    end
    t[k] = ok; t.n += 1
    return ok
end
local function laneRoad(s: number, o: number, z: number, speed: number, map: boolean?): boolean      -- map: only what the road map says
    local side = if o > high.off then 1 elseif o < high.off then -1 else 0
    local known, missed, middle = false, 0, false
    local more = if math.abs(o) > math.abs(high.off) + 1 then math.max(speed, 25) * 1.6 * math.abs(o) / HIGH_LANE else 0      -- away from the line: the time to come back over every lane, before our road turns off
    for d = 8, math.max(32, speed * 2) + more, 8 do
        for _, edge in { 0, side * 1.5 } do      -- our own half width and half a metre
            local x, y = wayAt(s + d, o + edge)
            local there = wayHeight(s + d, z)
            if there ~= nil then known = true end
            if there ~= nil and call("PATH::IS_POINT_ON_ROAD", "v3->b", x, y, there) ~= true and not street.marked(x, y) and (map or not street.paved(s + d, o + edge, high.off, there)) then
                if edge == 0 then middle = true end
                missed += if edge == 0 then 2 else 1      -- one point beside the lane says nothing: a joint or a painted strip
                if missed > 1 then street.noRoad, street.slim = d, not middle return false end      -- where: only to tell about it
            end
        end
    end
    street.noRoad = 0
    return known
end
-- Does the lane we are in really stop, within so many metres? Two points in a row without road in its middle; one alone, or only its edge, says nothing
local function laneStops(s: number, o: number, z: number, far: number): (boolean, number)      -- and after how many metres
    local gone = 0
    for d = 8, far, 8 do
        local x, y = wayAt(s + d, o)
        local there = wayHeight(s + d, z)
        gone = if there ~= nil and call("PATH::IS_POINT_ON_ROAD", "v3->b", x, y, there) ~= true and not street.marked(x, y) and not street.paved(s + d, o, o, there) then gone + 1 else 0
        if gone > 1 then return true, d - 12 end
    end
    return false, far
end
-- How many metres of the strip there are flat and free of barriers, poles and the like. Not a lane: the hard shoulder
local HARD_OFF = 3.6      -- metres beside our lane: over the hard shoulder
local function stripFree(own: any, s: number, o: number, lane: number, z: number, far: number): number
    local x, y = wayAt(s, lane)
    local was = groundAt(x, y, z)
    if was == nil then return 0 end
    for d = 6, far, 12 do
        for _, q in { -1.2, 0, 1.2 } do      -- as high as the lane, and going on like that
            local gx, gy = wayAt(s + d, o + q)
            local lx, ly = wayAt(s + d, lane)
            local there, beside = groundAt(gx, gy, was + 1), groundAt(lx, ly, was + 1)
            if there == nil or beside == nil or math.abs(there - beside) > 0.35 then return d - 6 end
            if q == 1.2 then was = beside end
        end
        local way, last = math.sign(o - lane), nil :: number?
        for w = 1.3, math.abs(o - lane) + 1.2, 0.45 do      -- no kerb on the way there: a pavement is no shoulder. It drove 128 km/h over one, into the post of a sign (the player, 2026-12-28)
            local gx, gy = wayAt(s + d, lane + way * w)
            local g = groundAt(gx, gy, was + 0.6)
            if g == nil or (last ~= nil and math.abs(g - last) > 0.09) then return d - 6 end
            last = g
        end
        for _, q in { -1.1, 1.1 } do
            local x1, y1 = wayAt(s + math.max(d - 12, 3), if d < 12 then lane + (o - lane) * 0.5 + q else o + q)
            local x2, y2 = wayAt(s + d, o + q)
            local z1, z2 = groundAt(x1, y1, was + 1) or was, groundAt(x2, y2, was + 1) or was
            local id = call("SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE", "v3,v3,i32,h,i32->i32", x1, y1, z1 + 0.5, x2, y2, z2 + 0.5, 17, own, 4)
            if type(id) == "number" and id ~= 0 then
                local hit, a, b, c = buffer.create(4), buffer.create(16), buffer.create(16), buffer.create(16)
                if call("SHAPETEST::GET_SHAPE_TEST_RESULT", "i32,buf,buf,buf,buf,b->i32", id, hit, a, b, c, false) == 2 and buffer.readi32(hit, 0) ~= 0 and not street.beast(own, a, b) then return math.max(0, d - 12) end
            end
        end
    end
    return far
end
local function highEnd(ped: any, why: string, speed: number)
    street.log(string.format("gps_tools: highway: %s after %.0f s, %d lane changes, %.1f m/s, at most %.1f", why, high.age, high.changes, speed, high.most))
    local on = high.own and (why == "off it" or street.rough) and street.age < 1 and #street.raw > 2 and not street.never
    high = nil
    if on then street.gap, street.rest, street.wait, passRest = 0.4, 3, 0, 0 return end      -- on in the city
    call("TASK::CLEAR_PED_TASKS", "h->", ped)
    call("PLAYER::_CLEAR_PLAYER_BEHAVIOUR_OVERRIDE_CAMERA", "->")
    passBack, passRest = 0.15, 1
end
-- Drifting through a sharp, wide, empty bend, as a stunt driver does: in fast, one flick of the handbrake, then steering against it on the throttle. The game's
-- driver cannot: it lets go of the handbrake, and brakes when it turns in sharply. So we work the controls ourselves for those few seconds. Only the controls, the car stays as it is.
-- The game does not tell which wheels are driven, so we go by how the car swings: the handbrake off in time, less throttle when it slides too much. Measured on the
-- empty airport (radius 45 m, 26 to 34 metres a second) in a Sultan, Futo, Gauntlet and Blista, all standard: all through it, 21 to 51 degrees, at most 8.2 m beside the line
local DRIFT_LEAD, DRIFT_DAMP, DRIFT_EASE = 0.35, 0.6, 20      -- seconds it looks ahead at the swing; against swinging round; degrees too much for no throttle
local DRIFT_SLIDE, DRIFT_HOLD, DRIFT_LOCK, DRIFT_ROOM = 35, 0.6, 35, 8.5      -- degrees; how firmly it goes for that; degrees for a full turn of the wheel; metres that must be free on both sides
local drift = nil :: any
local highClock = 0                      -- seconds, for the above
local driftNo = 0                        -- why it did not, in the log: once in ten seconds
local padded = {} :: any                 -- when we last worked a control ourselves: that is not the player taking over
local function pad(name: string, value: number): boolean
    padded[string.lower(name)] = highClock
    return call("PAD::SET_CONTROL_VALUE_NEXT_FRAME", "i32,u32,f32->b", 0, vise.joaat(name), value) ~= nil
end
-- How much gas at most while it steers. By how hard it is pushed sideways: with grip to spare it may have all of it. By the wheel alone it held back in every slight bend, 0.73 on average (2026-12-28)
function street.most(c: any, v: number): number
    local by = 1.15 - math.abs(c.turn) * 1.3 - math.abs(c.rate) * 0.5
    if not street.rough or c.slid > 3 or v < 10 or math.abs(c.turn) > 0.45 then return by end      -- slow and the wheel far over: more gas only makes it swing wide past somebody
    return math.max(by, 1.3 - math.abs(c.turn) - math.max(0, v * math.abs(c.rate) / street.TURN_GRIP - 0.35) * 0.9)
end
-- The brake, for both drivers. Of 208 times braking in 9 minutes 129 lasted half a second at most, with gas before and after it, and 56 began at full force (2026-12-28).
-- easy: somebody ahead with room left. First off the gas and see: often a way opens by itself. want: how hard at most; over: how much too fast. nil: only off the gas
function street.foot(m: any, over: number, start: number, want: number, dt: number, easy: boolean?): (number?, boolean)
    local foot, rest = street.foot_(m, over, start, want, dt, easy)
    if not street.dev then return foot, rest end
    local b = m.brake_      -- only while testing: every time it braked, for how long and why
    if foot ~= nil then
        local why = if m.others ~= nil then (if m.others < (m.top or 0) then tostring(m.why) else tostring(m.lim)) else tostring(m.lim)
        if b == nil then b = { t = 0, most = 0, over = over, why = why, more = "" }; m.brake_ = b elseif why ~= b.why and not string.find(b.more, why, 1, true) and #b.more < 90 then b.more ..= ", " .. why end
        b.t += dt; b.most = math.max(b.most, foot); b.sum = (b.sum or 0) + foot * dt; b.off = 0
    elseif b ~= nil then
        b.off += dt
        if b.off > 0.25 then m.brake_ = nil; street.log(string.format("BRAKED %s %.2f s, at most %.2f, sum %.2f, %.1f too fast: %s%s", if m.others ~= nil then "street" else "highway", b.t, b.most, b.sum, b.over, b.why, b.more)) end
    end
    return foot, rest
end
function street.foot_(m: any, over: number, start: number, want: number, dt: number, easy: boolean?): (number?, boolean)      -- easy nil: something solid: at once. Second: no gas either, it has only just braked
    local time = math.min(dt, 0.1)
    local on = (m.footOn or 0) > 0
    m.footRest = math.max(0, (m.footRest or 0) - time)
    if over <= (if on and easy ~= nil then 0.15 else start) then      -- once on it stays on, lightly, until the speed is right: brake and gas took turns around it
        if on then m.footRest = 0.45 end
        m.footOn, m.footOff = 0, math.max(0, (m.footOff or 0) - time * 0.7)
        return nil, m.footRest > 0 and over > -1.3 and easy ~= nil
    end
    if easy == nil then m.footOn = want return want, false end
    if easy and over < 7 then
        if not on and (m.footOff or 0) < 1.2 then m.footOff = (m.footOff or 0) + time return nil, true end
        want = math.min(want, 0.35)      -- room left: gently, a bit longer. After easing off it stamped on it at 0.7 to 1 for a moment, and let go again (2026-12-28)
    end
    m.footOn = math.min(want, math.max(m.footOn or 0, 0.06) + (2.5 + over * over * 0.5) * time)      -- 7 km/h too fast: half a second to full; 22: at once
    return m.footOn, false
end
function street.easy(gap: number, v: number, other: number): boolean      -- gap: between the bumpers. Would braking later still be gentle?
    local more = v - other
    if more <= 0 then return gap > 3 + v * 0.15 end
    local left = gap - 3 - v * 0.12 - more * 0.6
    return left > 0 and more * more / (2 * left) < 4.5
end
function street.gas(value: number) pad("INPUT_VEH_CAR_ACCELERATE", value) end
local function degrees(a: number): number return (a + 180) % 360 - 180 end
-- We take the wheel. Its auto drive too has to stop: with only our order gone it drives on by itself, at 35 m/s at most and in its own lane, and our controls do nothing. passBack starts it again
local function takeWheel(ped: any)
    call("TASK::CLEAR_PED_TASKS", "h->", ped)
    call("PLAYER::_CLEAR_PLAYER_BEHAVIOUR_OVERRIDE_CAMERA", "->")
    call("PLAYER::_SET_PLAYER_AUTOPILOT_DISABLED", "b,b->", false, true)      -- not forbidden, but stop now
end
-- The next bend that is one for it: from where to where along the line, its radius, 1 to the left or -1
local function driftBend(s0: number): (number?, number, number, number)
    local from, last, all, side = nil :: number?, 0, 0, 0
    for i = 1, #highWay - 4 do
        local a, b, c = highWay[i], highWay[i + 2], highWay[i + 4]
        local x1, y1, x2, y2 = b[1] - a[1], b[2] - a[2], c[1] - b[1], c[2] - b[2]
        local bend = math.atan2(x1 * y2 - y1 * x2, x1 * x2 + y1 * y2) / (2 * WAY_STEP)
        local s = (i + 1) * WAY_STEP
        if s > s0 then
            if from == nil then
                if math.abs(bend) > 1 / 90 then from, last, all, side = s - WAY_STEP / 2, s, bend * WAY_STEP, if bend > 0 then 1 else -1 end
            elseif bend * side > 1 / 130 then last = s; all += bend * WAY_STEP
            else break end
        end
    end
    if from == nil or math.abs(all) < 0.9 then return nil, 0, 0, 0 end
    local to = last + WAY_STEP / 2
    return from, to, (to - from) / math.abs(all), side
end
-- Posts and signs beside the road: thin lines of sight go past them, so we feel with something a metre thick. The answers come some frames later. b.posts: nil as long as we do not know
local function bendLook(car: any)
    local b = high.bend
    if b == nil or b.jobs == nil then return end
    b.frames = (b.frames or 0) + 1
    for k = #b.open, 1, -1 do
        local hit, a1, a2, a3 = buffer.create(16), buffer.create(16), buffer.create(16), buffer.create(16)
        local state = call("SHAPETEST::GET_SHAPE_TEST_RESULT", "i32,buf,buf,buf,buf,b->i32", b.open[k][1], hit, a1, a2, a3, false)
        b.open[k][2] += 1
        if state == 2 and buffer.readi32(hit, 0) ~= 0 then
            b.posts, b.jobs = true, nil
            street.log(string.format("gps_tools: drift: something stands at %.0f, %.0f", buffer.readf32(a1, 0), buffer.readf32(a1, 4)))
            return
        elseif state == 2 then table.remove(b.open, k)
        elseif state ~= 1 or b.open[k][2] > 40 then table.insert(b.jobs, b.open[k][3]); table.remove(b.open, k); b.lost = (b.lost or 0) + 1 end      -- no answer: once more
    end
    for _ = 1, 8 do
        local j = b.jobs[b.next]
        if j == nil or #b.open >= 20 then break end
        local id = call("SHAPETEST::START_SHAPE_TEST_CAPSULE", "v3,v3,f32,i32,h,i32->i32", j[1], j[2], b.z + 1.3, j[3], j[4], b.z + 1.3, 1, 17, car, 4)
        if type(id) ~= "number" or id == 0 then b.full = (b.full or 0) + 1 break end      -- too many at once: the next frame
        b.next += 1
        table.insert(b.open, { id, 0, j })
    end
    if b.jobs[b.next] == nil and #b.open == 0 then street.log(string.format("gps_tools: drift: looked at the bend in %d frames, %d pieces, %d times no answer, %d times full", b.frames, #b.jobs, b.lost or 0, b.full or 0)) b.posts, b.jobs = false, nil end
end
-- One moment of it. true: still at it
local function driftGo(dt: number, ped: any, car: any): boolean
    local d = drift
    local x, y = vec("ENTITY::GET_ENTITY_COORDS", "h,b->v3", car, true)
    local vx, vy = vec("ENTITY::GET_ENTITY_VELOCITY", "h->v3", car)
    local fx, fy = vec("ENTITY::GET_ENTITY_FORWARD_VECTOR", "h->v3", car)
    if x == nil or vx == nil or fx == nil then return false end
    d.age += dt
    local v = math.sqrt(vx * vx + vy * vy)
    local head = math.deg(math.atan2(fy, fx))
    local slide = if v > 4 then degrees(head - math.deg(math.atan2(vy, vx))) * d.side else 0      -- above 0: the nose to the inside
    d.rate = (d.rate or 0) * 0.7 + 0.3 * degrees(head - (d.head or head)) / math.max(dt, 0.001) * d.side
    d.head = head
    local s, o = onWay(x, y, d.line)
    o = (o - d.lane) * d.side
    d.most = math.max(d.most, math.abs(slide)); d.wide = math.max(d.wide, math.abs(o))
    local bend = s > d.from - 6 and s < d.to - 22
    if s < d.from - 10 then      -- until the flick we can still leave it
        d.look -= dt
        if d.look <= 0 then
            d.look = 0.2
            for _, c in carsAround(car) or {} do
                local cs, co = onWay(c.x, c.y, d.line)
                if c.vx * c.vx + c.vy * c.vy > 1 and cs > s - 25 and cs < d.to + 65 and math.abs(co - d.lane) < 25 then d.car = true end
            end
            if peopleAhead(car, d.to + 20 - s) then d.car = true end
        end
    end
    local why = if d.car then "somebody comes" elseif call("ENTITY::HAS_ENTITY_COLLIDED_WITH_ANYTHING", "h->b", car) == true then "touched something" elseif math.abs(o) > 9.5 then "too far beside the line" elseif math.abs(slide) > 85 then "too much"
        elseif d.age > 0.3 and v < 7 or (bend and d.pull == nil and v < d.fast * 0.8) then "too slow" elseif d.age > 10 then "too long" elseif s > d.to + 5 and math.abs(slide) < 8 then "through" else nil
    if why ~= nil then
        street.log(string.format("gps_tools: drift: %s, %.0f degrees at most, %.1f m beside the line at most, %.1f s, %.1f m/s now", why, d.most, d.wide, d.age, v))
        return false
    end
    local ax, ay = wayAt(s + 5 + v * 0.55, d.lane, d.line)
    local much = math.abs(slide) > DRIFT_SLIDE + 25 or o < -8
    local steer = degrees(math.deg(math.atan2(ay - y, ax - x)) - head) * d.side
    if not much then steer += ((if bend then DRIFT_SLIDE else 0) - slide) * DRIFT_HOLD end
    local swing = d.rate - (if bend then math.deg(v / d.radius) else 0)
    steer -= swing * DRIFT_DAMP + math.clamp(o, -8, 8) * 1.5
    if bend and d.pull == nil then d.pull = d.age end      -- one flick
    local flick = d.pull ~= nil and not d.let
    if flick and (slide + swing * DRIFT_LEAD > DRIFT_SLIDE * 0.75 or d.age - d.pull > 1.3 or much) then d.let = true; flick = false end
    local top = if s < d.from - 6 then d.fast + 1 elseif s < d.to + 5 then d.through else d.through + 8
    pad("INPUT_VEH_MOVE_LR", -d.side * (if flick then 1 else math.clamp(steer / DRIFT_LOCK, -1, 1)))
    if flick then pad("INPUT_VEH_HANDBRAKE", 1)
    else pad("INPUT_VEH_CAR_ACCELERATE", if much then 0.4 elseif v < top then math.clamp(1 - (slide - DRIFT_SLIDE) / DRIFT_EASE, 0.15, 1) elseif v < top + 3 then 0.6 elseif s < d.from - 6 then 0 else 0.2) end
    return true
end
-- Our own hands on the wheel on the highway: every frame. The game's driver brakes for a near point, for a truck beside us and before every sharper bend, whatever we ask of it.
-- Tells whether it worked; else the game's driver does it
local OWN_LOOK, OWN_LOCK, OWN_DAMP, OWN_BACK = 0.6, 22, 0.16, 1.2      -- seconds it looks ahead; degrees for a full turn of the wheel; against swaying; degrees for each metre beside where we should be
-- What this car can take in a bend, metres a second squared: found out while driving. It holds: a little more the next time. It slides: less. Another car starts over.
-- Measured on the airport: a Sultan with every upgrade takes 22
local GRIP_FIRST, GRIP_LEAST, GRIP_MOST = 11, 7, 22
local grip = { car = nil :: any, is = GRIP_FIRST, top = GRIP_MOST, said = 0 }      -- top: where it once slid or ran wide, a bit below that
local function gripLearn(dt: number, car: any, side: number, slide: number, wide: number)
    if grip.car ~= car then grip.car, grip.is, grip.top = car, GRIP_FIRST, GRIP_MOST end
    grip.top = math.min(GRIP_MOST, grip.top + 0.05 * dt)      -- another road may hold better
    if side > 5 and (slide > 7 or wide > 1.2) then
        grip.is = math.max(GRIP_LEAST, grip.is - 5 * dt)
        grip.top = math.min(grip.top, grip.is)
    elseif slide < 4 and wide < 0.7 and side > grip.is * 0.72 then grip.is = math.min(grip.top, grip.is + 1.5 * dt) end
    if math.abs(grip.is - grip.said) > 2 then grip.said = grip.is; street.log(string.format("gps_tools: highway: this car takes %.0f in a bend", grip.is)) end
end
-- Fast on a straight or in a slight bend the car swung 2 to 4 m to and fro in its lane (the player saw it, 2026-12-28): what builds up against running wide came too strong and too late. There, 0 to 1:
-- calmer, and the wheel a bend needs at once: bend * (0.037 v2 - 8), out of 4842 looks at a Sultan. In a sharp bend and slower the old way holds the line better
function street.calm(bend: number, v: number): number
    return math.clamp((v - 30) / 10, 0, 1) * math.clamp((0.007 - math.abs(bend)) / 0.003, 0, 1)
end
-- How much more wheel, in degrees. off: metres left of where it should be, going: metres a second to the left, builds: whether the old way lets it build up
function street.hold(m: any, off: number, going: number, bend: number, v: number, calm: number, still: boolean, builds: boolean, dt: number): number
    dt = math.min(dt, 0.1)
    local old = if builds then off * 4 * dt else -(m.more or 0) * 2 * dt
    local new = if still and math.abs(off) < 2.5 and going * off > -0.15 * math.abs(off) then off * 1.5 * dt else -(m.more or 0) * 0.6 * dt      -- only while it does not come back by itself
    local most = 9 - 5 * calm
    m.more = math.clamp((m.more or 0) + old + (new - old) * calm, -most, most)
    local ahead = (5 + v * OWN_LOOK * math.clamp(1.1 - math.abs(bend) * 25, 0.6, 1)) / 2      -- the point it steers for asks for a part of it already
    return calm * math.clamp(bend * math.max(0, (0.037 * v * v - 8) * OWN_LOCK - math.deg(ahead)), -9, 9) - m.more
end
local function highSteer(dt: number, car: any): boolean
    local h = high
    local x, y = vec("ENTITY::GET_ENTITY_COORDS", "h,b->v3", car, true)
    local vx, vy = vec("ENTITY::GET_ENTITY_VELOCITY", "h->v3", car)
    local fx, fy = vec("ENTITY::GET_ENTITY_FORWARD_VECTOR", "h->v3", car)
    if x == nil or vx == nil or fx == nil then return false end
    local v = math.sqrt(vx * vx + vy * vy)
    local s, o, wx, wy = onWay(x, y)
    local was = h.at
    h.at = if h.at == nil then o else h.at + math.clamp(h.now - h.at, -5 * dt, 5 * dt)      -- goes over smoothly, not in steps
    if math.abs(h.at - h.now) > 3 then h.at = h.now; was = h.at end      -- the line itself has moved a lane
    h.still = if math.abs(h.at - h.now) > 0.1 then 0 else (h.still or 0) + dt      -- how long it has not been changing lanes
    local head = math.deg(math.atan2(fy, fx))
    h.rate = (h.rate or 0) * 0.8 + 0.2 * degrees(head - (h.head or head)) / math.max(dt, 0.001)
    h.head = head
    local slide = if v > 6 then degrees(head - math.deg(math.atan2(vy, vx))) else 0
    local bend = wayBend(s, 30)
    local calm = street.calm(bend, v)
    local near = wayBend(math.max(0, s + v * 0.25 - 12), 24)      -- where we are in a quarter of a second: to turn for a bend sooner cuts the corner
    gripLearn(math.min(dt, 0.1), car, math.abs(v * math.rad(h.rate)), math.abs(slide), if math.abs(bend) > 0.004 and math.abs(h.at - h.now) < 0.3 then (h.at - o) * math.sign(bend) else 0)      -- not while changing lanes
    local ax, ay = wayAt(s + 5 + v * OWN_LOOK * math.clamp(1.1 - math.abs(bend) * 25, 0.6, 1), h.at)      -- nearer in a sharp bend, or it cuts it
    local steer = degrees(math.deg(math.atan2(ay - y, ax - x)) - head) - slide * 0.5 - (h.rate - math.deg(v * (bend + (near - bend) * calm))) * (OWN_DAMP + 0.24 * calm) - math.clamp(o - h.at, -2.5, 2.5) * OWN_BACK
    local going = vy * wx - vx * wy
    steer -= (going - (h.at - (was or h.at)) / math.max(dt, 0.001)) * (0.7 + 1.3 * calm)      -- goes to the side faster than it should: ease off, or it shoots past the lane
    -- also on a slope or on grass: 1.5 m beside its line for seconds, into a sign at 112 km/h (2026-12-28)
    local builds = h.still > 1 and ((math.abs(bend) > 0.002 and math.abs(o - h.at) < 1.5) or (street.rough and math.abs(o - h.at) > 0.4 and math.abs(o - h.at) < 2.5))
    steer += street.hold(h, o - h.at, going, near, v, calm, h.still > 1, builds, dt)
    local turn = math.clamp(steer / OWN_LOCK, -1, 1)
    h.turn = (h.turn or 0) + math.clamp(turn - (h.turn or 0), -4 * dt, 4 * dt)
    if street.dev then      -- does it leave its line, or does the line move?
        h.swayAt = (h.swayAt or 0) - dt
        if h.swayAt <= 0 then
            h.swayAt = 0.2
            local lx, ly = wayAt(s, 0); local mx, my = wayAt(s + 40, 0)
            street.log(string.format("SWAY %.1f %.1f line %.1f %.1f on %.1f %.1f o %.2f at %.2f now %.2f off %.1f more %.1f steer %.1f turn %.2f bend %.4f v %.0f", x, y, lx, ly, mx, my, o, h.at, h.now, h.off, h.more or 0, steer, h.turn, bend, v))
        end
    end
    local over = v - h.go
    local gas = math.clamp(0.3 - over * 0.5, 0, 1)
    if math.abs(slide) > 8 then gas = math.min(gas, math.clamp(1 - (math.abs(slide) - 8) / 15, 0.2, 1)) end
    if not pad("INPUT_VEH_MOVE_LR", -h.turn) then return false end
    if vx * fx + vy * fy < -0.4 then pad("INPUT_VEH_CAR_ACCELERATE", 0.7)      -- rolling backwards: the brake would only make that faster
    else
        local hard = if math.abs(o - h.at) > 1 or math.abs(slide) > 4 or math.abs(h.turn) > 0.35 then 0.45 else 0.9
        local foot, rest = street.foot(h, if math.abs(slide) < 10 then over else 0, 1.2, math.clamp((over - 0.6) / 6, 0.1, hard), dt, if not street.rough or h.post ~= nil or (h.quick or 0) > 0 or h.slip ~= nil or (v < 8 and not h.easy) then nil else h.easy == true)
        if foot ~= nil then pad("INPUT_VEH_CAR_BRAKE", foot) else pad("INPUT_VEH_CAR_ACCELERATE", if rest then 0 else gas) end
    end
    return true
end
-- The same on the highway: who is in our lane and slows us, or crosses it just when we are there
function street.passHigh(c: any, s: number, o: number, along: number, over: number, speed: number, off: number, space: number): boolean
    if not street.rough or street.GHOST < 2 or s < 0 then return false end
    local long, wide = sizeOf(c.car)
    if math.abs(over) > 2.5 then
        local later = s / math.max(speed, 5)
        if later < 1.5 and math.abs(o + over * later - off) < 2 + long then street.pass(c.car, "somebody crosses the highway", speed) return true end
    elseif street.GHOST >= 3 and math.abs(o - off) < 1.1 + wide and math.max(0, along) + math.max(0, s - long - 2.4 - space) / 1.2 < speed + 1 then
        street.high = if street.highSaw ~= nil and highClock - street.highSaw < 0.6 then street.high + highClock - street.highSaw else 0
        street.highSaw = highClock
        if street.high >= street.waits(if along < 2 then 0 else speed) then street.pass(c.car, "behind somebody on the highway", speed) return true end
    end
    return false
end
-- What the highway driving thought in the last two seconds, written down after a hard hit: who was near, and what it wanted
function street.recall(h: any, list: any, s0: number, o0: number, speed: number, go: number, top: number)
    if not street.dev then return end
    local was = h.memory
    if was == nil then was = {}; h.memory = was end
    if (h.lastSpeed or 0) - speed > 6 and #was > 0 then
        for _, l in was do street.log("gps_tools: before the hit: " .. l) end
        table.clear(was)
    end
    h.lastSpeed = speed
    local near = ""
    local n = 0
    for _, c in list do
        if c.s > -4 and c.s < 60 and math.abs(c.o - o0) < 5 and n < 7 then n += 1; near ..= string.format(" %.0f,%.1f,%.0f", c.s, c.o, c.v) end
    end
    table.insert(was, string.format("at %.0f, we %.1f beside the line, going to %.1f, lane %.1f, %.1f m/s, wants %.1f of %.1f;%s", s0, o0, h.now, h.off, speed, go, top, near))
    if #was > 8 then table.remove(was, 1) end
end
-- How fast we may come up to somebody ahead of us in the lane: braking late, with 6 of the 12 metres a second a second and more that the car has. It gave up 1.4 km/h for every metre before,
-- so it braked for cars far away: two out of three times less than 2 would have done (2026-12-28). "out": still so many metres to the side before we are out from behind it
function street.comeUp(v: number, gap: number, space: number, out: number?): number
    local more = gap - space
    local go = v + more * 0.4
    local late = gap - math.min(space, 6.5 + math.max(0, v) * 0.38)      -- the room that we need once we drive as fast as they do, not the room for our speed now
    if street.rough and late > 0 then go = math.max(go, v + math.sqrt(12 * late + 16) - 4) end
    if street.rough and out ~= nil and v > 3 and gap > 3 then go = math.max(go, v + (gap - 3) / (out / 2.5 + 0.4)) end
    return go
end
function street.twoWay(o: number) street.twoAt, street.twoO = street.now or 0, if street.isTwoWay() then math.min(street.twoO, o) else o end
function street.passFar(v: number): number return if street.rough and v > 7 and street.isTwoWay() then 200 else 140 end      -- over so many metres at most we pass somebody
function street.isTwoWay(): boolean return street.twoAt ~= nil and (street.now or 0) - street.twoAt < 20 end
-- The line knows the height only at the ends of a long piece of road: on an arched bridge the road is up to 14 m above it. From where we stand on, along the ground
function street.level(line: any, s0: number, x: number, y: number, z: number)
    local at = math.max(1, math.floor(s0 / 2) + 1)
    if line[at] == nil then return end
    local was = groundAt(x, y, z)
    if was == nil or math.abs(was - z) > 2 then return end
    local missed = 0
    for i = at, math.min(#line, at + 70), 2 do
        local q = line[i]
        local raw = q[3]
        local before = if i > at then line[i - 2].line or line[i - 2][3] else raw
        q.line = raw
        local guess = was + (if i > at then math.clamp(raw - before, -0.6, 0.6) else 0)
        local g = groundAt(q[1], q[2], was + 0.5)
        if g ~= nil and math.abs(g - was) < 1.2 then was = g; missed = 0 else was = guess; missed += 1 end
        if missed > 6 then break end      -- not known any more: as the line says
        if math.abs(was - raw) > 1.5 then
            q[3] = was
            if line[i + 1] ~= nil then line[i + 1][3] = was end
        end
    end
end
-- Seconds until we are past that one and back in, on the throttle all the way: we still gain speed while we pass
-- Room in our own lane right beside us: nobody next to us or just behind, and far enough to the next one to slow down for it
function street.slot(list: any, v: number): boolean
    local passed = false
    for _, q in list do
        if math.abs(q.o) < 2 then
            if q.s <= 0 then
                if q.s > -(q.long + 2.4 + 1.2 + math.max(0, q.v - v) * 0.7) then return false end
                if q.s > -60 then passed = true end
            elseif q.s - q.long - 2.4 < 4 + math.max(0, v - q.v) ^ 2 / 16 then return false end
        end
    end
    return passed
end
function street.between(list: any, next: any): boolean      -- past one in our lane, and a gap of at least 14 m between that one and the next
    if next.s < next.long + 2.4 then return false end
    for _, q in list do if math.abs(q.o) < 2 and q.s < -q.long * 0.5 and q.s > -45 and next.s - q.s - next.long - q.long > 14 then return true end end
    return false
end
function street.pastIn(q: any, v: number): number
    local far, more = math.max(0, q.s + q.long + 4), v - q.v
    local pull = if v < street.STREET_PASS * 1.2 then street.pull * 0.85 else 0
    if pull > 0 then return (math.sqrt(math.max(0, more) ^ 2 + 2 * pull * far) - math.max(0, more)) / pull + math.max(0, -more) / pull end
    return if more > 1 then far / more else 99
end
-- Our lane or the shoulder ends and there is traffic beside us: which speed brings us beside a gap. Never far below theirs, or everybody behind closes it
function street.zip(list: any, o: number, v: number): number?
    local near = nil :: any
    for _, c in list do if math.abs(c.o - o) < 2.2 and c.v > -1 and c.s > -30 and c.s < 30 and (near == nil or math.abs(c.s) < math.abs(near.s)) then near = c end end
    if near == nil then return nil end
    if near.s < -1.5 and v >= near.v - 1 then      -- we are ahead of it already: on, and in before it, when there is room
        local free = true
        for _, c in list do if math.abs(c.o - o) < 2.2 and c.s > -1.5 and c.s < 14 then free = false end end
        if free then return near.v + 5 end
    end
    return math.max(near.v - (if near.s > 7 then 1 else 3.5), 2.5)      -- behind it
end
-- In a small gap: in the middle of it, not back to the distance we like and onto the one behind. The speed for that, nil when nobody is close behind
function street.inGap(list: any, o: number): number?
    local front, back = nil :: any, nil :: any
    for _, c in list do
        if math.abs(c.o - o) < 2 and c.v > 2 then
            if c.s > 2 then if front == nil or c.s < front.s then front = c end
            elseif c.s < -2 and c.s > -9 then if back == nil or c.s > back.s then back = c end end
        end
    end
    if front == nil or back == nil or front.s < 6.5 or front.s > 30 then return nil end
    return front.v + math.clamp((front.s + back.s) * 0.35, -2, 3)
end
-- The gaps between these, wide enough for "need" on both sides of our middle: the middles, nearest to "at" first. For the street and for the highway alike
function street.soon(list: any, o: number, v: number): boolean      -- somebody slow in that lane, within six seconds
    for _, c in list do if c.s > 0 and c.s < 130 and math.abs(c.o - o) < 2 and c.v > 3 and c.s < (v - c.v) * 6 then return true end end
    return false
end
function street.openings(taken: any, need: number, at: number): (any, any)      -- and the second: right beside them, where there is nobody. Of the time held up there was room beside them 80%, between two of them 26% (2026-12-28)
    table.sort(taken, function(a, b) return a[1] < b[1] end)
    local found, seen, last, by = {}, {}, nil :: any, {}
    for _, w in taken do
        if last == nil then table.insert(by, w[1] - need) elseif w[1] - last[2] >= 6 then table.insert(by, last[2] + need) table.insert(by, w[1] - need) end
        if last ~= nil and w[1] - last[2] < 6 then
            local fits = w[1] - last[2] >= 2 * need
            if fits then table.insert(found, (w[1] + last[2]) / 2) end
            if w[1] - last[2] > 0.7 then table.insert(seen, { last[3], w[3], fits, last[2], w[1] }) end
        end
        if last == nil or w[2] > last[2] then last = w end
    end
    if street.dev and #seen > 0 then street.holes = { at = street.now or 0, seen = seen, need = need } end      -- for the live view
    if last ~= nil then table.insert(by, last[2] + need) end
    local function nearer(a, b) return math.abs(a - at) < math.abs(b - at) end
    table.sort(found, nearer) table.sort(by, nearer)
    return found, by
end
-- Between two lanes, past cars that nearly drive side by side: a line past everybody in the group, a bit to the one side and then to the other, as the player does it.
-- lo, hi: the middles of the two lanes. v: our speed all the way. aside: how fast we go to the side now. Where to steer for, 0.6 s ahead as the wheel needs that long, and which lane is free after it; nil when it does not fit
function street.thread(list: any, lo: number, hi: number, y0: number, aside: number, v: number, half: number, spare: number, split: number?, far: boolean?, now: number?): (number?, number)
    -- now: our speed at this moment, when we still have to get up to v. That is for a gap at a slant: past the nose of the one beside us and behind the tail of the one ahead, all at one speed.
    -- Then everybody counts by his real length. Only sideways it was 1.8 m and too narrow, with 7 m between them lengthwise (the player, 2026-12-28)
    local lag = if now ~= nil then math.max(0, v - now) else 0
    local quick = if now ~= nil then 0.12 else 0.2      -- metres to the side in 0.1 s: at town speeds it really does 1.2 a second
    local function run(time: number): number      -- metres we fall short of v all the way
        if lag <= 0 then return 0 end
        local ramp = lag / 5
        return if time < ramp then lag * time - 2.5 * time * time else lag * ramp / 2
    end
    local mid, group, last = split or (lo + hi) / 2, {}, 0      -- split: who is to the left of it stays left of us
    local all = {}
    for _, c in list do if c.o > math.min(lo, y0) - 3.4 and c.o < math.max(hi, y0) + 3.4 and c.s > -6 and c.s < (if now ~= nil then 32 else 260) and not (c.guess and spare < 0) then table.insert(all, c) end end
    table.sort(all, function(a, b) return a.s < b.s end)
    local tail = if far then 75 else 25
    for _, c in all do
        if c.s - tail > 40 then break end      -- the group ends: room enough behind it
        tail = math.max(tail, c.s)
        local more = v - c.v
        if more < (if now ~= nil then 1.5 else 4) or more > 42 then if c.s > 0 then return nil, 0 end continue end
        table.insert(group, c)
        last = math.max(last, (c.s + 6 + run(9)) / more)
    end
    if #group == 0 or last > 7 then return nil, 0 end
    local n = math.max(8, math.ceil(last / 0.1))
    street.work += n * (6 + #group * 3)
    local from, to, bound = { [0] = y0 }, { [0] = y0 }, {}
    for k = 1, n do
        local l, h = math.min(lo, y0), math.max(hi, y0)      -- from further off it first has to get there
        for _, c in group do
            if math.abs(c.s - (v - c.v) * k * 0.1 + run(k * 0.1)) < (if now ~= nil and c.l ~= nil then c.l + (street.ownLong or 2.4) + 0.4 else 5.9) then
                local room = (c.w or 1) + half + spare
                if c.o > mid then h = math.min(h, c.o - room) else l = math.max(l, c.o + room) end
            end
        end
        local step = if k <= 3 then 0.06 else quick      -- 2 m a second to the side, and it takes a moment to begin
        local drift = if k <= 3 then aside * 0.1 else 0
        local a, b = math.max(from[k - 1] + drift - step, l), math.min(to[k - 1] + drift + step, h)
        if a > b then return nil, 0 end
        local more = if spare < 0.1 then (h - l) / 2 else math.min(0.15, (h - l) / 2)      -- the last way out: in the middle
        from[k], to[k], bound[k] = a, b, { l + more, math.max(l + more, h - more) }      -- in the middle the two are the same, but for the rounding: that ended a drive at 135 km/h (2026-12-28)
    end
    local free = nil :: number?      -- after it one of the two lanes has to be open
    for _, o in (if math.abs(to[n] - lo) < math.abs(to[n] - hi) then { lo, hi } else { hi, lo }) do
        local ok = true
        for _, c in list do
            local s = c.s - (v - c.v) * n * 0.1 + run(n * 0.1)
            if math.abs(c.o - o) < 2.2 and s > -7 and s < 12 + math.max(0, v - c.v) ^ 2 / 14 then ok = false break end
        end
        if ok then free = o break end
    end
    if free == nil then return nil, 0 end
    local y = math.clamp(free, from[n], math.max(from[n], to[n]))
    local want = y
    for k = n - 1, 1, -1 do
        y = math.clamp(math.clamp(y, bound[k][1], bound[k][2]), math.max(from[k], y - quick), math.max(math.min(to[k], y + quick), math.max(from[k], y - quick)))
        if k == (if now ~= nil then 10 else 6) then want = y end      -- at town speeds the car follows 0.7 s later
    end
    return want, free
end
local function highTick(dt: number): boolean
    highClock += dt
    highAge += dt
    if high == nil and (wayNew < 9 or highAge > 1.2) then return false end
    if high == nil and street.isTwoWay() and street.now - (street.heldAt or -99) < 12 then return false end      -- behind somebody on a road with one lane each way: that is for the street driver
    if drift ~= nil then
        local ped = call("PLAYER::PLAYER_PED_ID", "->h")
        local car = if ped ~= nil then call("PED::GET_VEHICLE_PED_IS_USING", "h,b->h", ped, false) else nil
        if high ~= nil and car ~= nil and vise.native.handle_valid(car) and driftGo(dt, ped, car) then return true end
        drift = nil
        if high ~= nil then      -- and on from where we are
            high.wait = 0; high.own = false; high.rest = 2; high.goal = nil; high.hard = nil
            local x, y = vec("ENTITY::GET_ENTITY_COORDS", "h,b->v3", car, true)
            if x ~= nil then local _, o = onWay(x, y); high.now = o end      -- and back to the lane we had
        end
    end
    if high ~= nil and high.bend ~= nil and high.bend.jobs ~= nil then
        local ped = call("PLAYER::PLAYER_PED_ID", "->h")
        bendLook(if ped ~= nil then call("PED::GET_VEHICLE_PED_IS_USING", "h,b->h", ped, false) else nil)
    end
    if high ~= nil then high.age += dt; high.wait -= dt end
    if high ~= nil and high.own then
        local ped = call("PLAYER::PLAYER_PED_ID", "->h")
        local car = if ped ~= nil then call("PED::GET_VEHICLE_PED_IS_USING", "h,b->h", ped, false) else nil
        if car == nil or not vise.native.handle_valid(car) or not highSteer(dt, car) then high.own = false; high.never = true end
    end
    if high ~= nil and high.wait > 0 then return true end
    local ped = call("PLAYER::PLAYER_PED_ID", "->h")
    local car = if ped ~= nil then call("PED::GET_VEHICLE_PED_IS_USING", "h,b->h", ped, false) else nil
    if car == nil or not vise.native.handle_valid(car) then return high ~= nil end
    local speed = call("ENTITY::GET_ENTITY_SPEED", "h->f32", car) or 0
    local px, py, pz = vec("ENTITY::GET_ENTITY_COORDS", "h,b->v3", car, true)
    if px == nil then return high ~= nil end
    local s0, o0, wx, wy = onWay(px, py)
    if high == nil then
        local fx, fy = vec("ENTITY::GET_ENTITY_FORWARD_VECTOR", "h->v3", car)
        if speed < 12 or math.abs(o0) > 14 or fx == nil or fx * wx + fy * wy < 0.95 then return false end
        passLoose()
        high = { age = 0, wait = 0, off = math.floor(o0 / HIGH_LANE + 0.5) * HIGH_LANE,      -- the middle of a lane, not where we happen to be
             now = o0, rest = 1, changes = 0, most = 0, stood = 0 }
        street.log(string.format("gps_tools: highway: we drive, at %.0f, %.0f, %.1f m/s, %.1f m beside the line", px, py, speed, o0))
    end
    local h = high
    h.wait = 0.2; h.rest -= 0.2; h.most = math.max(h.most, speed)
    h.stood = if speed < 2 then h.stood + 0.2 else 0
    if wayNew < 5 or highAge > 1.2 then highEnd(ped, "off it", speed) return true end
    if h.stood > 2 or math.abs(o0 - h.now) > 9 then passRest = 4; highEnd(ped, if h.stood > 2 then "stands still" else "off the line", speed) highWay, wayRaw, wayNew = {}, {}, 0 return true end
    local list = {}
    for _, c in carsAround(car, HIGH_SEE) or {} do
        local s, o, cx, cy = onWay(c.x, c.y)
        local along, over, still = c.vx * cx + c.vy * cy, c.vy * cx - c.vx * cy, c.vx * c.vx + c.vy * c.vy < 1
        if street.passHigh(c, s - s0, o, along, over, speed, h.off, 6.5 + speed * 0.38) then continue end
        if along > 5 and math.abs(over) < 1.5 and s - s0 > -20 and s - s0 < 90 and math.abs(o) < 14 then street.mark(c.x, c.y, c.vx, c.vy) end
        local long, wide = sizeOf(c.car)
        if math.abs(o) < 25 then table.insert(list, { s = s - s0, o = o, v = along, still = still, w = math.min(wide, 1.6), l = long, car = c.car }) end
        if still and math.abs(o) < 25 and long < 6 and c.hx ~= nil then      -- stands at an angle: wider
            local nose, aside = math.abs(c.hx * cx + c.hy * cy), math.abs(c.hy * cx - c.hx * cy)
            if aside > 0.15 then list[#list].w = math.min(nose * wide + aside * long, 2.1) end end
        local hx, hy = vec("ENTITY::GET_ENTITY_FORWARD_VECTOR", "h->v3", c.car)
        if hx ~= nil and (long > 3.6 or wide > 1.6) then      -- a truck, a plane: not one point but its whole size
            for i = -1, 1, math.min(1, 3.5 / long) do for k = -1, 1, if wide > 1.6 then math.min(1, 2.5 / wide) else 2 do
                local s2, o2 = onWay(c.x + hx * i * (long - 2) - hy * k * (wide - 0.9), c.y + hy * i * (long - 2) + hx * k * (wide - 0.9))
                if math.abs(o2) < 25 then table.insert(list, { s = s2 - s0, o = o2, v = along, still = still }) end
            end end
        end
        if math.abs(over) > 0.5 and math.abs(over) <= 2.5 and along > 3 and s - s0 > -15 and s - s0 < 120 then      -- changing lanes: it takes the lane it goes to as well
            table.insert(list, { s = s - s0, o = o + math.clamp(over * 2, -3.5, 3.5), v = along, still = false, guess = true })
        end
        if math.abs(over) > 2.5 and s > s0 and speed > 3 then      -- crossing our way: where it will be when we are there
            local later = math.min((s - s0) / speed, 6)
            for i = -1, 1, math.min(1, 2 / long) do table.insert(list, { s = s - s0, o = o + over * later + i * long, v = along, still = false }) end
        end
    end
    h.car = car; street.me = car
    -- One lane each way: the lane beside ours is for those who come towards us, however free it looks. Remembered for a while, as metres beside the line
    for _, c in list do
        if c.s > -10 and c.s < wayLong - s0 - 15 and c.o - h.off > 2 and c.o - h.off < 6.5 and h.hard == nil and math.abs(h.now - h.off) < 1 then
            if c.v < -5 then street.twoWay(c.o) end
        end
        if c.v > 5 and c.l ~= nil and c.s > -20 and c.s < 80 and math.abs(c.o - h.off) > 2.8 and math.abs(c.o - h.off) < 5.5 then h.withUs = h.age if c.o > h.off then h.withLeft = h.age end end      -- somebody going our way beside us: more than one lane is ours
    end
    waySeen = { from = math.max(0, math.floor(s0 / WAY_STEP)) * WAY_STEP }
    local room = true      -- to slide a little: nobody beside us or just ahead, and road on both sides for more than our own width
    for _, c in list do if math.abs(c.o - o0) < 6 and c.s > -8 and c.s < 15 + speed * 0.5 then room = false break end end
    for _, side in { -2.6, 2.6 } do
        local x, y = wayAt(s0 + speed * 0.5, h.off + side)
        if room and call("PATH::IS_POINT_ON_ROAD", "v3->b", x, y, wayHeight(s0 + speed * 0.5, pz) or pz) ~= true then room = false end
    end
    local function tight(s: number): boolean
        local z = wayHeight(s, pz)
        if z == nil then return false end
        for _, side in { -2.8, 2.8 } do
            local x, y = wayAt(s, h.off + side)
            if call("PATH::IS_POINT_ON_ROAD", "v3->b", x, y, z) == true then return false end
        end
        return true
    end
    local top = if h.own then wayTop(s0, grip.is * (if room then 1 else 0.85), tight, grip.is * 0.82) else wayTop(s0, if room then street.HIGH_SLIDE else street.HIGH_GRIP, tight)
    h.lim = "the road: a bend or its end"
    local space = if street.rough then 6.5 + speed * 0.38 else 8 + speed * 0.6
    local wayEnd = 0
    for i = 2, #highWay do wayEnd += math.sqrt((highWay[i][1] - highWay[i - 1][1]) ^ 2 + (highWay[i][2] - highWay[i - 1][2]) ^ 2) end
    wayEnd -= s0
    local function pace(o: number): number      -- how fast that lane lets us go on, now and in the seconds to come
        local best = top
        for _, c in list do      -- everybody in it, not only the first: a queue further on counts as well
            if c.s > 2 and math.abs(c.o - o) < 2 and not (c.v < -3 and (c.s > 120 or c.s > wayEnd - 15)) then      -- one coming our way that far off is on the other side, beyond a bend
                best = math.min(best, math.max(0, c.v) + math.max(0, c.s - 4.8 - space) / HIGH_AHEAD)
            end
        end
        return best
    end
    local here = pace(h.off)
    if h.hard ~= nil and math.abs(h.off) < 1.5 then h.hard = nil end      -- the game counts it as a lane after all
    h.ending = if h.hard == nil and math.abs(h.off) > 1.5 and laneStops(s0, h.off, pz, math.max(40, speed * (if street.rough and speed > 25 then 4.5 else 3.5))) then (h.ending or 0) + 1 else 0
    local ends = h.ending > (if street.rough and speed > 25 then 1 else 3)      -- our lane stops there, or leaves the highway; one look alone is wrong now and then
    local function sideFree(o: number): boolean      -- nobody beside us there, or coming up from behind, or that we would run into
        for _, c in list do
            if math.abs(c.o - o) < 2.2 and c.s > (if street.rough then -(6 + math.max(0, c.v - speed) * 0.9) else -(7 + math.max(0, c.v - speed) * 3)) and c.s < 7 + math.max(0, speed - c.v) * (if street.rough then 1.1 else 1.5) then return false end
        end
        return true
    end
    local function mustFree(o: number): boolean      -- the same when we have to go there: they brake a bit for us, and we for the one in front
        if not street.rough then return sideFree(o) end
        for _, c in list do
            if math.abs(c.o - o) < 2.2 and c.s > -(5.6 + math.max(0, c.v - speed) * 0.7) and c.s < 6.3 + math.max(0, speed - c.v) ^ 2 / 14 then return false end
        end
        return true
    end
    -- Somebody comes towards us in this lane: it is not ours. That happens when the game's driver was passing somebody over there as we took the wheel. To the right, at once
    local function facing(o: number): boolean
        local near, ours = 1e9, 1e9
        for _, c in list do
            if c.s > 0 and math.abs(c.o - o) < 2.2 then
                if c.v < -5 and c.s < wayEnd - 15 then near = math.min(near, c.s) elseif c.v > 3 then ours = math.min(ours, c.s) end
            end
        end
        return near < ours and near < (speed + 25) * 3.5      -- behind somebody who goes our way it is our lane after all; at the end of the line it is on another road
    end
    -- Something solid straight ahead: beside it, on the side nearest to the line, and slower as long as it is in the way. Two looks in a row have to see it
    if street.rough and h.hard == nil and h.slip == nil and speed > 8 then
        h.look = (h.look or 0) - 0.2
        if h.look <= 0 then
            h.look = 0.4
            local at = street.post(car, s0, h.off, pz, speed, o0)
            h.posts = if at ~= nil then (h.posts or 0) + 1 else 0
            h.post = if at ~= nil and h.posts > 1 then s0 + at else nil
            if h.post ~= nil and at ~= nil then
                local to, best = nil :: number?, 1e9
                for _, side in { 2.4, -2.4, 3, -3, HIGH_LANE, -HIGH_LANE, 5, -5 } do
                    local o = h.off + side
                    local cost = math.abs(o) + math.abs(side) * 0.5 + (if laneRoad(s0, o, pz, math.min(speed, 20)) then 0 else 6)
                    if cost < best and mustFree(o) and not (street.isTwoWay() and o > street.twoO - 2) and street.post(car, s0, o, pz, speed, o0, 1.8) == nil then to, best = o, cost end
                end
                if h.age > (h.postSaid or -9) + 3 or to ~= nil then
                    h.postSaid = h.age
                    street.log(string.format("gps_tools: highway: something solid in our lane in %.0f m at %.0f, %.0f, %.1f m/s: %s", at, px, py, speed, if to ~= nil then string.format("to %.1f m beside the line from %.1f", to, h.off) else "no way beside it, slower"))
                end
                if to ~= nil then h.off, h.goal, h.rest, h.quick, h.post, h.posts = to, nil, 2.5, 2.5, nil, 0; h.changes += 1 end
            end
        end
        if h.post ~= nil then top = math.min(top, math.max(6, math.sqrt(math.max(0, 14 * (h.post - s0 - 10))))) end
        if h.post ~= nil and top < speed then h.lim = "the lane splits" end
    end
    h.quick = (h.quick or 0) - 0.2
    h.faced = if h.hard == nil and facing(h.off) then (h.faced or 0) + 1 else 0
    if h.faced > 1 and h.quick <= 0 then
        local _, right = laneWide(s0 + 10, pz)
        local _, further = laneWide(s0 + 15 + speed, wayHeight(s0 + 15 + speed, pz) or pz)
        right = math.min(right, further)
        for k = 1, 3 do
            local o = h.off - HIGH_LANE * k
            if right < 1 - o then break end      -- a ramp of one lane: nowhere to go
            if not facing(o) and sideFree(o) then
                street.log(string.format("gps_tools: highway: somebody comes towards us at %.0f, %.0f: %.0f m to the right", px, py, HIGH_LANE * k))
                h.off, h.goal, h.rest, h.quick = o, nil, 3, 3
                break
            end
        end
    end
    if h.quick > 0 then here = pace(h.off) end
    if h.hard ~= nil then      -- on the hard shoulder: back into the lane as soon as that goes on as well, or when the strip ends
        local lane = h.off - h.hard
        local need = math.min(15 + speed * speed / 12, 112)
        local _, half = sizeOf(car)
        local left = if h.fit then street.fits(nil, s0, h.off, half + 0.1, pz, need + 20) else stripFree(car, s0, h.off, lane, pz, need + 20)      -- always further than it needs: with 90 m at most it always seemed to end above 110 km/h, and the car went back at once (2026-12-28)
        local room = if left < need then mustFree(lane) else sideFree(lane)
        if left >= need and not h.fit and (h.idle or 0) > 1 and math.abs(h.hard) < 3.7 and stripFree(car, s0, h.off + math.sign(h.hard) * 0.7, lane, pz, need) >= need then      -- held by one that sticks out over it: a bit further out, past it
            h.hard += math.sign(h.hard) * 0.7; h.off += math.sign(h.hard) * 0.7; h.idle = 0
            street.log(string.format("gps_tools: highway: further out on the shoulder at %.0f, %.0f, %.1f m/s", px, py, speed))
        end
        local vain = (h.idle or 0) > 2.5      -- no faster than the lane beside it: a fifth of the time on the shoulder (2026-12-28)
        if vain then h.tried = h.age + 6 end
        if room and (left < need or vain or (pace(lane) > math.min(street.HARD, pace(h.off) - 1) and h.age - (h.hardAt or -9) > 2)) then      -- not back at once: it went to and fro within 7 m, four times in a row (2026-12-28)
            street.log(string.format("gps_tools: highway: back from the shoulder at %.0f, %.0f, %.1f m/s, %.0f m of it left", px, py, speed, left))
            h.off = lane; h.hard = nil; h.rest = 1.5
        else
            top = math.min(top, street.HARD_TOP, math.sqrt(12 * math.max(0, left - 8))) if top < speed then h.lim = "the shoulder" end
            if street.rough and left < need + 15 then      -- it ends soon: beside a gap in time, not only at the end
                local z = street.zip(list, lane, speed)
                if z ~= nil then
                    top = math.min(top, math.max(z, math.sqrt(z * z + 12 * math.max(0, left - 30))))
                    if h.age > (h.zipped or 0) then h.zipped = h.age + 3 street.log(string.format("gps_tools: highway: the shoulder ends in %.0f m, looks for a gap at %.0f, %.0f, %.1f m/s, aims for %.1f", left, px, py, speed, z)) end
                end
            end
            if peopleAhead(car, 10 + speed * 2) then top = math.min(top, 4); h.lim = "somebody on foot" end
        end
    elseif h.goal ~= nil and not ends and h.slip == nil then      -- two or more lanes over: on to the next one, as long as it still pays
        local o = h.off + (if h.goal > h.off then HIGH_LANE else -HIGH_LANE)
        if street.isTwoWay() and o > street.twoO - 2 or math.abs(h.goal - h.off) < 1 or pace(h.goal) < here + 2 or h.rest < -3 or not laneRoad(s0, o, pz, speed) then h.goal = nil; h.rest = 2
        elseif math.abs(h.now - h.off) < 1.2 and sideFree(o) and street.island(car, s0, h.off, o, pz, speed) ~= nil then h.goal = nil; h.rest = 1
        elseif math.abs(h.now - h.off) < 1.2 and sideFree(o) then
            h.off = o; h.changes += 1; h.rest = 0.4
            if math.abs(h.goal - o) < 1 then h.goal = nil; h.rest = if street.rough then 1.2 else 3 end
        end
    elseif h.slip == nil and math.abs(h.now - h.off) < 0.5 and (ends or (h.rest <= 0 and here < top - (if street.rough then 1 else 2) and here < speed + (if street.rough then 7 else 3))) then      -- only when somebody holds us up, or will within seconds: otherwise we stay where we are
        local best, to = here + (if street.rough then 2.5 else 4), nil :: number?
        local notes, aim = "", nil :: number?
        local later, gain = nil :: number?, here + (if ends then 1e9 else 3.5)      -- a faster lane beyond somebody beside us: there as soon as that one is out of the way. Only that was free in 21 of 100 times held up (2026-12-28)
        h.wide = {}
        for _, side in { HIGH_LANE, -HIGH_LANE } do
            local back = math.abs(h.off + side) < math.abs(h.off)      -- towards the line again: as soon as that costs nothing, there our road surely goes on
            local first = h.off + side
            local free = (if ends then mustFree(first) else sideFree(first)) and not (street.isTwoWay() and first > street.twoO - 2)
            if ends then
                if free and (back or to == nil) and (back or laneRoad(s0, first, pz, speed)) then best, to, aim = pace(first), first, nil end
            else
                notes ..= if side > 0 then " left" else " right"
                local taken = false
                for k = 1, 4 do      -- every lane on that side, not only the next one: a bit less for each one further on
                    local o = h.off + side * k
                    local p = pace(o)
                    local say = if street.isTwoWay() and o > street.twoO - 2 then "towards us" elseif k == 1 and not free then "a car beside us" elseif not laneRoad(s0, o, pz, speed) then "no road" else string.format("%.0f", p)
                    notes ..= (if k > 1 then ", " else " ") .. (if say == "no road" and (street.noRoad or 0) > 24 then string.format(if street.slim then "too narrow in %.0f m" else "ends in %.0f m", street.noRoad) elseif say == "no road" and street.slim then "too narrow" else say)
                    table.insert(h.wide, { o, if say == "a car beside us" then "-beside" elseif say == "no road" or say == "towards us" then "-" else (if p > here + 2.5 then "+" else "=") .. (if p >= top - 0.5 then "free" else string.format("%.0f", p * 3.6)) })
                    if say == "no road" or say == "towards us" or (say == "a car beside us" and not (street.rough and laneRoad(s0, o, pz, speed))) then break end
                    if say == "a car beside us" then taken = true continue end
                    if taken then
                        if p - 1.5 * (k - 1) > gain and laneRoad(s0, o, pz, math.min(80, speed * 2 + 14)) then gain, later = p - 1.5 * (k - 1), o end
                        continue
                    end
                    if p - 1.5 * (k - 1) > best and laneRoad(s0, o, pz, math.min(80, speed * 2 + 14)) then best, to, aim = p - 1.5 * (k - 1), first, o end
                    if p < math.min(here, speed) - 3 then      -- somebody slower in between: not past that one, unless it is far enough to cross that lane behind it
                        local near = 1e9
                        for _, c in list do if c.s > -8 and math.abs(c.o - o) < 2.2 then near = math.min(near, (c.s - 9) / math.max(1, speed - c.v)) end end
                        if not street.rough or near < 3.2 then break end
                    end
                end
                notes ..= ";"
            end
        end
        h.notes, h.notesAt = notes, h.age
        if to == nil and later ~= nil and not ends then      -- two seconds for it, then it looks again
            h.goal, h.rest = later, -1
            if h.age > (h.laterAt or 0) then h.laterAt = h.age + 2 street.log(string.format("gps_tools: highway: wants to %.1f m beside the line from %.1f at %.0f, %.0f, %.1f m/s, that lane %.0f, this one %.0f, waits for the one beside us", later, h.off, px, py, speed, gain, here)) end
        end
        if to ~= nil then
            local at = street.island(car, s0, h.off, to, pz, speed)
            if at ~= nil and (not ends or street.island(car, s0, h.off, h.off, pz, speed) == nil) then      -- our own lane is no better: then all the same
                to, aim, h.rest = nil, nil, 0.5
                if h.age > (h.island or 0) then h.island = h.age + 3 street.log(string.format("gps_tools: highway: something solid between the lanes in %.0f m, stays in its lane at %.0f, %.0f, %.1f m/s", at, px, py, speed)) end
            end
        end
        if to ~= nil then
            local l, r = laneWide(s0 + 15, pz)
            street.log(string.format("gps_tools: highway: to %.1f m beside the line from %.1f at %.0f, %.0f, %.1f m/s, that lane %.0f, this one %.0f%s; road %.0f left, %.0f right; aims for %.1f", to, h.off, px, py, speed, best, here, if ends then ", it ends" else "", l, r, aim or to))
            if street.dev and not laneRoad(s0, to, pz, speed, true) then street.log(string.format("gps_tools: highway: that lane is there by its asphalt, not by the road map, at %.0f, %.0f", px, py)) end
            h.goal = if aim ~= nil and aim ~= to then aim else nil; h.off = to; h.rest = if h.goal ~= nil then 0.35 elseif street.rough then 1.2 else 3; h.changes += 1
        elseif speed < 35 and h.age > (h.told or 0) then
            h.told = h.age + 4
            street.log(string.format("gps_tools: highway: stays in its lane at %.0f, %.0f, %.1f m/s, this lane %.0f:%s", px, py, speed, here, notes))
        end
        local straight, wideL, wideR = true, laneWide(s0 + 10, pz)
        for s = s0, s0 + 60 + speed * 3, 20 do if math.abs(wayBend(s, 40)) > 0.006 then straight = false end end      -- a ramp or a bend: not over the shoulder there
        if to == nil and h.goal == nil and not ends and straight and not street.isTwoWay() and not (street.rough and street.GHOST >= 3) and (street.rough or wideL + wideR > 5.5) and here < street.HARD and speed < (if street.rough then 62 else street.HARD + 3) and h.age > (h.tried or 0) then      -- every lane slow: past them over the hard shoulder, where there is one
            h.tried = h.age + 0.5
            local sides, reasons, fit = { -HARD_OFF, HARD_OFF } :: any, "", {} :: any
            local always = speed < street.HARD + 3 and (wideL + wideR > 5.5 or here < 3 or h.age - (h.withUs or -99) < 20)
            if street.rough then      -- and just as far out as it takes to get past that one: 2.3 m is enough where 3 does not fit (the player, 2026-12-28)
                table.insert(sides, -3); table.insert(sides, 3)
                local _, half = sizeOf(car)
                if not always then sides = {} end
                local first = nil :: any
                for _, c in list do if c.s > 2 and c.l ~= nil and math.abs(c.o - h.off) < 1.8 and (first == nil or c.s < first.s) then first = c end end
                local far = 40 + speed * 1.6
                if first ~= nil and first.s < far - 10 then for _, way in { 1, -1 } do
                    if way < 0 or h.age - (h.withLeft or -99) < 20 then
                        local o = street.rim(nil, s0, first, first.w, way, pz, far, half, speed - first.v)
                        if o ~= nil and math.abs(o - h.off) > 0.9 then table.insert(sides, 1, o - h.off); fit[o - h.off] = far end
                    end
                end end
                if first ~= nil and always and h.age - (h.withUs or -99) < 20 then
                    for _, way in { -1, 1 } do
                        local side = first.o + way * math.max(2.25, first.w + half + 0.35) - h.off
                        if side * way > 1.6 and side * way < 2.9 then table.insert(sides, side) end
                    end
                end
            end
            for _, side in sides do
                local o = h.off + side
                local need = math.max(if street.rough then 35 + speed * 1.6 else 45 + speed * 2, 45 + speed * speed / 12)      -- well more than what sends us back into the lane
                local flat = 0
                local no = if not sideFree(o) then "somebody there" elseif pace(o) <= here + (if street.rough then 4 else 6) then "no faster" elseif fit[side] == nil and math.abs(side) >= 3 and laneRoad(s0, o, pz, 10, true) then "a lane" elseif peopleAhead(car, need) then "people" else nil
                if no == nil and fit[side] == nil then flat = stripFree(car, s0, o, h.off, pz, need); if flat < need then no = string.format("%.0f of %.0f m", flat, need) end end
                reasons ..= string.format(" %.1f %s;", side, no or "goes")
                if no == nil then

                    street.log(string.format("gps_tools: highway: over the shoulder on the %s at %.0f, %.0f, %.1f m/s, this lane %.0f", if side > 0 then "left" else "right", px, py, speed, here))
                    h.off = o; h.hard = side; h.fit = fit[side] ~= nil; h.hardAt = h.age; h.idle = 0; h.changes += 1; to = o
                    if h.fit then street.log("gps_tools: highway: through the measured gap at the edge") end
                    break
                end
            end
            if street.dev and to == nil and h.age > (h.edgeSaid or 0) then h.edgeSaid = h.age + 4 street.log(string.format("gps_tools: highway: not over the edge at %.0f, %.0f, %.1f m/s:%s", px, py, speed, reasons)) end
        end
        if to == nil and ends and (street.rough or not laneRoad(s0, h.off, pz, speed * 0.5)) then      -- somebody is there: beside a gap, until there is room
            local _, left = laneStops(s0, h.off, pz, math.max(40, speed * (if street.rough and speed > 25 then 4.5 else 3.5)))
            local z = if street.rough then street.zip(list, h.off + (if h.off > 0 then -HIGH_LANE else HIGH_LANE), speed) else nil
            if z ~= nil then top = math.min(top, math.max(z, math.sqrt(z * z + 12 * math.max(0, left - 45 - speed)))) elseif left < 8 + speed then top = math.min(top, math.max(4, speed - 6)) end if top < speed then h.lim = "our lane ends" end
            if z ~= nil and h.age > (h.zipped or 0) then h.zipped = h.age + 3 street.log(string.format("gps_tools: highway: our lane ends, looks for a gap at %.0f, %.0f, %.1f m/s, aims for %.1f", px, py, speed, z)) end
        end
    end
    if h.own and h.hard == nil and h.age > 2 and street.isTwoWay() and math.abs(h.now) < 1.2 and street.age < 1 and #street.raw > 2 and not street.never then
        local gap, slow = laneFront(list, h.off)
        if gap ~= nil and gap < 25 + speed * 2.4 and slow < top - 2 then street.heldAt = street.now; highEnd(ped, "off it", speed) return true end
    end
    local aside = if street.rough and speed > 20 and (h.hard == nil or h.fit) then math.clamp(0.45 + (speed - 20) * 0.03, 0.45, 0.72) else 0.45      -- the player, measured: up to 5.3 m a second to the side at 170 km/h
    if h.slip ~= nil then h.now += math.clamp(h.slip.y - h.now, -0.7, 0.7)
    else h.now += math.clamp(h.off - h.now, if h.quick > 0 then -1 else -aside, aside) end      -- 2 to 3.6 m a second to the side
    local go = top
    for _, o in { o0, h.off } do      -- the lane we are in and the one we go to: keep the distance
        local gap, v = laneFront(list, o, if h.hard ~= nil and h.fit then select(2, sizeOf(car)) else nil)
        local out = math.abs(h.off - o) + (if h.hard ~= nil and h.fit and math.abs(h.off - o) > 0.4 then 0.4 else -1.8)      -- on our way to another lane: only until we are out of this one
        if gap ~= nil then go = math.min(go, math.max(0, street.comeUp(v, gap, space, if out > 0 and (h.hard == nil or h.fit) then out else nil), if gap > 5 + speed * 0.25 and v > 3 then v - 2 else 0)) end      -- a bit close: keep up with them and drop back slowly
    end
    if go < top then h.lim = "behind somebody" end
    street.recall(h, list, s0, o0, speed, go, top)
    if h.hard ~= nil then      -- does it gain anything? Somebody close beside or before us, at our speed, and we cannot go faster
        local same = false
        for _, c in list do if c.s > -12 and c.s < 35 and math.abs(c.o - (h.off - h.hard)) < 2.2 and c.v > speed - 1.5 and c.v > 3 then same = true end end
        h.idle = if same and go < speed + 2 and h.age - (h.hardAt or -9) > 1.5 then (h.idle or 0) + 0.2 else math.max(0, (h.idle or 0) - 0.2)
    end
    if street.dev then
        local function about(o: number, name: string): string
            if math.abs(h.off - o) < 1 then return "+here" end
            local said = if h.notes ~= nil and h.age - h.notesAt < 1.2 then string.match(h.notes, name .. " ([^;,]*)") else nil
            if said ~= nil and not string.find(said, "^%d") then return "-" .. said end
            local p = pace(o)
            return if p >= top - 0.5 then "=free" else string.format("%s%.0f km/h", if p > here + 2.5 then "+" else "=", p * 3.6)
        end
        local moves = math.abs(h.now - h.off) > 0.6
        street.tell({ wide = if h.notesAt ~= nil and h.age - h.notesAt < 1.2 then h.wide else nil, v = speed, may = go, why = if go < top - 0.5 then "behind somebody" elseif h.hard ~= nil then (if top < street.HARD_TOP - 1 then "the shoulder ends soon" else "the shoulder") elseif h.post ~= nil then "something solid ahead" elseif top < 40 then "a bend ahead" else "nothing, free road", now = h.now, off = h.off, base = h.off, list = list, line = nil, s = s0, z = pz - 0.6,
            act = if h.hard ~= nil then (if h.hard > 0 then "Over the left shoulder" else "Over the right shoulder") elseif h.slip ~= nil then "Between two lanes" elseif moves then (if h.off > h.now then "To the lane on the left" else "To the lane on the right") elseif ends then "This lane ends" elseif go < top - 0.5 then "Looks for a faster lane" else "Stays in its lane",
            left = about(h.off + HIGH_LANE, "left"), right = about(h.off - HIGH_LANE, "right") })
    end
    local mid = if street.rough and h.hard == nil then street.inGap(list, h.off) else nil
    if mid ~= nil and go < mid then go = math.min(mid, top) end
    -- A bend to drift through?
    local from, to, radius, side = driftBend(s0)
    if from ~= nil and from - s0 < 110 and radius > 28 and radius < 80 then
        local fast = math.clamp(4.4 * math.sqrt(radius), 26, 42)      -- how fast it has to go in; slower and the tyres just hold, faster and it runs wide: 4 m at 32, 9 m at 35
        local far = to + 25 - s0
        local why = nil :: string?
        if math.abs(h.now - h.off) > 0.6 or h.hard ~= nil then why = "changing lanes" end
        for _, c in list do if c.s > -25 and c.s < far + 40 and math.abs(c.o - h.off) < (if not c.still then 25 elseif c.s > to + 5 - s0 then 8 else DRIFT_ROOM + 5) then why = string.format("traffic, %.0f m on, %.0f beside", c.s, c.o) break end end
        if why == nil and peopleAhead(car, far + 20) then why = "people" end
        if why == nil and math.sqrt(speed * speed + 6 * math.max(0, from - s0)) < fast * 0.84 and from - s0 < 25 + speed * 0.9 then why = string.format("too slow, %.0f of %.0f", speed, fast) end
        if why == nil then      -- flat and free on both sides, all through the bend
            local ex, ey = wayAt(to, h.off)      -- looked at once for each bend: that is a lot of looking
            if h.bend == nil or math.abs(h.bend.x - ex) > 12 or math.abs(h.bend.y - ey) > 12 then
                h.bend = { x = ex, y = ey, free = true }
                for _, q in { -DRIFT_ROOM, -DRIFT_ROOM / 2, 0, DRIFT_ROOM / 2, DRIFT_ROOM } do
                    local start = math.max(s0, from - 15)
                    if h.bend.free and stripFree(car, start, h.off + q, h.off, pz, to + 25 - start) < to + 25 - start then h.bend.free = false end
                end
                local z = groundAt(ex, ey, pz)
                if h.bend.free and z ~= nil then
                    h.bend.jobs, h.bend.open, h.bend.next, h.bend.z = {}, {}, 1, z
                    for s = math.max(s0, from - 15), to + 13, 12 do for q = -DRIFT_ROOM, DRIFT_ROOM, 1.2 do
                        local x1, y1 = wayAt(s, h.off + q)
                        local x2, y2 = wayAt(s + 12, h.off + q)
                        table.insert(h.bend.jobs, { x1, y1, x2, y2 })
                    end end
                end
            end
            if not h.bend.free then why = "no room" elseif h.bend.posts then why = "something in the way" elseif h.bend.posts == nil then why = "still looking" end
        end
        if why == nil then
            top = math.max(top, fast + 1); go = fast + 1      -- not braking for it now
            if from - s0 < 20 + speed * 0.9 and speed < fast + 2.5 then      -- on the straight already: the game's driver would brake for the bend
                local line = {} for _, q in highWay do table.insert(line, { q[1], q[2] }) end
                drift = { line = line, from = from, to = to, radius = radius, side = side, lane = h.off, age = 0, most = 0, wide = 0, through = 3.7 * math.sqrt(radius), fast = fast, look = 0 }
                street.log(string.format("gps_tools: drift: here we go at %.0f, %.0f, %.1f m/s, radius %.0f m, %.0f m long", px, py, speed, radius, to - from))
                takeWheel(ped)
                return true
            end
        elseif h.age > driftNo or driftNo > h.age + 10 then driftNo = h.age + 10; street.log(string.format("gps_tools: drift: not in the bend at %.0f m, radius %.0f m: %s", from - s0, radius, why)) end
    end
    -- Small differences are for the throttle, and a car seen for one moment only is none: no tap on the brake for those
    -- Held up and no other lane helps: between two lanes, when that fits past everybody
    if street.rough and speed > 15 and h.hard == nil and not ends and h.goal == nil and h.quick <= 0 and (h.slip ~= nil or (h.rest <= 0 and math.abs(h.now - h.off) < 0.6 and math.abs(o0 - h.now) < 0.8 and (go < top - 3 or street.soon(list, h.off, speed)))) then
        local plan, free, lane = nil :: number?, 0, 0
        local straight = true
        for s = s0, s0 + speed * 3.5, 20 do if math.abs(wayBend(s, 40)) > 0.004 then straight = false end end
        if straight then
            local _, half = sizeOf(car)
            local front, frontV = laneFront(list, h.off)
            local v = if front ~= nil and speed - frontV < 12 then math.min(top, speed + 3) else speed
            local tries = {} :: any      -- between which two lanes, and where the gap is
            if h.slip ~= nil then tries = if h.slip.goes ~= nil then {} else { { h.slip.lo, h.slip.hi, h.slip.mid } }
            else
                local near, far, taken = {}, {}, {}
                for _, c in list do if c.s > -6 and c.s < 125 and c.v < v - 3 and c.v > 3 and math.abs(c.o - h.off) < 11 then table.insert(taken, { c.o - (c.w or 1), c.o + (c.w or 1), c }) end end
                local found, by = street.openings(taken, half + 0.35, h.off)
                for i = 1, math.min(2, #by) do table.insert(found, math.min(2, #found) + 1, by[i]) end
                for _, k in { 0, -1, 1, -2 } do
                    local lo = h.off + k * HIGH_LANE
                    local hi = lo + HIGH_LANE
                    if street.isTwoWay() and hi > street.twoO - 3 then continue end      -- the other half of the road
                    local to = if k == 1 or k == -2 then far else near
                    table.insert(to, { lo, hi })
                    for i = 1, math.min(4, #found) do if found[i] > lo + 0.6 and found[i] < hi - 0.6 and math.abs(found[i] - (lo + hi) / 2) > 0.4 then table.insert(to, { lo, hi, found[i] }) end end
                end
                for _, w in near do table.insert(tries, w) end
                for _, w in far do w.far = true table.insert(tries, w) end      -- beyond the next lane: over to that one first, in time, and through the gap from there. In one go it was too late or touched (2026-12-28)
            end
            for _, w in tries do
                if plan ~= nil or street.tired() then break end
                local side = if math.abs(w[1] - h.off) > math.abs(w[2] - h.off) then w[1] - h.off else w[2] - h.off
                if w.far then
                    local first = h.off + side / 2
                    if h.age > (h.overAt or -9) + 4 and sideFree(first) and laneRoad(s0, first, pz, speed) and laneRoad(s0, h.off + side, pz, speed) then
                        local ahead = 999      -- how long until the first one there: 1.5 s to get over, and then the gap
                        for _, c in list do if c.s > 2 and math.abs(c.o - first) < 2.2 and c.v < speed then ahead = math.min(ahead, (c.s - 9) / math.max(1, speed - c.v)) end end
                        if ahead > 1.9 and street.thread(list, w[1], w[2], first, 0, v, half, 0.35, w[3], true) ~= nil then
                            street.log(string.format("gps_tools: highway: over to %.1f m for a gap beyond it, at %.0f, %.0f, %.1f m/s", first, px, py, speed))
                            h.off = first; h.rest = 0; h.overAt = h.age; h.changes += 1
                            break
                        end
                    end
                elseif h.slip ~= nil or laneRoad(s0, h.off + side, pz, speed) then
                    for _, less in { 0, 5, 10, 15 } do      -- easing off gives more time to go from the one side to the other
                        if plan == nil and (less == 0 or v - less > 18) then
                            plan, free = street.thread(list, w[1], w[2], o0, (o0 - (h.wasO or o0)) / 0.2, v - less, half, if h.slip ~= nil then 0.2 else 0.35, w[3])
                            if plan ~= nil then lane = side; go = v - less; h.gap = w end
                        end
                    end
                end
            end
            -- At a slant, when we all drive about as fast: the one beside us and the one ahead leave room lengthwise. A bit faster, and in between
            if h.slip ~= nil then if plan == nil then      -- also when it began otherwise: halfway it gave up, 26 to 20 m/s in the test
                    if h.slip.goes == nil then street.ownLong = sizeOf(car); h.slip.goes = speed end
                    for _, spare in { 0.4, 0.3, 0.2, 0.1 } do for _, less in { 0, 1.5, 3 } do      -- a bit slower gives more time to get aside
                        if plan == nil then
                            local at = math.max(h.slip.goes - less, speed - 1)
                            plan, free = street.thread(list, h.slip.lo, h.slip.hi, o0, (o0 - (h.wasO or o0)) / 0.2, at, half, spare, h.slip.mid, false, speed)
                            if plan ~= nil then go = h.slip.goes - less end
                        end
                    end end
                end
            elseif plan == nil and front ~= nil and front < 32 and speed - frontV < 4 and not street.tired() then
                street.ownLong = sizeOf(car)
                local ahead = nil :: any
                for _, c in list do if c.l ~= nil and c.s > 3 and math.abs(c.o - h.off) < 1.8 and (ahead == nil or c.s < ahead.s) then ahead = c end end
                for _, side in { HIGH_LANE, -HIGH_LANE } do
                    local by = nil :: any
                    for _, c in list do if c.l ~= nil and ahead ~= nil and c.s > -6 and c.s < ahead.s - 5 and math.abs(c.o - h.off - side) < 1.8 and (by == nil or c.s > by.s) then by = c end end
                    -- Only when that lane gets us further: not a slower one, and not for somebody who drives away from us. Both first times on the road it was that, and it gave up after 0.8 s (2026-12-28)
                    local pays = by ~= nil and by.v > ahead.v - 3 and ahead.v < speed + 1.5
                    if pays then for _, c in list do if c.s > ahead.s and c.s < 130 and math.abs(c.o - h.off - side) < 1.8 and c.v + (c.s - ahead.s - 10) / 6 < ahead.v + 2 then pays = false break end end end
                    if plan == nil and pays and not (street.isTwoWay() and h.off + side > street.twoO - 3) and laneRoad(s0, h.off + side, pz, speed) then
                        local lo, hi, mid = math.min(h.off, h.off + side), math.max(h.off, h.off + side), (by.o + ahead.o) / 2
                        for _, spare in { 0.45, 0.35, 0.25 } do for _, extra in { 3, 4, 6, 8 } do
                            if plan == nil and speed + extra < top + 2 then
                                plan, free = street.thread(list, lo, hi, o0, (o0 - (h.wasO or o0)) / 0.2, speed + extra, half, spare, mid, false, speed)
                                if plan ~= nil and math.abs(free - h.off) < 1 then plan = nil end      -- it has to end in the other lane
                                if plan ~= nil then
                                    lane, go = side, speed + extra
                                    h.gap = { lo, hi, mid, goes = go }
                                    street.slant = { by.car, ahead.car, street.now or 0 }
                                end
                            end
                        end end
                    end
                end
            end
        end
        if plan == nil and h.slip ~= nil then      -- one of them came closer: when we cannot stop behind it any more, on through the middle of what is left, that is better than into it
            local late = false
            for _, c in list do if c.s > -7 and c.s < 90 and not c.guess and math.abs(c.o - h.now) < 3.4 and c.s - 9 < math.max(0, speed - c.v) ^ 2 / 15 then late = true end end
            if late then
                local _, half = sizeOf(car)
                for _, spare in { 0.05, -0.1, -0.25, -0.4 } do
                    if plan == nil then plan, free = street.thread(list, h.slip.lo, h.slip.hi, o0, (o0 - (h.wasO or o0)) / 0.2, speed, half, spare, h.slip.mid) end
                end
                if plan ~= nil then go = speed end
            end
        end
        if plan ~= nil then
            if h.slip == nil then
                h.slip = { side = lane, at = h.age, y = plan, lo = h.gap[1], hi = h.gap[2], mid = h.gap[3], goes = h.gap.goes }
                street.log(string.format("gps_tools: highway: between two lanes at %.0f, %.0f, %.1f m/s, %.1f m to the %s%s", px, py, speed, math.abs(plan - h.off), if lane > 0 then "left" else "right", (if h.gap.goes ~= nil then ", at a slant" elseif h.gap[3] ~= nil then ", in a real gap" else "")))
            end
            h.slip.y = plan; h.slip.free = free; h.slip.missed = 0
        elseif h.slip ~= nil then
            h.slip.missed += 1
            for _, c in list do      -- somebody came in the way: behind that one, at once
                if c.s > 2 and c.s < 90 and (math.abs(c.o - o0) < 2.3 or math.abs(c.o - h.now) < 2.3) then
                    local slow = math.sqrt(math.max(0, c.v) ^ 2 + 14 * math.max(0, c.s - 4.8 - 5))
                    if slow < go then go = slow; h.lim = "somebody in the gap" end
                    if slow < speed then h.over = 2 end
                end
            end
            local close = false      -- nobody left beside us or just ahead: done
            for _, c in list do if c.s > -7 and c.s < 25 + math.max(0, speed - c.v) * 2 and math.abs(c.o - h.now) < 3.4 then close = true end end      -- those we are still coming up to as well
            if not close or h.slip.missed > 2 then
                local o = h.off + h.slip.side
                street.log(string.format("gps_tools: highway: %s at %.0f, %.0f, %.1f m/s, after %.1f s", if close then "no way on between them, back into a lane" else "through between them", px, py, speed, h.age - h.slip.at))
                if not close and h.slip.free ~= nil then h.off = h.slip.free elseif math.abs(h.now - o) < math.abs(h.now - h.off) then h.off = o end
                h.slip = nil; h.rest = 0.6; h.changes += 1
            end
        end
    else h.slip = nil end
    h.wasO = o0
    h.over = if go < speed - 0.7 then (h.over or 0) + 1 else 0
    if go < speed and (h.over < 2 or go > speed - 2) and (h.slip == nil or h.slip.goes == nil) then go = speed - 0.3 end
    -- It drives straight at a point, and brakes for one that is near. So that lies far ahead; in a bend a little to the outside, or it would cut the corner
    local bend = wayBend(s0, 60)
    -- Near makes it brake by itself in every bend (48 m/s where 56 is fine); only in a sharp one it has to be
    local far = math.clamp(math.min(speed * 2, math.sqrt(math.clamp(25 - (math.abs(bend) - 0.003) * 5000, 10, 25) / math.max(0.0001, math.abs(bend)))), math.max(18, speed * 1.1), 90)
    local off = if math.abs(h.off - h.now) < 0.5 and math.abs(bend) < 0.004 then math.clamp((o0 - h.now) * 0.8, -1.5, 1.5) else 0      -- not where we should be: back, gently
    -- Sliding: never the brake at first, that makes it worse
    local vx, vy = vec("ENTITY::GET_ENTITY_VELOCITY", "h->v3", car)
    local fx, fy = vec("ENTITY::GET_ENTITY_FORWARD_VECTOR", "h->v3", car)
    local slide = if vx ~= nil and fx ~= nil and speed > 10 then math.abs(math.deg(math.atan2(fx * vy - fy * vx, fx * vx + fy * vy))) else 0
    h.slide = math.max(h.slide or 0, slide)
    if slide > SLIDE_EASE then
        go = math.min(go, if slide > SLIDE_MUCH then speed - 4 else speed - 0.3); h.lim = "slides"
        if h.age > (h.slid or 0) then h.slid = h.age + 3; street.log(string.format("gps_tools: highway: slides %.0f degrees at %.0f, %.0f, %.1f m/s, eases off", slide, px, py, speed)) end
    end
    local x, y = wayAt(s0 + far, h.now - math.clamp(bend * far * far / 8, -2, 2) - off)
    h.go = math.max(go, 0)
    h.easy = false
    -- Where the line turns back or leaves the highway stays known when it is gone for a moment: full throttle in between, and into a U-turn at 184 km/h (2026-12-28)
    if wayLong < 285 and #wayRaw > 2 then
        local q = wayRaw[#wayRaw]
        h.turnAt = { q[1], q[2], h.age, wayNew }
    end
    if street.rough and h.turnAt ~= nil then
        local q = h.turnAt
        local ahead = if fx ~= nil then (q[1] - px) * fx + (q[2] - py) * fy else 0
        if h.age - q[3] > 3 or ahead < 5 then h.turnAt = nil
        else
            local may = math.max(math.sqrt(24 ^ 2 + 2 * HIGH_BRAKE * math.max(0, ahead - 90)), street.exitCap(ahead) or 0)
            if h.go > may + 1 then
                if h.age > (h.turnSaid or 0) then h.turnSaid = h.age + 1; street.log(string.format("gps_tools: highway: a turn in %.0f m, not seen for %.1f s (%d points, was %d): may go %.1f, wanted %.1f of %.1f, does %.1f", ahead, h.age - q[3], wayNew, q[4], may, h.go, top, speed)) end
                h.go = may; go = math.min(go, may); h.lim = "a turn or the end of the line"
            end
        end
    end
    if street.rough and go < top - 0.5 and h.hard == nil then
        local gap, slow = laneFront(list, h.off)
        h.easy = gap ~= nil and street.easy(gap - 4.8, speed, slow)
    end
    if not h.own and not h.never and math.abs(o0 - h.now) < 2 then      -- we take the wheel
        h.own, h.at, h.head, h.turn = true, o0, nil, 0
        if highSteer(0.016, car) then takeWheel(ped) else h.own, h.never = false, true end
    end
    if h.own then return true end
    passGo(ped, car, x, y, pz, math.max(go, 2), PASS_STEER)      -- not swerving by itself: we know the cars, and it did so for whoever drove beside us
    return true
end
-- Behind somebody while the game drives: the speed that keeps the distance, for the plugin, which hands it to the game's driver. It counts for a second
local function passPace(gap: number, front: number, speed: number)
    local space = PASS_SPACE + speed * 0.7
    if gap > space + 15 then return end
    vise.events.emit("gps_tools:pace", string.format('"%.1f"', math.max(2, front + (gap - space) * 0.4)))
end
-- true: we drive now, not the game
-- A turn at a crossing, in the city. "gps_tools:line": the route line itself from just behind us, "x,y,z;...". Shortly before the turn we take the wheel, slow down for how sharp it is, follow
-- the line as it was at that moment (the game draws it anew all the time), give way to who crosses, and give the wheel back after it. Overtaking and going straight on stay as they were.
local crossTick: any
do
local STREET_LOG = false
local TURN_CAR, TURN_WHEEL, TURN_LOCK = 2.8, 0.12, 34      -- metres between the axles; how firmly it is held to the bend; degrees for a full turn of the wheel
street.listener = vise.events.on("gps_tools:line", function(p: any)
    local new = {}
    for x, y, z in string.gmatch(plain(p), "(%-?[%d%.]+),(%-?[%d%.]+),(%-?[%d%.]+)") do table.insert(new, { tonumber(x), tonumber(y), tonumber(z) }) end
    -- No line for a moment: too far from it, or the game is drawing. On along the last one we had; letting go of the wheel there left us standing still for 18 seconds (2026-12-28)
    -- Only when we simply drove on since the last word: not after a teleport or in another drive
    local me = call("PLAYER::PLAYER_PED_ID", "->h")
    local hx, hy = nil, nil
    if me ~= nil then hx, hy = vec("ENTITY::GET_ENTITY_COORDS", "h,b->v3", me, true) end
    local same = hx ~= nil and street.heardX ~= nil and (hx - street.heardX) ^ 2 + (hy - street.heardY) ^ 2 < 3600 and (street.now or 0) - (street.heardAt or -9) < 2
    street.heardX, street.heardY, street.heardAt = hx, hy, street.now or 0
    if #new >= 2 then street.goneAt = nil
    elseif street.rough and same and #street.raw >= 2 then
        if street.goneAt == nil then street.goneAt = street.now or 0; street.log("gps_tools: street: the route line is gone, on along the last one") end
        if (street.now or 0) - street.goneAt < 12 then street.age = 0 return end
    end
    street.raw, street.age = new, 0
end)
-- The line, but from where the car is: beside it, and over to it within some 50 metres when nothing solid is in between. Else beside it all the way
function street.aside(car: any, line: any, s: number, o: number, z: number, v: number): any
    local function lay(back: boolean): any
        local laid, from, long = {}, s + 6 + v * 0.3, math.max(30, math.abs(o) * 4, v * 2)
        for i, q in line do
            local a, b = line[math.max(1, i - 1)], line[math.min(#line, i + 1)]
            local dx, dy = b[1] - a[1], b[2] - a[2]
            local l = math.max(0.01, math.sqrt(dx * dx + dy * dy))
            local f = if back then math.clamp(((i - 1) * 2 - from) / long, 0, 1) else 0
            local k = o * (1 - f * f * (3 - 2 * f))
            laid[i] = { q[1] - dy / l * k, q[2] + dx / l * k, q[3] }
        end
        return laid
    end
    local over = lay(true)
    local free = street.wall(car, over, s, 0, z, math.min(6 + v * 0.3 + math.max(30, math.abs(o) * 4, v * 2), (#line - 2) * 2 - s)) == nil
    return if free then over else lay(false), free
end
-- Every 2 m a point, the corners of the line rounded off
local function streetLine(raw: any): any
    local even, left = {}, 0
    for i = 1, #raw - 1 do
        local a, b = raw[i], raw[i + 1]
        local dx, dy = b[1] - a[1], b[2] - a[2]
        local l = math.sqrt(dx * dx + dy * dy)
        while l > 0.01 and left <= l do
            table.insert(even, { a[1] + dx / l * left, a[2] + dy / l * left, a[3] + (b[3] - a[3]) / l * left })
            left += 2
        end
        left -= l
    end
    for _ = 1, 3 do
        local out = {}
        for i = 1, #even do
            local far = math.min(1, i - 1, #even - i)
            local x, y, z = 0, 0, 0
            for k = i - far, i + far do x += even[k][1]; y += even[k][2]; z += even[k][3] end
            out[i] = { x / (2 * far + 1), y / (2 * far + 1), z / (2 * far + 1) }
        end
        even = out
    end
    return even
end
local function streetBend(line: any, i: number): number      -- degrees over 8 m around that point, above 0 to the left
    local a, b, c = line[i - 2], line[i], line[i + 2]
    if a == nil or c == nil then return 0 end
    local x1, y1, x2, y2 = b[1] - a[1], b[2] - a[2], c[1] - b[1], c[2] - b[2]
    return math.deg(math.atan2(x1 * y2 - y1 * x2, x1 * x2 + y1 * y2))
end
-- How sharp the road is there, 1 / radius. The line of the game has little kinks where two pieces of road meet: 3 degrees at one point is no bend, but over 8 m it looks like one for 100 km/h.
-- So over 24 m, unless it is a real corner
function street.curve(line: any, i: number): number
    local near = math.rad(math.abs(streetBend(line, i))) / 4
    local a, b, c = line[i - 6], line[i], line[i + 6]
    if near > 0.03 or near < 0.002 or a == nil or c == nil then return near end
    local x1, y1, x2, y2 = b[1] - a[1], b[2] - a[2], c[1] - b[1], c[2] - b[2]
    return math.max(near * 0.35, math.abs(math.atan2(x1 * y2 - y1 * x2, x1 * x2 + y1 * y2)) / 12)
end
-- Leaving the highway: as fast as the road after it allows, by the route line that goes on there. It slowed to 86 km/h 90 metres before the end every time, also where the road went straight on: the most expensive
-- habit of all, 1016 s in 548 km (2026-12-29). left: metres of highway left. nil: not known, then calmly as before
function street.exitCap(left: number): number?
    local function no(why: string): number?
        if street.dev and left < 120 and left > 10 and (street.exitNo or -99) < (street.now or 0) - 5 then street.exitNo = street.now or 0; street.log(string.format("gps_tools: EXIT %.0f m left, no answer: %s", left, why)) end
        return nil
    end
    if not street.rough then return nil end
    if street.age >= 1 or #street.raw <= 2 or street.never then return no(string.format("line %.1f s old, %d points, never %s", street.age, #street.raw, tostring(street.never))) end
    if street.exitOf ~= street.raw then street.exitOf = street.raw; street.exitLine = streetLine(street.raw); street.exitAt = nil end
    local line = street.exitLine
    if #line < 30 then return no("line of " .. #line .. " points") end
    if street.exitAt == nil or (street.now or 0) - street.exitAt > 0.15 then
        street.exitAt = street.now or 0; street.exitTop = nil
        local me = call("PLAYER::PLAYER_PED_ID", "->h")
        local x, y = nil, nil
        if me ~= nil then x, y = vec("ENTITY::GET_ENTITY_COORDS", "h,b->v3", me, true) end
        if x == nil then return nil end
        local s, o = onWay(x, y, line)
        local last = (#line - 1) * 2
        if math.abs(o) > 13 or last - s < 40 then return no(string.format("%.1f m beside it, %.0f of %.0f m", o, s, last)) end
        local top = if last < 140 then math.sqrt(36 + 2 * street.TURN_BRAKE * math.max(0, last - s - 12)) else math.max(street.STREET_TOP, math.sqrt(2 * street.TURN_BRAKE * math.max(0, last - s - 20)))
        for i = math.max(3, math.floor(s / 2)), #line - 2 do
            local bend = street.curve(line, i)
            if bend > 0.005 then top = math.min(top, math.sqrt(street.TURN_GRIP / bend + 2 * street.TURN_BRAKE * math.max(0, (i - 1) * 2 - s - 8))) end
        end
        street.work += 60
        street.exitTop = top
    end
    if street.exitTop == nil then return no("not worked out") end
    local may = math.min(street.exitTop, math.sqrt(street.STREET_TOP ^ 2 + 2 * street.TURN_BRAKE * math.max(0, left - 30)))
    if street.dev and left < 120 and (street.exitTold or -99) < (street.now or 0) - 5 then street.exitTold = street.now or 0; street.log(string.format("gps_tools: highway: %.0f m of it left, the road after it allows %.0f km/h", left, may * 3.6)) end
    return may
end
-- The first turn on that line: metres to where it begins and ends, and how many degrees it is. nil: none
local function streetTurn(line: any, s0: number): (number?, number, number)
    local from, last, all = nil :: number?, 0, 0
    for i = 3, #line - 2 do
        local s, bend = (i - 1) * 2, streetBend(line, i)
        if s > s0 then
            if math.abs(bend) > 4 and (from == nil or bend * all >= 0) then
                if from == nil then from, all = s, 0 end
                all += bend / 2      -- each point looks over two steps
                last = s
            elseif from ~= nil and (s - last > 8 or math.abs(bend) > 4) then
                if math.abs(all) > 35 then return from, last, all end
                from, all = nil, 0
            end
        end
    end
    if from ~= nil and math.abs(all) > 35 and last < (#line - 6) * 2 then return from, last, all end
    return nil, 0, 0
end
local function crossEnd(ped: any, why: string, speed: number, rest: number?)
    street.log(string.format("gps_tools: street: the game's driver takes over, %s, after %.0f s, %.1f m/s", why, cross.age, speed))
    cross = nil
    call("TASK::CLEAR_PED_TASKS", "h->", ped)
    call("PLAYER::_CLEAR_PLAYER_BEHAVIOUR_OVERRIDE_CAMERA", "->")
    passBack, passRest = 0.15, rest or 1.5
end
street.wayAt = wayAt
street.onWay = onWay
street.groundAt = groundAt
-- Dev mode, and only while something asks for it: what the car considers and picks, for the live view on the screen (gps_test_mind.luau). m: v, may, why, now, off, act, left, right (what there is to say about each side), list, line, s, z
street.mindListener = vise.events.on("gps_tools:mind?", function() street.mindAt = street.now or 0 end)
function street.sides(c: any, side: number?, why: string, turning: boolean)
    local l, r = string.match(why, "left: ?([^;]*)"), string.match(why, "right: ?([^;]*)")
    local both = if l == nil and r == nil and side == nil then why else nil
    local fl, fr = string.match(why, "further left: ?([^;]*)"), string.match(why, "further right: ?([^;]*)")
    c.mind = { wide = { { 2 * PASS_LANE, if side == 2 * PASS_LANE then "+goes" elseif fl ~= nil then "-" else "" }, { -2 * PASS_LANE, if side == -2 * PASS_LANE then "+goes" elseif fr ~= nil then "-" else "" } }, at = c.age, left = if side ~= nil and side > 0 then "+goes there" else "-" .. (both or l or "not looked at"), right = if side ~= nil and side < 0 then "+goes there" else "-" .. (both or r or "not looked at") }
end
function street.kind(m: any): (string, string)
    if street.kindAt ~= nil and (street.now or 0) - street.kindAt < 0.5 then return street.kindIs, street.lanesAre end
    street.kindAt = street.now or 0
    local wide = if m.line == nil then HIGH_LANE else PASS_LANE
    local both = street.isTwoWay()
    local ours, theirs = 1, 0
    local mx, my = wayAt(m.s + 12, 0, m.line)
    local up = nil :: number?
    for _, d in { 0, 1, -1, 2.5, -2.5 } do if up == nil and call("PATH::IS_POINT_ON_ROAD", "v3->b", mx, my, m.z + d) == true then up = m.z + d end end
    if up ~= nil then
        for _, side in { 1, -1 } do
            for k = 1, 4 do
                local x, y = wayAt(m.s + 12, side * k * wide, m.line)
                if call("PATH::IS_POINT_ON_ROAD", "v3->b", x, y, up) ~= true then break end
                if both and side > 0 and k * wide > street.twoO - 1.8 then theirs += 1 else ours += 1 end
            end
        end
    end
    local seen = (street.now or 0) - math.max(street.oursAt or -99, street.farAt or -99) < 20
    street.kindIs = (if m.line == nil then "Highway" elseif wayNew >= 9 and highAge < 1.2 then "Highway, as a street" else "Street") .. (if both then ", two-way" elseif seen or m.line == nil then ", one-way" else ", one-way?")
    street.lanesAre = if up == nil then "not known here" elseif theirs > 0 then string.format("%d our way, %d oncoming", ours, theirs) elseif both then string.format("%d our way", ours) else string.format("%d in all", ours)
    return street.kindIs, street.lanesAre
end
-- The gaps the finder last saw, where they are now: right side, left side, how far on, 1 when we fit, 1 when it is the one we take
function street.holesNow(m: any): string
    local h, out = street.holes, {}
    local by = {}
    for _, q in m.list or {} do if q.car ~= nil then by[q.car] = q end end
    for way, w in street.rims or {} do      -- between somebody and the edge
        local a = by[w.car or 0]
        if a ~= nil and (street.now or 0) - w.at < 1.2 then
            local lo = a.o + way * w.wide; local hi = lo + way * w.free
            if way < 0 then lo, hi = hi, lo end
            table.insert(out, string.format("%.1f,%.1f,%.0f,%d,%d", lo, hi, a.s, if w.fits then 1 else 0, if w.fits and m.off > lo and m.off < hi then 1 else 0))
        end
    end
    local old = (street.now or 0) - (if h ~= nil then h.at else -99)
    if h == nil or old > 5 then street.holes = nil return table.concat(out, ";") end
    for _, w in h.seen do
        local a, b = by[w[1].car or 0], by[w[2].car or 0]
        if a ~= nil and b ~= nil and #out < 5 then
            local lo, hi, s = a.o + (a.wide or a.w or 1), b.o - (b.wide or b.w or 1), (a.s + b.s) / 2
            local n = street.slant
            if n ~= nil and (street.now or 0) - n[3] < 4 and (w[1].car == n[1] and w[2].car == n[2] or w[1].car == n[2] and w[2].car == n[1]) then w[3] = true end      -- it fits at a slant
            local ours = w[3] and m.off > lo and m.off < hi
            if hi - lo > 0.5 and s > -8 and s < 110 and (old < 0.7 or ours) then table.insert(out, string.format("%.1f,%.1f,%.0f,%d,%d", lo, hi, s, if w[3] then 1 else 0, if ours then 1 else 0)) end
        end
    end
    return table.concat(out, ";")
end
function street.tell(m: any)
    if not street.dev or (street.now or 0) - (street.mindAt or -99) > 5 or (street.now or 0) < (street.toldAt or 0) then return end
    street.toldAt = (street.now or 0) + 0.14
    local cars, path, wide = {}, {}, {}
    local road, lanes = street.kind(m)
    for _, w in m.wide or {} do if w[2] ~= "" then table.insert(wide, string.format("%.1f,%s", w[1], w[2])) end end
    for _, q in m.list or {} do
        if #cars < 24 and q.s > -20 and q.s < 115 and math.abs(q.o) < 12 then table.insert(cars, string.format("%.0f,%.1f,%.0f,%.1f,%.1f,%.1f", q.s, q.o, q.v * 3.6, q.long or 2.4, q.broad or q.wide or 1, q.nose or 1)) end
    end
    local side = math.max(1.5, 1.8 + m.v * 0.2)      -- metres a second to the side
    local last = m.z
    for d = 6, 78, 8 do
        local go = math.clamp(m.off - m.now, -side * d / math.max(6, m.v), side * d / math.max(6, m.v))
        local x, y = wayAt(m.s + d, m.now + go, m.line)
        local lx, ly = wayAt(m.s + d, m.base + 3.6, m.line)
        local rx, ry = wayAt(m.s + d, m.base - 3.6, m.line)
        last = groundAt(x, y, last + 1.5) or last
        table.insert(path, string.format("%.1f,%.1f,%.1f,%.1f,%.1f,%.1f,%.1f", x, y, last, lx, ly, rx, ry))
    end
    local function clean(w: any): string return (string.gsub(tostring(w or ""), "[|\n\"]", " ")) end
    vise.events.emit("gps_tools:mind", string.format("%.0f|%.0f|%s|%.1f|%.1f|%s|%s|%s|%s|%s|%.1f", m.v * 3.6, m.may * 3.6, clean(m.why), m.now, m.off, clean(m.act), clean(m.left), clean(m.right), table.concat(cars, ";"), table.concat(path, ";"), m.base) .. "|" .. table.concat(wide, ";") .. "|" .. road .. "|" .. lanes .. "|" .. street.holesNow(m))
end
-- Something solid ahead of where we drive beside the line: metres to it. An overtake goes on longer than was looked at when it began: at 131 km/h it ended in a wall that way (2026-12-27)
function street.wall(car: any, line: any, s: number, off: number, z: number, far: number): number?
    local p = { line = line, s = s } :: any
    local z1, was = z, nil :: number?      -- the ground itself, followed from where we are: the line knows its height only here and there, and looking for a rail under the road finds none (2026-12-28)
    for d = 3, far - 1, 10 do
        local x2, y2, h2 = passAt(p, d + 10, off)
        if was == nil then local x0, y0, h0 = passAt(p, d, off); was = groundAt(x0, y0, z + 1) or groundAt(x0, y0, h0) or h0 - 0.5 end
        local here = was :: number
        local z2 = groundAt(x2, y2, here + 2.5) or groundAt(x2, y2, h2) or h2 - 0.5
        was = z2
        for n, edge in { 0, -0.8, 0.8, if off < 0 then -1.5 elseif off > 0 then 1.5 else nil, if off < 0 then -1.15 elseif off > 0 then 1.15 else nil } do      -- the middle too: a pole fits between the other two. And the outside, lower: a rail right beside the shoulder took our side, twice at one place at 135 km/h (2026-12-28)
            local up = if n >= 4 then 0.45 else 0.6
            local x1, y1 = passAt(p, d, off + edge)
            x2, y2 = passAt(p, d + 10, off + edge)
            z1 = groundAt(x1, y1, here + 1) or here
            local id = call("SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE", "v3,v3,i32,h,i32->i32", x1, y1, z1 + up, x2, y2, z2 + up, 17, car, 4)
            if type(id) == "number" and id ~= 0 then
                local hit, a, b, c = buffer.create(4), buffer.create(16), buffer.create(16), buffer.create(16)
                if call("SHAPETEST::GET_SHAPE_TEST_RESULT", "i32,buf,buf,buf,buf,b->i32", id, hit, a, b, c, false) == 2 and buffer.readi32(hit, 0) ~= 0 and not street.beast(car, a, b) then
                    street.sawAt = string.format("edge %.1f, at %.1f, %.1f, ground %.1f to %.1f", edge, buffer.readf32(a, 0), buffer.readf32(a, 4), z1, z2)
                    return d
                end
            end
        end
    end
    return nil
end
-- Something solid in the lane itself, ahead on the highway: metres to it. Where a highway forks the line can run right between the two roads, into the barrier there (2026-12-28, at 67 km/h)
function street.post(car: any, s0: number, o: number, z: number, speed: number, from: number, wide: number?): number?
    local was = z
    for d = 6, math.clamp(speed * 3, 40, 100), 10 do
        local x1, y1 = wayAt(s0 + d, o)
        local x2, y2 = wayAt(s0 + d + 10, o)
        local z1 = groundAt(x1, y1, was + 1.5)
        local z2 = if z1 ~= nil then groundAt(x2, y2, z1 + 1.5) else nil
        if z1 == nil or z2 == nil then return nil end
        was = z2
        local dx, dy = x2 - x1, y2 - y1
        local l = math.max(0.1, math.sqrt(dx * dx + dy * dy))
        local e = wide or 0.9
        local fx, fy = wayAt(s0 + d, from)
        for n, edge in { 0, -e, e, -e, e } do      -- along the lane, and then across: from where we are beside the line to both edges of it. A lane that lies in the wall itself shows only that way
            local ox, oy = -dy / l * edge, dx / l * edge
            local id = if n > 3 then call("SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE", "v3,v3,i32,h,i32->i32", fx, fy, z1 + 0.7, x1 + ox, y1 + oy, z1 + 0.7, 17, car, 4)
                else call("SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE", "v3,v3,i32,h,i32->i32", x1 + ox, y1 + oy, z1 + 0.7, x2 + ox, y2 + oy, z2 + 0.7, 17, car, 4)
            if type(id) == "number" and id ~= 0 then
                local hit, a, b, c = buffer.create(4), buffer.create(16), buffer.create(16), buffer.create(16)
                if call("SHAPETEST::GET_SHAPE_TEST_RESULT", "i32,buf,buf,buf,buf,b->i32", id, hit, a, b, c, false) == 2 and buffer.readi32(hit, 0) ~= 0 and not street.beast(car, a, b) then return d end
            end
        end
    end
    return nil
end
-- Something solid between two lanes, such as the island of a toll booth: metres to it, nil: nothing. At 146 km/h a change begun 45 m before the booths ended in one (2026-12-27)
function street.island(car: any, s0: number, from: number, to: number, z: number, speed: number): number?
    local far = math.clamp(speed * 3, 40, 110)
    for d = 4, far - 1, 14 do
        for _, part in { 0.3, 0.5, 0.75, 1 } do
            local o = from + (to - from) * part
            local x1, y1 = wayAt(s0 + d, o)
            local x2, y2 = wayAt(s0 + d + 14, o)
            local z1 = groundAt(x1, y1, z) or z - 0.5
            local z2 = groundAt(x2, y2, z1 + 0.5) or z1
            local id = call("SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE", "v3,v3,i32,h,i32->i32", x1, y1, z1 + 0.7, x2, y2, z2 + 0.7, 17, car, 4)
            if type(id) == "number" and id ~= 0 then
                local hit, a, b, c = buffer.create(4), buffer.create(16), buffer.create(16), buffer.create(16)
                if call("SHAPETEST::GET_SHAPE_TEST_RESULT", "i32,buf,buf,buf,buf,b->i32", id, hit, a, b, c, false) == 2 and buffer.readi32(hit, 0) ~= 0 and not street.beast(car, a, b) then return d end
            end
        end
    end
    return nil
end
-- Somebody who is not on our line yet but will be: round the corner behind the place where we go back in. True: in our way within that time
-- Where each of them will be is the same for every side we look at, so it is worked out once: first the nearest of every fifth point of the line, then the pieces around that one
function street.track(line: any, q: any, k: number): any
    if q.track == nil or q.trackLine ~= line then q.track, q.trackLine = {}, line end
    local track = q.track
    while #track < k do
        local t = (#track + 1) * 0.5
        local x, y = q.x + q.vx * t, q.y + q.vy * t
        local s, o = 0, 0
        if #line < 30 then s, o = onWay(x, y, line)
        else
            local m, last = street.sums(line), #line - 1
            local best, at = 1e12, 1
            for i = 1, #line, 5 do
                local px, py = x - line[i][1], y - line[i][2]
                local d = px * px + py * py
                if d < best then best, at = d, i end
            end
            best = 1e12
            for i = math.max(1, at - 6), math.min(last, at + 5) do
                local l = m.long[i]
                if l > 0.1 then
                    local px, py, dx, dy = x - line[i][1], y - line[i][2], m.ux[i], m.uy[i]
                    local f = px * dx + py * dy
                    if i > 1 and f < 0 then f = 0 end
                    if i < last and f > l then f = l end
                    local ox, oy = px - dx * f, py - dy * f
                    local d = ox * ox + oy * oy
                    if d < best then best, s, o = d, m.at[i] + f, oy * dx - ox * dy end
                end
            end
            street.work += #line // 5 + 14
        end
        table.insert(track, { s = s, o = o })
    end
    return track[k]
end
-- Behind us, and on its way in the direction we go in here
function street.follows(line: any, s0: number, q: any): boolean
    local i = math.clamp(math.floor(s0 / 2) + 1, 1, math.max(1, #line - 1))
    local a, b = line[i], line[i + 1]
    if a == nil or b == nil or q.fast < 1.5 then return false end
    local dx, dy = b[1] - a[1], b[2] - a[2]
    local l = math.max(0.01, math.sqrt(dx * dx + dy * dy))
    dx, dy = dx / l, dy / l
    return (q.vx * dx + q.vy * dy) > q.fast * 0.75 and (q.x - a[1]) * dx + (q.y - a[2]) * dy < -(q.long + 2.5)
end
function street.joins(line: any, list: any, s0: number, side: number, free: number, time: number): boolean
    for _, q in list do
        if q.fast > 3 and math.abs(q.o - side) >= 1.3 + q.wide and q.s > free * 0.5 then
            for k = 1, time // 0.5 do
                if street.tired() then return true end
                local t, at = k * 0.5, street.track(line, q, k)
                local s, o = at.s, at.o
                if math.abs(o - side) < 1.3 + q.wide and s - s0 < free + 6 and s - s0 > free * t / time - 5 then return true end
            end
        end
    end
    return false
end
-- A truck and its trailer are two vehicles for the game, one hooked into the other. For us they are one, as long as both: or we go back in beside the truck
function street.rigs(list: any): any
    local i = 1
    while i <= #list do
        local a, joined = list[i], false
        for k = #list, i + 1, -1 do
            local b = list[k]
            local gap = math.abs(a.s - b.s) - a.long - b.long
            if gap < (if a.fast > 4 then 1 else 0.3) and math.abs(a.s - b.s) > 2.5 and math.abs(a.o - b.o) < 1.6 and math.abs(a.v - b.v) < 1.5 and math.abs(a.v) > a.fast * 0.7 and math.max(a.long, b.long) > 2.6 then
                local from, to = math.min(a.s - a.long, b.s - b.long), math.max(a.s + a.long, b.s + b.long)
                local rear, first = if a.s < b.s then a else b, if a.s < b.s then b else a
                list[i] = { car = rear.car, s = (from + to) / 2, o = rear.o, v = a.v, over = if math.abs(a.over) > math.abs(b.over) then a.over else b.over, fast = a.fast, long = (to - from) / 2, wide = math.max(a.wide, b.wide) + math.min(0.6, math.abs(a.o - b.o) / 2), x = (a.x + b.x) / 2, y = (a.y + b.y) / 2, vx = first.vx, vy = first.vy, rig = true }
                a = list[i]; joined = true
                table.remove(list, k)
            end
        end
        if not joined then i += 1 end      -- a second trailer: looked at once more
    end
    return list
end
-- Everybody around, along our line: s metres ahead, o metres to the left, v along it, over to the left, both metres a second
local function streetSee(own: any, line: any, s0: number): any
    local near = carsAround(own, if street.rough and street.isTwoWay() then 320 else 230)      -- a country road: who comes there comes fast
    if near == nil then return nil end
    local list = {}
    for _, c in near do
        local s, o, dx, dy = onWay(c.x, c.y, line)
        local long, wide = sizeOf(c.car)
        -- Which way it faces along our road: 1 our way, -1 towards us. One that stands or creeps at an angle takes more of the width than one that is straight (the player, 2026-12-28)
        local nose, aside = c.hx * dx + c.hy * dy, math.abs(c.hy * dx - c.hx * dy)
        local broad = wide      -- only for choosing where to go: as a reason to stop it stood still for the last 20 cm of a slanting nose
        if aside > 0.15 and long < 6 and math.abs(c.vy * dx - c.vx * dy) < 1.5 then broad = math.min(math.abs(nose) * wide + aside * long, math.max(wide, 2.6)) end
        table.insert(list, { car = c.car, nose = nose, broad = broad, face = nose > 0.7, s = s - s0, o = o, v = c.vx * dx + c.vy * dy, over = c.vy * dx - c.vx * dy, fast = math.sqrt(c.vx * c.vx + c.vy * c.vy), long = long, wide = wide, x = c.x, y = c.y, vx = c.vx, vy = c.vy, dx = dx, dy = dy })
    end
    return street.rigs(list)
end
-- How fast we may go for the others: behind who is in our lane, and before the place where somebody comes across when we would. Also who is in front
-- Somebody from the side who can still stop for us does: 97 of 100 did when we just went on, in 144 times. Three out of four brake with 5 metres a second a second or more; counted on: 4, and less when we are fast, they see us late then (2026-12-28)
function street.yields(q: any, far: number, v: number): boolean
    return street.rough and far > q.fast * 0.3 + q.fast * q.fast / (if v > 25 then 5 else 8) + 0.5
end
-- Somebody long beside us who comes half into our lane: over a bit and on. It braked for a bus next to it as for one in front, and stood still for four seconds (the player, 2026-12-28)
-- Overtaking, and somebody sticks out a little into where we go: a bit further out, when there is road. It drove 8 s behind a truck with a trailer at 52 km/h for 0.2 m too little (2026-12-28)
function street.wider(c: any, list: any, s0: number, v: number, q: any, car: any, z: number)
    local over = c.over
    if q == nil or over.wall ~= nil or over.mind or q.v > v + 3 then
        if c.shyAt ~= nil and c.age - c.shyAt > 0.8 then c.shyAt = nil end
        return
    end
    local way = if over.side > q.o then 1 else -1
    local to = q.o + way * (1.2 + q.wide)
    local more = (to - over.side) * way
    if more < 0.05 then if c.shyAt ~= nil then c.shyAt = c.age end return end
    if c.age < (over.triedAt or -9) + 0.3 then return end
    over.triedAt = c.age
    local why = nil :: string?
    local far = math.clamp(q.s + q.long + 6, 14, 45)
    if more > 1.4 then why = "too far"
    elseif not street.strip(c, s0, to, far - 4) then why = "no road there"
    else
        for _, b in list do
            if b ~= q and b.car ~= q.car and math.abs(b.o - to) < 1.15 + b.wide and (b.o - q.o) * way > 0 and b.s > -(b.long + 4 + math.max(0, b.v - v)) and b.s < (if b.v < -1.5 then (v - b.v) * 3 + 10 else q.s + q.long + 6) then why = "somebody there" break end
        end
        for d = 0, far, 10 do
            if why ~= nil then break end
            local x1, y1 = wayAt(s0 + d, to + way, c.line)
            local x2, y2 = wayAt(s0 + d + 10, to + way, c.line)
            if street.ray(x1, y1, street.tarLevel(c.line, s0 + d, 0), x2, y2, street.tarLevel(c.line, s0 + d + 10, 0)) ~= nil then why = "something solid there" end
        end
    end
    if why == nil and street.wall(car, c.line, s0, to, z, math.max(24, v * 1.6)) ~= nil then why = "a rail or a kerb there" end      -- the same look as before pulling out: 0.6 m further out it met the rail of a bridge (2026-12-29)
    if c.age > (over.saidWide or -9) + 2 then
        over.saidWide = c.age
        street.log(string.format("gps_tools: street: overtaking, %s %.1f m further out for one %.1f m wide in %.0f m%s", if why == nil then "goes" else "cannot go", more, q.wide * 2, q.s, if why == nil then "" else ": " .. why))
    end
    if why ~= nil then return end
    over.meant, c.shyAt = to, c.age
    if v < 10 or c.age - over.age <= 0.8 then over.side = to; c.off = to end      -- else it glides there
end
function street.shyAway(c: any, list: any, s0: number, v: number, car: any, z: number)
    local q = c.shy
    c.shy = nil
    if c.over ~= nil and street.rough and c.nip == nil and c.dodge == nil and c.sneak == nil and not c.around and c.race == nil then street.wider(c, list, s0, v, q, car, z) return end
    if c.over ~= nil or c.nip ~= nil or c.dodge ~= nil or c.sneak ~= nil or c.around or c.race ~= nil then c.shyAt = nil return end
    if q == nil then
        if c.shyAt ~= nil and c.age - c.shyAt > 0.8 then c.shyAt = nil; c.off = 0 end
        return
    end
    local way = if q.o > c.now then -1 else 1
    local why = ""
    local function free(to: number): boolean
        if math.abs(to) > 2.6 or (way > 0 and street.isTwoWay() and to > 0.6) then why = "too far over" return false end
        for _, b in list do if b ~= q and b.car ~= q.car and math.abs(b.o - to) < (if v < 8 then 1.15 else 1.45) + b.wide and (b.o - q.o) * way > 0 and b.s > -(b.long + 4 + math.max(0, b.v)) and b.s < q.s + q.long + 8 then why = "somebody there" return false end end
        local far = math.min(q.s + q.long + 4, 40)
        if to * way > 0 and not street.strip(c, s0, to, far - 4) then why = "no road there" return false end
        for d = 0, far, 10 do
            local x1, y1 = wayAt(s0 + d, to + way, c.line)
            local x2, y2 = wayAt(s0 + d + 10, to + way, c.line)
            if street.ray(x1, y1, street.tarLevel(c.line, s0 + d, 0), x2, y2, street.tarLevel(c.line, s0 + d + 10, 0)) ~= nil then why = "something solid there" return false end
        end
        return true
    end
    local to = q.o + way * (1.4 + math.clamp((v - 8) * 0.03, 0, 0.45) + q.wide)      -- the faster, the more room: at 50 to 130 km/h it went past with 0 to 20 cm and touched them (2026-12-29)
    if (to - c.off) * way < 0.05 then if c.shyAt ~= nil then c.shyAt = c.age end return end
    if not free(to) then
        if v < 8 then to = q.o + way * (1.18 + q.wide) end      -- just past it then: only slowly, beside a bus that stands there
        if (to - c.off) * way < 0.05 then if c.shyAt ~= nil then c.shyAt = c.age end return end
        if not free(to) then
            if c.age > (c.shySaid or -9) + 2 then c.shySaid = c.age; street.log(string.format("gps_tools: street: does not move over for one beside us, %.1f m beside the line, %.1f m wide, %.0f m long, in %.0f m: %s", q.o, q.wide * 2, q.long * 2, q.s, why)) end
            return
        end
    end
    if c.shyAt == nil then street.log(string.format("gps_tools: street: moves over %.1f m for one beside us, %.1f m beside the line and %.0f m long", math.abs(to - c.now), q.o, q.long * 2)) end
    c.off, c.shyAt = to, c.age
end
local function crossOthers(c: any, list: any, s0: number, v: number, turning: boolean): (number, string?, any)
    local go, why, front = 99, nil :: string?, nil :: any
    local line = c.line
    c.doubts = {}
    local space = 6.5 + v * 0.45
    for _, q in list do
        local ours = math.abs(q.o - c.now) < 1.1 + q.wide or (math.abs(q.o - c.off) < 1.1 + q.wide and q.s > 4)
        if q.s > 1 and ours and q.s + s0 < (#line - 2) * 2 and (q.fast < 1 or q.v > q.fast * 0.7) then      -- goes with us or stands there
            local gap = q.s - 2.4 - (if q.fast < 1 or q.v > q.fast * 0.9 then q.long else 2.4)
            local clear = math.abs(q.o - c.now) - q.wide      -- from our middle to its side
            if street.rough and not turning and clear > (if v < 8 then 0.1 else 0.45) and gap < space + 2 + math.max(0, v - q.v) * 1.5 and (c.shy == nil or q.s < c.shy.s) then c.shy = q end
            if street.rough and gap < -0.4 and clear > (if turning then (if v < 5 then 1.15 else 1.4) else 0.9) and (not turning or q.fast < 2) then continue end      -- beside us, not in front of us; in a turn only one that stands still
            local fit = math.max(0, q.v) + (gap - space) * (if gap < space then 0.6 else 0.45)
            if gap > space then fit = math.max(fit, math.sqrt(math.max(0, q.v) ^ 2 + 2 * street.TURN_BRAKE * (if street.rough and q.v > 5 then 1.1 else 0.8) * (gap - space))) end
            if gap > 4.5 + v * 0.2 and q.v > 2 then fit = math.max(fit, q.v - 1.5) end      -- a bit close: keep up with them and drop back slowly, no braking far below their speed
            if gap < 5 and q.v < 1 then fit = 0 end
            if (c.over ~= nil or c.nip ~= nil or c.around) and math.abs(q.o) < 2 then fit = math.max(fit, math.max(0, q.v) * 0.9 + math.clamp((gap - 1.8) * 1.3, 0, 4.5)) end      -- turning out from behind it
            if c.over ~= nil and street.rough and math.abs(q.o) < 2 and q.v > 3 then fit = math.max(fit, q.v + math.max(0, gap - 2.5) / (math.max(0, 1.1 + q.wide - math.abs(q.o - c.now)) / 2.5 + 0.3)) end      -- on the throttle at once: we are out from behind it by the time we get there
            if c.shyAt ~= nil and (clear > 0.45 or (v < 8 and clear > 0.1 and gap > 2)) and math.abs(q.o - c.off) > 1.1 + q.wide then      -- moving over for it: that takes rolling on
                local left = math.max(0, 1.05 - clear)
                fit = math.max(fit, math.max(0, q.v) + (if left < 0.3 then 5 else 3) + math.max(0, gap - 1) / (left / 1.6 + 0.3))
            end
            if street.GHOST >= 3 and (c.behind or 0) >= street.waits(v) and street.doubt(v, fit - 1.5) then table.insert(c.doubts, { q, "behind somebody" }) end      -- keeps us from going faster as well
            if fit < go then go, why = math.max(0, fit), "behind somebody" end
            if math.abs(q.o) < 2 and (front == nil or q.s < front.s) then front = q end
        elseif q.s > 1 and ours and q.v < -1.5 and (not turning or c.nip ~= nil) then      -- comes towards us in this lane
            local fit = math.sqrt(2 * street.YIELD * math.max(0, q.s * 0.5 - (if street.rough then 4 else 6)))
            if street.rough and math.abs(q.o - c.off) >= 1.1 + q.wide and q.s / math.max(4, v - q.v) > math.abs(c.now - c.off) / 3.2 + 0.7 then fit = 99 end      -- on our way out of its lane, and in time: braking only makes that longer
            if street.doubt(v, fit) then table.insert(c.doubts, { q, "somebody comes towards us" }) end
            if fit < go then go, why = fit, "somebody comes towards us" end
        elseif q.fast > 1.5 and not turning and math.abs(q.over) > q.fast * 0.45 and q.s > -4 then      -- crosses the street: when it is in our lane, and whether we are past by then
            local at, half = (c.now - q.o) / q.over, (1.5 + q.long) / math.abs(q.over)
            local first, after = at - half, at + half
            local where = q.s + q.v * at      -- there it crosses our line
            -- Yeet mode: whoever can still stop for us will, so only for those who really come
            local comes = not street.yields(q, math.abs(q.o - c.now) - 1.5 - q.long, v)
            if comes and after > 0 and first < (if street.rough then 4.5 else 7) and where > 0 and where < math.max(110, v * v / 11 + 30) then
                local before = where - 5.2 - q.long * math.abs(q.v) / q.fast      -- our nose stops short of it
                local past = where + 5
                if before > 0 or first < 0.4 then
                    local fits = (if street.rough then (math.sqrt(v * v + 2 * street.pull * 0.85 * math.max(0, past)) - v) / (street.pull * 0.85) + (if v < 4 then 0.3 else 0) else past / math.max(v, 4)) < first - 0.35      -- as fast as it can get there: at the speed it has now, being slow kept it slow
                    if not fits and before / math.max(v, 1) < after + 0.2 then
                        local fit = math.min(math.max(0, before) / (after + 0.3), math.sqrt(2 * street.YIELD * math.max(0, before)))
                        if street.rough and before > 3 then fit = math.max(fit, 4) end      -- creep on: never a standstill while there is room
                        if street.doubt(v, fit) then table.insert(c.doubts, { q, "somebody crosses" }) end
                        if fit < go then go, why = fit, "somebody crosses"; c.whom = q end
                    end
                end
            end
        elseif street.rough and turning and q.fast > 1.5 and math.abs(q.over) < q.fast * 0.25 and math.abs(q.o - c.now) > 1 + q.wide and ((q.v > 0 and q.s < q.long + 4) or (q.v < 0 and q.s < 3)) then
            -- beside us: the one we overtake, or one that came towards us and is as good as gone. That is nobody who crosses
        elseif street.rough and turning and street.follows(line, s0, q) then
            -- in its lane before it, and it comes up from behind: on the throttle. Braking there stopped us right in front of it (2026-12-28)
        elseif q.fast > 1.5 and turning then
            local pace, found = math.max(v, 5), false
            local free = if street.rough then (2.2 + q.long * 0.5) ^ 2 else (2.4 + q.long * 0.6) ^ 2
            for later = 0, (if not street.rough then 4.2 elseif c.stood > 0.8 then 0.3 else math.min(1.3, 0.6 + v * 0.05, 0.5 + q.fast / 8)), 0.3 do      -- the others brake for us as well; waited already: only for who is right there      -- where we can be by then, slower as well
                local ex, ey = q.x + q.vx * later, q.y + q.vy * later
                for i = math.max(1, math.floor((s0 + pace * later * (if turning then 0.25 else 0.45)) / 2) + 1), math.min(#line, math.floor((s0 + pace * later) / 2) + 2) do
                    local at = line[i]
                    if (ex - at[1]) ^ 2 + (ey - at[2]) ^ 2 < free then
                        local where = (i - 1) * 2 - s0
                        local fit = math.sqrt(2 * street.YIELD * math.max(0, where - (if street.rough then 7 else 10)))
                        if street.rough and where > 8 then fit = math.max(fit, 4) end
                        if street.rough then fit = math.max(fit, math.min(12, math.max(0, where - 4.5) / (later + (2.2 + q.long * 0.5) / q.fast + 0.3))) end      -- roll on: there just after it has gone, no standstill for it
                        if (where > 4 or later < 1) and street.doubt(v, fit) then table.insert(c.doubts, { q, "somebody crosses" }) end
                        if (where > 4 or later < 1) and fit < go then go, why = fit, "somebody crosses"; c.whom = q end      -- nearer than that we are in the way already: on
                        found = true
                        break
                    end
                end
                if found then break end
            end
        end
    end
    return go, why, front
end
local function crossPeople(own: any, c: any, s0: number, v: number, wide: number): (number?, any)      -- metres to the first one on foot on our way, and who
    local px, py, pz = vec("ENTITY::GET_ENTITY_COORDS", "h,b->v3", own, true)
    local far = math.clamp(math.max(6 + v * 2, v * v / 11 + 10), 10, 150)
    local mx, my = wayAt(s0 + far / 2, c.now, c.line)
    local set = if px ~= nil then call("ITEMSETS::CREATE_ITEMSET", "b->i32", true) else nil
    if type(set) ~= "number" or set == 0 or set == -1 then return 0 end
    local first, who = nil :: number?, nil :: any
    call("ENTITY::_GET_ENTITIES_NEAR_POINT", "v3,f32,i32,i32->i32", mx, my, pz, far / 2 + 4, set, 1)
    for i = 0, math.min(call("ITEMSETS::GET_ITEMSET_SIZE", "i32->i32", set) or 0, 128) - 1 do
        local item = call("ITEMSETS::GET_INDEXED_ITEM_IN_ITEMSET", "i32,i32->i32", i, set)
        local h = street.person(item)
        if h ~= nil and vise.native.handle_valid(h) and call("PED::IS_PED_IN_ANY_VEHICLE", "h,b,b,b->b", h, false, false, false) ~= true then
            local x, y, z = vec("ENTITY::GET_ENTITY_COORDS", "h,b->v3", h, true)
            if x ~= nil and math.abs(z - pz) < 3 then
                local s, o = onWay(x, y, c.line)
                if street.through > 0 and s < s0 + 14 and math.abs(o - c.now) < 3 then street.air(h) end
                if street.ghosts[tostring(h)] == nil and s > s0 + 1 and s < s0 + far and math.min(math.abs(o - c.now), math.abs(o - c.off)) < wide and (first == nil or s - s0 < first) then first, who = s - s0, h end
            end
        end
    end
    call("ITEMSETS::DESTROY_ITEMSET", "i32->", set)
    return first, who
end
local function streetRoad(line: any, s: number, o: number): boolean      -- road there? At the height where our own lane is one
    local q = line[math.clamp(math.floor(s / 2) + 1, 1, #line)]
    local mx, my = wayAt(s, 0, line)
    local x, y = wayAt(s, o, line)
    for _, up in { 0, 1, -1, 2.5 } do
        if call("PATH::IS_POINT_ON_ROAD", "v3->b", mx, my, q[3] + up) == true then return call("PATH::IS_POINT_ON_ROAD", "v3->b", x, y, q[3] + up) == true end
    end
    return false
end
-- The same, and when the road map says no: where somebody drove our way, or road stuff all the way there without a kerb or a step, and nothing on it. "No lane" was part of 42 % of the time behind somebody (2026-12-29)
function street.laneThere(line: any, s: number, o: number): boolean
    if streetRoad(line, s, o) then return true end
    if not street.rough then return false end
    local x, y = wayAt(s, o, line)
    if o < 0 and street.marked(x, y) then return true end
    if o > 0 and not street.isTwoWay() then return false end      -- that can be the road of the others
    local t = street.tarSeen
    if t == nil or t.n > 6000 then t = { n = 0 }; street.tarSeen = t end
    local k = (math.floor(x) * 100003 + math.floor(y)) * 2 + (if o > 0 then 1 else 0)
    if t[k] ~= nil then return t[k] end
    if street.tired() then return false end
    local z = line[math.clamp(math.floor(s / 2) + 1, 1, #line)][3]
    local n, ok, last = math.max(1, math.ceil(math.abs(o) / 0.8)), true, nil :: number?
    for i = 0, n do
        local px, py = wayAt(s, o * i / n, line)
        local g = street.tarAt(px, py, z)
        if g == nil or (last ~= nil and math.abs(g - last) > 0.1) then ok = false break end
        last = g
    end
    if ok and last ~= nil then for _, q in { 0, -0.8, 0.8 } do
        local x1, y1 = wayAt(math.max(0, s - 8), o + q, line)
        local x2, y2 = wayAt(s, o + q, line)
        if ok and street.ray(x1, y1, street.tarAt(x1, y1, z) or last, x2, y2, last) ~= nil then ok = false end
    end end
    t[k] = ok; t.n += 1
    if ok and (street.tarTold or -99) < (street.now or 0) - 3 then street.tarTold = street.now or 0; street.log(string.format("gps_tools: street: asphalt at %.0f, %.0f, %.1f m to the %s, where the map knows no road", x, y, math.abs(o), if o > 0 then "left" else "right")) end
    return ok
end
-- A strip beside a slow queue that is no lane: a hard shoulder, a wide edge. As flat as our lane and without a kerb, so never over a pavement
function street.strip(c: any, s0: number, side: number, far: number, more: number?): boolean
    local way = math.sign(side)
    for d = 4, far + 4, 7 do
        local q = c.line[math.clamp(math.floor((s0 + d) / 2) + 1, 1, #c.line)]
        local was = nil :: number?
        for o = 0.9, math.abs(side) + 1.15 + (more or 0), 0.55 do
            local x, y = wayAt(s0 + d, way * o, c.line)
            local g = groundAt(x, y, (was or q[3]) + 1)
            if g == nil or math.abs(g - (was or g)) > 0.09 or (was == nil and math.abs(g - q[3]) > 1.5) then return false end
            was = g
        end
    end
    return true
end
-- The wheel at speed, as on the highway: looking at one point ahead alone it swings from side to side through a row of bends, up to 4.6 m at 108 km/h
function street.fastSteer(c: any, dt: number, x: number, y: number, vx: number, vy: number, head: number, v: number, s: number, o: number, slide: number): number
    local was = c.at
    c.at = if c.at == nil then o else c.at + math.clamp(c.now - c.at, -5 * dt, 5 * dt)
    local x0, y0 = wayAt(s, 0, c.line)
    local x1, y1 = wayAt(s + 6, 0, c.line)
    local x2, y2 = wayAt(s + 24, 0, c.line)
    local x3, y3 = wayAt(s + 30, 0, c.line)
    local l = math.max(0.1, math.sqrt((x1 - x0) ^ 2 + (y1 - y0) ^ 2))
    local wx, wy = (x1 - x0) / l, (y1 - y0) / l
    local bend = math.rad(degrees(math.deg(math.atan2(y3 - y2, x3 - x2) - math.atan2(wy, wx)))) / 24
    local calm = street.calm(bend, v)
    local ax, ay = wayAt(s + 5 + v * OWN_LOOK * math.clamp(1.1 - math.abs(bend) * 25, 0.6, 1), c.at, c.line)
    local steer = degrees(math.deg(math.atan2(ay - y, ax - x)) - head) - slide * 0.5 - (math.deg(c.rate) - math.deg(v * bend)) * (OWN_DAMP + 0.24 * calm) - math.clamp(o - c.at, -2.5, 2.5) * OWN_BACK
    local going = vy * wx - vx * wy
    steer -= (going - (c.at - (was or c.at)) / math.max(dt, 0.001)) * (0.7 + 1.3 * calm)
    steer += street.hold(c, o - c.at, going, bend, v, calm, math.abs(c.at - c.now) < 0.1, math.abs(bend) > 0.002 and math.abs(c.at - c.now) < 0.1 and math.abs(o - c.at) < 3, dt)
    return math.clamp(steer / OWN_LOCK, -1, 1)
end
-- Somebody comes at us in our own lane: round it, where there is room, and back a moment later
function street.dodge(c: any, list: any, s0: number, v: number, x: number, y: number)
    if c.dodge ~= nil then
        local past = false
        if c.around then      -- by the one it went round: no longer than that on the wrong side
            past = c.age > (c.round or 0) + 1.5
            for _, q in list do if math.abs(q.o) < 2.2 and q.s > -(q.long + 3) and q.s < 16 then past = false end end
        end
        if c.age > c.dodge or past then
            local beside = false
            if c.around then for _, q in list do if math.abs(q.o) < 2 and math.abs(q.s) < q.long + 5 then beside = true end end end
            if beside and c.age < c.dodge + 6 then return end
            c.dodge = nil; c.around = nil; c.off = 0
        end
        return
    end
    for _, q in list do
        local time = q.s / math.max(1, v - q.v)
        local there = q.o + q.over * time * 0.6      -- it straightens out again, too
        if q.v < -1.5 and q.s > 3 and time < 1.7 and math.abs(there) < 1.1 + q.wide and math.abs(q.over) < q.fast * 0.6 then
            for _, far in { 2.8, 2.2 } do
                local to = there + (if there >= 0 then -far else far)
                local free = math.abs(to) > 0.8 and math.abs(to) < 3.2 and street.strip(c, s0, to, math.min(30, q.s))
                for _, w in list do if w ~= q and math.abs(w.o - to) < 1.1 + w.wide and w.s > -(w.long + 4) and w.s < 12 + v * 0.8 then free = false end end
                if free then
                    c.off, c.dodge = to, c.age + time + 0.5
                    c.others = math.max(c.others, v * 0.7)      -- steering does it, not standing still in front of it
                    street.log(string.format("gps_tools: street: dodges one at %.0f, %.0f: %.0f m away, %.0f m/s, %.1f m to the %s", x, y, q.s, q.v, math.abs(to), if to > 0 then "left" else "right"))
                    return
                end
            end
        end
    end
end
-- Really stuck, and nobody is solid for a moment: it still goes round them, as if it just fits. Over flat road, at the place where it overlaps the others least, between two of them as well
function street.sneak(c: any, list: any, s0: number, o0: number)
    if street.GHOST ~= 1 or (street.through <= 0 and c.sneak == nil) then return end
    local there = {}
    for _, h in street.ghosts do
        local x, y = nil, nil
        if vise.native.handle_valid(h) then x, y = vec("ENTITY::GET_ENTITY_COORDS", "h,b->v3", h, true) end
        if x ~= nil then
            local s, o = onWay(x, y, c.line)
            local long, wide = sizeOf(h)
            if s - s0 > -(long + 3.5) and s - s0 < 24 and math.abs(o) < 7 then table.insert(there, { s = s - s0, o = o, long = long, wide = wide }) end
        end
    end
    if #there == 0 then
        if c.sneak ~= nil then c.sneak = nil; c.off = 0; c.rest = 0.3 end
        return
    end
    local n = c.sneak
    if n == nil then
        n = { at = -9, low = 0, high = 0, over = 0 }; c.sneak = n
        c.over, c.nip, c.dodge, c.around, c.race = nil, nil, nil, nil, nil
    end
    if c.age > n.at + 0.4 then      -- how far the road is flat on both sides, for the next 20 m
        n.at = c.age
        local reach = { 6, 6 }
        for d = 3, 21, 6 do
            local q = c.line[math.clamp(math.floor((s0 + d) / 2) + 1, 1, #c.line)]
            local z0 = groundAt(q[1], q[2], q[3] + 1)
            for k, way in { 1, -1 } do
                local was, free = z0, 0
                if z0 ~= nil then for o = 0.6, 6, 0.6 do
                    local x, y = wayAt(s0 + d, way * o, c.line)
                    local g = groundAt(x, y, was + 1)
                    if g == nil or math.abs(g - was) > 0.09 then break end
                    was = g; free = o
                end end
                reach[k] = math.min(reach[k], free)
            end
        end
        n.high, n.low = math.max(0, reach[1] - 1.1), -math.max(0, reach[2] - 1.1)
    end
    local best, to, seen = 1e9, 0, 0
    for o = n.low, n.high, 0.3 do
        local cost, over = math.abs(o) * 0.05 + math.abs(o - c.off) * 0.12, 0
        for _, q in there do
            local much = math.max(0, 1.05 + q.wide - math.abs(q.o - o))
            over = math.max(over, much)
            cost += much * (if q.s < 14 then 1 else 0.4)
        end
        for _, q in list do if math.abs(q.o - o) < 1.2 + q.wide and q.s > -(q.long + 3) and q.s < 16 then cost += 6 end end      -- who is still solid
        if cost < best then best, to, seen = cost, o, over end
    end
    c.off, c.rest = to, 0.3
    if n.told ~= true then
        n.told = true
        street.log(string.format("gps_tools: Yeet mode: squeezes past, %.1f m to the %s, %.1f m of it through them, room from %.1f to %.1f", math.abs(to), if to > 0 then "left" else "right", seen, n.low, n.high))
    end
    local first = 99
    for _, q in there do if q.s > 0 then first = math.min(first, q.s - q.long - 2.4) end end
    c.others = math.min(c.others, if math.abs(o0 - to) > 0.4 and first > 0.5 and first < 12 then 2.4 else 7)      -- calmly: first out, then past
end
-- Yeet mode, in a turn: round somebody who stands there, over flat road, where nobody else is
function street.around(car: any, c: any, list: any, front: any, s0: number): number?
    local far = front.s + front.long + 6
    for _, o in { 3.6, -3.6, 3.1, -3.1, 4.6, -4.6 } do
        local to = front.o + o
        local free = math.abs(to) < 5 and street.strip(c, s0, to, far)
        for _, q in list do
            if free and q ~= front and math.abs(q.o - to) < 1.2 + q.wide and q.s > -(q.long + 4) and (q.s < far + q.long + 3 or (q.v < -1.5 and q.s + q.v * 4 < far + 6)) then free = false end
        end
        if free and wayBlocked({ line = c.line, s = s0 } :: any, car, to, far) == nil then return to end
    end
    return nil
end
-- Past the one in front? Which side, and up to where on the line. All of them where they will be by then
-- That far out on that side there was something solid just now: the other side, or closer past them (2026-12-28: 12 looks at the same barrier, and never one to the left)
function street.shut(c: any, side: number): boolean
    local s = c.shut
    return s ~= nil and s[2] > c.age and side * s[1] > 0 and math.abs(side) > math.abs(s[1]) - 0.3
end
-- Two lanes over, on a road with more lanes: is it one of ours, and can we cross the lane between? Only there it was free in 18 of 100 times held up, and we never looked (2026-12-28)
function street.further(c: any, list: any, side: number, v: number): string?
    local mid = side / 2
    if side > 0 and ((street.now or 0) - (street.farAt or -99) > 20 or (street.isTwoWay() and side > street.twoO - 2)) then return " nobody seen going our way there;" end
    for _, q in list do
        if q.v < -3 and q.s > 0 and math.abs(q.o - side) < 2.6 then return " one comes there;" end
        if math.abs(c.now) < 1.8 and math.abs(q.o - mid) < 1.2 + q.wide and q.s > -(q.long + 5 + math.max(0, q.v - v)) and q.s < q.long + 7 + math.max(0, v - q.v) * 1.5 then return " somebody between;" end
    end
    return nil
end
-- Driving there: on as long as it goes on and is no slower, else one lane back, from where the rest decides
function street.farLane(car: any, c: any, list: any, s: number, v: number, limit: number, z: number, x: number, y: number)
    local over = c.over
    local mid = math.sign(over.side) * PASS_LANE
    local slow, other, beside, must = nil :: any, nil :: any, nil :: any, nil :: string?
    for _, q in list do
        if math.abs(q.o - over.side) < 1.1 + q.wide and q.s > 0 then
            if q.v < -1.5 and q.s < (v - q.v) * 5 then must = "somebody comes" elseif slow == nil or q.s < slow.s then slow = q end
        elseif math.abs(q.o - mid) < 1.1 + q.wide then
            if q.s > -(q.long + math.max(1.5, 3.6 - math.max(0, v - q.v) * 0.3)) and q.s < q.long + 5 + math.max(0, v - q.v) * 1.1 then if beside == nil or q.s < beside.s then beside = q end end
            if q.s > 0 and (other == nil or q.s < other.s) then other = q end
        end
    end
    if limit - s < 50 + v * 5 then must = string.format("a turn in %.0f m", limit - s) end      -- in time: it takes two lanes
    if c.age > (over.looked or 0) then
        over.looked = c.age + 0.3
        over.gone = nil
        for d = 6, 20 + v * 3, 8 do
            street.work += 30
            if not street.laneThere(c.line, s + d, over.side) then over.gone = s + d break end
        end
        local at = if math.abs(c.now - over.side) < 1.2 then street.wall(car, c.line, s, over.side, z, math.min(100, 14 + v * 2.4)) else nil
        if at ~= nil then over.gone = math.min(over.gone or 1e9, s + at) end
    end
    if over.gone ~= nil then must = must or "the lane ends" end
    local held = slow ~= nil and slow.v < v + 1 and slow.s - slow.long < 15 + v * 1.6
    if held and (other == nil or other.v > slow.v + 1.5 or other.s - other.long > slow.s - slow.long + 18) then must = must or "slower there" end
    if must == nil then return end
    if beside == nil then
        street.log(string.format("gps_tools: street: one lane back at %.0f, %.0f, %.1f m/s, after %.1f s: %s", x, y, v, c.age - over.age, must))
        c.over = { side = mid, meant = mid, free = s + 40 + v, age = c.age, stay = true }
        c.off = mid
    elseif must ~= "slower there" then      -- no room yet: in behind the one beside us
        c.others, c.why = math.min(c.others, math.max(3, beside.v - 4)), "back a lane: " .. must
        if over.gone ~= nil then c.others = math.min(c.others, math.sqrt(12 * math.max(0, over.gone - s - 10))) end
    end
end
-- While it stays in another lane, that lane is where everything is measured from: gaps, lanes and risks are looked for from there as well.
-- It did not look at all: 10 s behind one at 65 km/h on a full highway (the player, 2026-12-28)
function street.shift(line: any, d: number): any      -- the same line, d metres further to the left
    local laid = {}
    for i, q in line do
        local a, b = line[math.max(1, i - 1)], line[math.min(#line, i + 1)]
        local dx, dy = b[1] - a[1], b[2] - a[2]
        local l = math.max(0.01, math.sqrt(dx * dx + dy * dy))
        laid[i] = { q[1] - dy / l * d, q[2] + dx / l * d, q[3] }
    end
    return laid
end
function street.known(d: number)      -- what is known of the lanes to the left, seen from d metres further to the left
    if street.twoO ~= nil then street.twoO -= d end
    if d > 1.8 then street.oursAt, street.farAt = street.farAt, nil      -- the lane left of here is two lanes left of there
    elseif d < -1.8 then street.farAt = street.oursAt; street.oursAt = street.now or 0 end      -- the one we come from: ours
end
function street.fromHere(car: any, c: any, list: any, x: number, y: number, v: number, s: number, limit: number, front: any): boolean      -- true: it goes, from the next look on
    local base = c.over.side
    local laid = street.shift(c.line, base)
    local s2 = onWay(x, y, laid)
    local there, first = {}, nil :: any
    for _, q in list do
        local n = table.clone(q)
        n.o -= base
        table.insert(there, n)
        if q == front then first = n end
    end
    if first == nil then return false end
    local twoO, ours, far = street.twoO, street.oursAt, street.farAt
    street.known(base)
    local c2 = setmetatable({ line = laid, now = c.now - base, off = 0, shut = { 0, -1 }, tried = 0 }, { __index = c }) :: any
    local side, free, why = street.look(car, c2, there, first, s2, v, limit - s + s2)
    street.twoO, street.oursAt, street.farAt = twoO, ours, far
    if street.dev == true then street.sides(c, side, why, false) end
    if side == nil then return false end
    local to = base + side
    if math.abs(to) < 1 then c.over.mind = true      -- simply back into the lane we came from
    else
        if math.abs(to) > 11 or street.wall(car, laid, s2 + 4 + v * 0.4, side, first.z or c.z or 0, math.min(110, free - s2 - v * 0.4 - 10)) ~= nil then return false end
        c.next = { base = base, side = side, free = free - s2 }
    end
    street.log(string.format("gps_tools: street: from the %s lane past one at %.1f m/s in %.0f m, at %.0f, %.0f, %.1f m/s: to %.1f m beside the line, %.1f from here", if base > 0 then "left" else "right", front.v, front.s, x, y, v, to, side))
    return true
end
function street.rebase(c: any, x: number, y: number, v: number)
    local n = c.next
    if n ~= nil then
        c.next = nil
        if c.over == nil or not c.over.stay or c.bend or c.base ~= nil then return end
        c.line = street.shift(c.line, n.base); c.base = n.base; street.known(n.base)
        c.now -= n.base; if c.at ~= nil then c.at -= n.base end
        local s = onWay(x, y, c.line)
        c.over = { side = n.side, free = s + n.free, age = c.age }; c.off = n.side
        c.from, c.to, c.all = streetTurn(c.line, s)
    elseif c.base ~= nil and (c.over == nil or c.over.stay or c.bend) then      -- done: measured from the route again, in the lane where we are
        local base = c.base
        local to = base + (if c.over ~= nil then c.over.side else 0)
        c.line = street.shift(c.line, -base); c.base = nil; street.known(-base)
        c.now += base; if c.at ~= nil then c.at += base end
        local s = onWay(x, y, c.line)
        if math.abs(to) < 1 then c.over = nil; c.off = 0
        else
            local far = math.abs(to) > 5.5
            c.over = { side = to, meant = to, free = s + 45 + v, age = c.age, stay = true, far = if far then true else nil }; c.off = to
        end
        c.from, c.to, c.all = streetTurn(c.line, s)
    end
    c.look = 0
end
-- Past them: does it stay in the lane it is in now? Of 1192 times back in above 60 km/h 1000 had no reason, 752 left a lane that was free for 70 m, and 574 overtook again within 12 s (2026-12-28).
-- Only a whole lane of our own direction that goes on, with no turn soon, and not when it is held up there while the old one is freer
function street.stays(c: any, list: any, s: number, v: number, limit: number): boolean
    local over = c.over
    local function no(why: string): boolean over.noStay = why return false end
    if v < 12 then return no("slow") end
    if over.side > 0 and street.isTwoWay() and PASS_LANE > street.twoO - 2 then return no("the other half of the road") end
    if c.bend or limit - s < 40 + v * 4 then return no(string.format("a turn in %.0f m", limit - s)) end
    if math.abs(over.side) < 2.3 or math.abs(over.side) > 5 then return no(string.format("no whole lane, %.1f m", over.side)) end
    if over.wall ~= nil then return no("something solid") end
    if over.side > 0 and (street.now or 0) - (street.oursAt or -99) > 20 then return no("nobody seen going our way there") end      -- nobody seen there that goes our way: it can be the other half of the road
    local lane = math.sign(over.side) * PASS_LANE
    local mine, home = 999, 999
    for _, q in list do
        local far = q.s - q.long
        if q.v < -3 and q.s > 0 and math.abs(q.o - lane) < 2.4 then if q.o > 2 then street.twoWay(q.o) end return no("somebody comes") end      -- only in that very lane: oncoming traffic on the left says nothing about the lane on the right
        if math.abs(q.o - lane) < 1.3 + q.wide then
            if q.s > -(q.long + 5) and q.s < q.long + 6 and math.abs(q.o - c.now) > 1.2 + q.wide * 0.5 then return no("somebody beside") end      -- somebody at its edge
            if q.s > 0 and q.v < v + 1 and far < 15 + (v - q.v) * 3 then mine = math.min(mine, far) end      -- the slower it goes, the further off: one that stands still at 100 km/h from 100 m
        elseif math.abs(q.o) < 1.6 and q.s > -(q.long + 5) and q.v < v + 1 then home = math.min(home, far) end
    end
    if mine < 999 and home > mine + 15 then return no("slower there") end
    if c.age > (over.roadAt or 0) then
        over.roadAt = c.age + 0.3; over.road = true
        for d = 6, 16 + v * 2.2, 8 do
            street.work += 60
            if not street.laneThere(c.line, s + d, lane) or not street.laneThere(c.line, s + d, lane + math.sign(lane) * 1.2) then over.road = false break end
        end
    end
    if not over.road then return no("the lane ends") end
    return true
end
-- Between two while overtaking: in the middle of the gap. Of 24 times with less than 0.6 m on one side, 21 had 0.6 m more on the other; 116 km/h past a standing truck that way cost 57 (2026-12-28).
-- How far to the left of where the overtake was meant (below 0: to the right), at most 0.7 m; nothing when only one side has somebody, what is on the other is not known then
function street.middle(list: any, side: number, v: number): number
    local left, right = nil :: number?, nil :: number?
    for _, q in list do
        if q.s > -(q.long + 3) and q.s < q.long + 5 + v * 1.6 and q.v < v + 2 then      -- beside us, or soon
            local d = q.o - side
            local room = math.abs(d) - q.wide - 1
            if math.abs(d) > 1.2 and room < 2.5 then
                if d > 0 then if left == nil or room < left then left = room end
                elseif right == nil or room < right then right = room end
            end
        end
    end
    if left == nil or right == nil or math.min(left, right) > 1 then return 0 end
    return math.clamp((left - right) / 2, -0.7, 0.7)
end
-- Close past somebody: at most 28 km/h faster than they are. Of 13049 cars passed in one night the ones closer than 2.3 m and faster than that cost speed 18 times as often (2026-12-28, 162 km/h past one at 100, in a bend)
-- Does it face our way? Who stands still has no speed to tell it by, so its nose does; looked at once for each car that stands
function street.facing(q: any): boolean
    if q.fast > 1.5 then return q.v > q.fast * 0.7 end
    if q.face == nil then
        local fx, fy = vec("ENTITY::GET_ENTITY_FORWARD_VECTOR", "h->v3", q.car)
        q.face = fx ~= nil and q.dx ~= nil and fx * q.dx + fy * q.dy > 0.7
    end
    return q.face
end
-- Next to our lane, facing our way and not on its way into it: that one does not slow us
function street.besides(c: any, q: any): boolean
    local free = 1.15 + q.wide
    if math.abs(q.o - c.off) < free or math.abs(q.o - c.now) < free then return false end
    if q.over * math.sign(q.o - c.off) < -1.2 and math.abs(q.o - c.off) < 5 then return false end
    return street.facing(q)
end
function street.tight(c: any, list: any, o: number, v: number): (number?, any)
    local over = c.over
    if not street.rough or over == nil or v < 14 or c.age - over.age < 1 or math.abs(c.now - over.side) > 0.3 or math.abs(o - c.now) > 1.2 then return nil end
    local go, who = nil :: number?, nil :: any
    for _, q in list do
        local room = q.s - q.long - 3
        if q.s > 0 and q.s < 60 and q.v > -1 and q.v < v - 8 and math.abs(q.o - o) > 1 and math.abs(q.o - o) < q.wide + (if street.facing(q) then 0.95 else 1.25) then      -- facing our way: only when we would really touch it
            local fit = math.sqrt((math.max(0, q.v) + 8) ^ 2 + 2 * street.TURN_BRAKE * math.max(0, room))
            if fit < v and (go == nil or fit < go) then go, who = fit, q end
        end
    end
    return go, who
end
-- Somebody behind us in the lane we want: out in front of them, they brake for us. Of 153 times that we came in within 15 m in front of somebody one ended in a touch. It counted as if we stood still ourselves, 126 s of waiting in one night (2026-12-28)
function street.behind(q: any, v: number): boolean
    return street.rough and v > 6 and math.abs(q.over) < 1 and q.v > -1 and q.v < v + 8 and q.s < -(q.long + 3.6 + math.max(0, q.v - v))
end
-- The gaps that are really there, between whoever we pass: the middle of each one our own car fits through, with more room to spare the faster we go. Only set distances were tried (the player, 2026-12-28)
-- How risky it is to go past there. 0: wide open. Little room beside somebody counts more the faster we pass, oncoming traffic most of all
function street.risk(c: any, list: any, side: number, v: number, free: number, time: number, front: any): number
    local least, meet = 3, 99
    street.work += #list * 6
    for _, q in list do
        if q.s > -(q.long + 5) and q.s < free + 6 and q.v > -3 and q.v < v + 1 and (q.s + q.v * time < free + 10) then
            least = math.min(least, math.min(math.abs(q.o - side), math.abs(q.o + street.sways(q, v) - side)) - (q.broad or q.wide) - 1)
        elseif q.v < -3 and q.s > 0 and q.o - side < 2.6 and q.o - side > -4 then meet = math.min(meet, q.s / (v - q.v) - time * 0.6) end      -- comes towards us there: seconds to spare
    end
    local r = math.max(0, 1.3 - least) * (1 + math.max(0, v - front.v) * 0.12)
    if side > 1.2 and street.isTwoWay() and side > street.twoO - 2.4 then r += 1.5 end      -- the half of the oncoming ones
    if meet < 99 then r += math.clamp(4 - meet, 0, 4) end
    if side < -PASS_LANE - 0.5 then r += 0.4 end
    return r + math.abs(side - c.now) * 0.12
end
-- How far to the side it will have gone when we get there
function street.sways(q: any, v: number): number
    if not street.rough or math.abs(q.over) < 0.4 or math.abs(q.over) > 1.5 or q.v < 2 or q.s < 0 then return 0 end
    return q.over * math.clamp(q.s / math.max(4, v - q.v), 0, 1.5)
end
function street.gaps(car: any, list: any, sides: any, v: number, free: number, time: number, slow: number): number
    local _, half = sizeOf(car)
    local need = math.clamp(half, 0.8, 1.4) + math.clamp(0.15 + (v - 14) * 0.012, 0.15, 0.45) + math.clamp((v - math.max(0, slow) - 12) * 0.03, 0, 0.5)      -- the faster past them the more: 0.45 m was not enough at 155 past 47 km/h, in a bend (2026-12-28)
    local taken = {}
    for _, q in list do
        if q.s > -(q.long + 5) and q.s < free + 6 and q.s + q.v * time < free + 6 and q.v < v + 3 and math.abs(q.o) < 10 then local go = street.sways(q, v) table.insert(taken, { q.o - (q.broad or q.wide) + math.min(0, go), q.o + (q.broad or q.wide) + math.max(0, go), q }) end
    end
    local found, by = street.openings(taken, need, 0)
    for i = 1, math.min(4, #by) do if math.abs(by[i]) < 5.6 then table.insert(found, math.min(3, #found) + 1, by[i]) end end
    for i = 1, math.min(6, #found) do
        local new = math.abs(found[i]) > 0.8 and math.abs(found[i]) < 8
        for _, o in sides do if math.abs(o - found[i]) < 0.15 then new = false end end
        if new then table.insert(sides, found[i]) end
    end
    return need
end
local function streetPass(car: any, c: any, list: any, front: any, s0: number, v: number, limit: number, only: number?): (number?, number, string)
    local narrow = street.rough and v > 7 and street.isTwoWay()      -- one lane each way: go for it
    local top = math.min(street.STREET_PASS * (if narrow or (street.rough and v > 15) then 1.25 else 1), math.max(12, math.sqrt(2 * street.TURN_BRAKE * math.max(0, limit - s0))))
    -- How long over d metres: it has to get up to speed first, and from a standstill it has to turn out as well
    local whole = top
    local first = math.max(3, math.floor(s0 / 2))
    local sharp, upto = {}, first - 1      -- the sharpest bend from here up to each point, worked out once: again for every distance ran past what a script may do in a frame, at 134 km/h (2026-12-28)
    local function takes(d: number): number
        local top = whole
        if street.rough then      -- no faster than the bends on the way allow
            local last = math.min(#c.line - 2, math.floor((s0 + d) / 2))
            while upto < last do
                upto += 1
                sharp[upto] = math.max(sharp[upto - 1] or 0, street.curve(c.line, upto))
                street.work += 14
            end
            local bend = sharp[last] or 0
            if bend > 0.005 then top = math.min(top, math.sqrt(street.TURN_GRIP / bend)) end
        end
        local up = math.max(0, top - v)
        local far = v * up / street.pull + up * up / (2 * street.pull)
        local t = if d < far then (math.sqrt(v * v + 2 * street.pull * d) - v) / street.pull else up / street.pull + (d - far) / math.max(top, v)
        return t + math.clamp((6 - v) / 6, 0, 1)
    end
    street.cut = nil
    local free = nil :: number?
    for d = front.s + front.long + (if street.rough then (if front.v < 8 then 8 else 10) else PASS_ROOM), (if street.rough then street.passFar(v) + 20 else 125), 3 do
        local time, ok = takes(d), true
        for _, q in list do if math.abs(q.o) < 2 and q.s > 2 then
            local gap = q.s + q.v * time - d      -- more than 0: ahead of us when we go back in. Who is behind us then brakes for us
            if math.abs(gap) < q.long + (if street.rough and gap < 0 then 3.6 elseif street.rough and q.v < 8 then 4.5 else 7) then ok = false break end
        end end
        if ok and d > front.s + front.v * time + front.long + (if street.rough then 3.6 else 7) then free = d break end
    end
    if street.rough and free == nil and limit - s0 > 45 then
        free = math.min(limit - s0 - 6, front.s + front.v * 4 + front.long + 25 + (if street.passFar(v) > 140 then 20 else 0), street.passFar(v))      -- a row without a gap: past the first ones all the same, and in where one opens
        if v >= 4 and free < front.s + front.v * takes(free) + front.long + 5 then 
            local worst, at = 0, 0
            for i = math.max(3, math.floor(s0 / 2)), math.min(#c.line - 2, math.floor((s0 + free) / 2)) do local b = street.curve(c.line, i) if b > worst then worst, at = b, i * 2 - s0 end end
            return nil, 0, string.format("not past it within %.0f m: that takes %.1f s, top %.0f, %.0f m of road known, sharpest %.4f in %.0f m", free, takes(free), top, limit - s0, worst, at)
        end      -- never a start that ends behind the same one
    end
    if free == nil then return nil, 0, "no gap to go back in" end
    local stuck = street.rough and v < 4 and front.v < 2      -- held up: every way on is a good one
    if stuck and s0 + free + 4 > limit and front.s + front.long + 7 < limit - s0 - 4 then free = limit - s0 - 4 end      -- in again right at the corner
    if s0 + free + (if street.rough then 4 else 12) > limit then return nil, 0, string.format("back in after %.0f m, but it turns or ends after %.0f m", free, limit - s0) end
    local x0, y0 = wayAt(s0, 0, c.line)
    local x1, y1 = wayAt(s0 + free, 0, c.line)
    local l = math.max(1, math.sqrt((x1 - x0) ^ 2 + (y1 - y0) ^ 2))
    local fx, fy = (x1 - x0) / l, (y1 - y0) / l
    local bent = 0
    for d = 10, free, 10 do      -- in a bend one does not see who comes. Yeet mode does: everybody within 230 m is known, along the bend
        local x, y = wayAt(s0 + d, 0, c.line)
        bent = math.max(bent, math.abs((y - y0) * fx - (x - x0) * fy))
        if bent > (if not street.rough then 3 else 30) then return nil, 0, "a bend" end
    end
    -- Nor where the road turns off soon after it, also a little: there one is stuck in the oncoming lane when somebody waits at the corner
    local far = math.min((#c.line - 2) * 2 - s0, free + 35)
    if far > free + 6 and not stuck then
        local x2, y2 = wayAt(s0 + far - 8, 0, c.line)
        local x3, y3 = wayAt(s0 + far, 0, c.line)
        local n = math.max(0.1, math.sqrt((x3 - x2) ^ 2 + (y3 - y2) ^ 2))
        if (x3 - x2) / n * fx + (y3 - y2) / n * fy < (if street.rough then 0.5 else 0.94) then return nil, 0, "a turn right after it" end      -- 20 degrees
    end
    local why = ""
    local swing = if street.rough then math.clamp((v - 14) * 0.09, 0, 1.3) else 0      -- at speed it swings out further than where it goes: up to 1.9 m at 105 km/h, once into the rail
    local time = if street.rough then takes(free + 5) + 0.3 else takes(free + 10) + 0.5
    local sides = if only ~= nil then { only } else { -PASS_LANE, PASS_LANE }
    if street.rough and only == nil and v > 8 and limit - s0 > 90 + v * 5 then table.insert(sides, -2 * PASS_LANE) table.insert(sides, 2 * PASS_LANE) end
    if street.rough and only == nil and front.v < (if street.isTwoWay() then 32 else 17) and c.age > (c.tried or 0) then      -- a slow queue: any opening we fit through, not only a whole lane
        c.tried = c.age + 0.25; street.opened, street.openedAt = "", c.age
        if front.v < 3 then for _, o in { front.o + front.wide + 1.4, front.o - front.wide - 1.4 } do if math.abs(o) > 0.8 and math.abs(o) < 5 then table.insert(sides, o) end end end      -- just past this one, wherever in the lane it stands
        if narrow and front.v >= 12 then table.insert(sides, -math.max(2.4, front.wide + 1.55 - math.clamp(front.o, -0.3, 0.5))) end      -- over the shoulder, close past it
        for _, o in (if stuck then { 2.6, 3.1, 4.6, 5.8, 7.2 } else { 2.6, 3.1 }) do table.insert(sides, -math.max(o, front.wide + 1.7)) table.insert(sides, math.max(o, front.wide + 1.7)) end
    end
    local set, need = #sides, 1.3
    if street.rough and only == nil then need = street.gaps(car, list, sides, v, free, time, front.v) end
    local rim = {} :: any
    street.me = car
    if street.rough and only == nil and front.v < v + 2 and (street.now or 0) > (street.rimAt or 0) then      -- between it and the barrier
        street.rimAt = (street.now or 0) + 0.4
        local _, half = sizeOf(car)
        for _, way in { -1, 1 } do
            if way < 0 or (not street.isTwoWay() and (street.now or 0) - (street.oursAt or -99) < 20) then
                local o = street.rim(c.line, s0, front, front.broad or front.wide, way, 0, free, half, math.max(v, 8) - front.v)
                if o ~= nil and math.abs(o) > 0.8 and math.abs(o) < 6 then for i = #sides, 1, -1 do if math.abs(sides[i] - o) < 0.1 then table.remove(sides, i) if i <= set then set -= 1 end end end table.insert(sides, o); rim[o] = true end
            end
        end
    end
    local own, risk, edge = {}, {}, math.clamp((v - 17) * 0.05, 0, 0.6)      -- own: a gap that was worked out. Edge: room for swinging out, when it is fast
    for i = set + 1, #sides do own[sides[i]] = true end
    if street.rough and only == nil then      -- the way with the least risk first, a gap or a lane alike; it took the first one that was possible, lanes before gaps (the player, 2026-12-28)
        for _, side in sides do risk[side] = street.risk(c, list, side, v, free, time, front) end
        local first = sides[1]
        table.sort(sides, function(a, b) return if risk[a] ~= risk[b] then risk[a] < risk[b] else a < b end)
        street.firstWas = first
    end
    for _, side in sides do
        local beside = if own[side] then need else 1.3      -- from its middle to the side of the next car
        if street.tired() then street.log("gps_tools: street: too much to look at in one frame, the rest later") break end
        if not stuck and (risk[side] or 0) > (if street.rough and front.v < 2 then 5.5 else 3) then why ..= if side < 0 then " right: too risky;" else " left: too risky;" continue end      -- the best there is can still be a bad idea: a moment later there is another one
        if street.shut(c, side) then why ..= if side < 0 then " right: a rail;" else " left: a rail;" continue end
        do
            local lane = math.abs(side) == PASS_LANE or math.abs(side) == 2 * PASS_LANE
            local ok = side < 0 or free + 15 * time < PASS_SEEN or (street.passFar(v) > 140 and free + 25 * time < 320)
            why ..= if side == -2 * PASS_LANE then " further right:" elseif side == 2 * PASS_LANE then " further left:" elseif side < 0 then " right:" else " left:"
            if math.abs(side) == 2 * PASS_LANE then
                local no = street.further(c, list, side, v)
                if no ~= nil then ok = false; why ..= no end
            end
            if ok and street.rough and math.abs(side) > PASS_LANE + 0.2 and math.abs(side) ~= 2 * PASS_LANE then      -- on the way over there nobody may be in between
                for _, q in list do
                    local o = q.o * math.sign(side)
                    if o > 0.8 and o < math.abs(side) - 0.8 and q.s > -(q.long + 5) and q.s - q.long < 5 + math.max(0, v - q.v) * (0.8 + math.abs(side) * 0.3) then ok = false; why ..= " somebody between;" break end
                end
            elseif not ok then why ..= " too far to see;" end
            if ok then for _, q in list do
                local there = q.s + q.v * time
                if math.abs(q.over) > 1.5 and math.abs(q.v) < q.fast * 0.7 and q.s > 3 and q.s < free + 25 then      -- the traffic that crosses: where it is when we get there
                    local when = takes(q.s)
                    local a, b = q.o + q.over * (when - 0.8), q.o + q.over * (when + 0.8)
                    if math.min(a, b) < math.max(0, side) + 2.5 and math.max(a, b) > math.min(0, side) - 2.5 and not (stuck and q.s > 25) and not street.yields(q, math.min(math.abs(q.o), math.abs(q.o - side)) - 1.5 - q.long, v) then ok = false; why ..= string.format(" one crosses at %.0f m;", q.s) break end
                end
                -- Somebody who drives our way in that lane, further on: only in our way if we catch up before we are back in. It counted as standing still there (2026-12-28)
                local away = street.rough and q.v > 2 and q.s > front.s * 0.5 and q.s > q.long + 8 and math.abs(q.over) < 1
                if away then for _, part in { 0.4, 0.7, 1 } do
                    local d = free * part
                    if d > q.s + q.v * takes(d) - q.long - 7 then away = false break end
                end end
                if not away and street.behind(q, v) then away = true; if math.abs(q.o - side) < 1.3 + q.wide then street.cut = q.s end end
                if away then
                    -- not reached: not in the way
                elseif (math.min(math.abs(q.o - side), math.abs(q.o + street.sways(q, v) - side)) < beside + (q.broad or q.wide) - 0.01 or (street.rough and side > 2 and q.v < -5 and q.o > 1.5 and q.o < 8)) and math.max(q.s, there) > -(q.long + 5) and math.min(q.s, there) < free + 6 + (if street.rough and q.v < -1.5 then (if narrow then 0.65 else 1.1) * (math.min(top, v + 8) - q.v) else 0) then ok = false; why ..= string.format(" a car at %.0f m, %.0f m/s;", q.s, q.v) break end
            end end
            if ok and own[side] and not rim[side] and math.abs(side) > 1 then      -- a gap lies on the road, never on a pavement beside it
                local inner = math.sign(side) * (math.abs(side) - 0.4)
                for d = 6, free, 8 do if not street.laneThere(c.line, s0 + d, inner) then ok = false; why ..= string.format(" no road after %d m;", d) break end end
            end
            if ok and street.rough and street.joins(c.line, list, s0, side, free, time) then ok = false; why ..= " one comes round the corner;" end
            if ok and rim[side] then
                -- measured already
            elseif ok and not lane then
                if not street.strip(c, s0, side, free, if own[side] then math.max(edge, swing) elseif side < 0 and front.v >= 12 and street.isTwoWay() then 0 else swing) then ok = false; why ..= string.format(" no room at %.1f m;", math.abs(side)) end
            elseif ok then for d = 6, free, 6 do
                if not street.laneThere(c.line, s0 + d, side) or (side < 0 and not street.laneThere(c.line, s0 + d, side - 1.2)) then ok = false; why ..= string.format(" no lane after %d m;", d) break end
            end end
            if ok then
                local x, y, z = vec("ENTITY::GET_ENTITY_COORDS", "h,b->v3", car, true)
                local at = if x ~= nil then wayBlocked((if bent > 1.2 or (street.rough and street.isTwoWay()) then { line = c.line, s = s0 } else { x = x0, y = y0, z = z, fx = fx, fy = fy }) :: any, car, side, free, if rim[side] then 0.1 elseif lane then swing * 0.6 elseif own[side] then math.max(edge, swing) elseif side < 0 and front.v >= 12 and street.isTwoWay() then 0.1 else swing) else 0
                if at ~= nil then ok = false; why ..= string.format(" something stands there after %.0f m;", at) end
            end
            if ok then street.bent = bent; if own[side] then street.log(string.format(if rim[side] then "gps_tools: street: through the measured gap at the edge at %.1f m, needs %.1f, risk %.1f" else "gps_tools: street: a real gap at %.1f m beside the line, needs %.1f m, risk %.1f", side, 2 * need, risk[side] or 0)) end
                if risk[side] ~= nil then
                    local all = "" for i = 1, math.min(7, #sides) do all ..= string.format(" %.1f%s %.1f;", sides[i], if own[sides[i]] then "g" else "", risk[sides[i]]) end
                    street.log(string.format("gps_tools: street: picks %.1f out of%s", side, all))
                end
                return side, s0 + free, "" end
        end
    end
    if #sides > 2 then street.opened = why end
    return nil, 0, why
end
street.look = streetPass
-- Is there road under the line? A bridge that is open: the line of the route goes on over the water all the same. nil: not known
function street.solid(own: any, x: number, y: number, z: number, near: boolean): boolean?
    local ground = groundAt(x, y, z + 2)      -- the line can lie some metres off on a slope
    if ground ~= nil and ground > z - 4 then return true end
    local id = call("SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE", "v3,v3,i32,h,i32->i32", x, y, z + 5, x, y, z - 4, 17, own, 4)
    if type(id) ~= "number" or id == 0 then return nil end
    local hit, a, b, c = buffer.create(4), buffer.create(16), buffer.create(16), buffer.create(16)
    if call("SHAPETEST::GET_SHAPE_TEST_RESULT", "i32,buf,buf,buf,buf,b->i32", id, hit, a, b, c, false) ~= 2 then return nil end
    if buffer.readi32(hit, 0) ~= 0 then return true end
    return if ground == nil and not near then nil else false      -- far away it may just not be loaded yet
end
-- Metres to where the road stops, nil: it goes on. A few points each time, all of them within half a second
-- On a high bridge the line can lie many metres above or below the road. The height we drive at says more: is there road at about that height, as steep as roads are?
function street.deck(own: any, x: number, y: number, d: number): boolean
    local _, _, z = vec("ENTITY::GET_ENTITY_COORDS", "h,b->v3", own, true)
    if z == nil then return false end
    local up = 2 + math.max(0, d) * 0.06
    local ground = groundAt(x, y, z + up)
    return ground ~= nil and math.abs(ground - z) < up + 1
end
-- Somebody drives there, so there is road, whatever the ground says: at a high bridge the car waited three minutes while the others drove past it, up to 86 km/h (2026-12-28)
function street.driven(list: any, d: number): boolean
    for _, q in list or {} do if math.abs(q.o) < 12 and math.abs(q.v) > 4 and q.s > d + 4 and q.s < d + 18 then return true end end
    return false
end
-- A roof over us, up to 6 m: then we are in a parking garage or a tunnel, and what lies ahead is no bridge that is open (2026-12-28: two minutes in front of a wall in a garage)
function street.roofed(own: any): boolean
    local x, y, z = vec("ENTITY::GET_ENTITY_COORDS", "h,b->v3", own, true)
    if x == nil then return false end
    local id = call("SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE", "v3,v3,i32,h,i32->i32", x, y, z + 1.6, x, y, z + 6, 17, own, 4)
    if type(id) ~= "number" or id == 0 then return false end
    local hit, a, b, c = buffer.create(4), buffer.create(16), buffer.create(16), buffer.create(16)
    return call("SHAPETEST::GET_SHAPE_TEST_RESULT", "i32,buf,buf,buf,buf,b->i32", id, hit, a, b, c, false) == 2 and buffer.readi32(hit, 0) ~= 0
end
function street.hole(own: any, c: any, s0: number, v: number, list: any): number?
    local gap, sure = street.open, street.spanned
    if sure ~= nil then      -- known to be fine: over it, no looking again
        if (street.now or 0) > sure.till then street.spanned = nil
        else
            local s = onWay(sure[1], sure[2], c.line)
            if s > s0 - 40 and s < s0 + 160 then street.open = nil return nil end
        end
    end
    local to = if gap ~= nil then onWay(gap[1], gap[2], c.line) - s0 else 0
    local seen = gap ~= nil and street.driven(list, to)
    if gap ~= nil and (seen or street.deck(own, gap[1], gap[2], to)) then
        street.log("gps_tools: street: " .. (if seen then "somebody drives there" else "there is road at our height") .. ", so the bridge is not open: on")
        street.open, street.spanned = nil, { gap[1], gap[2], till = (street.now or 0) + 60 }
        return nil
    end
    if gap ~= nil then
        local s = onWay(gap[1], gap[2], c.line)
        if s < s0 - 5 or s > s0 + 130 then street.open = nil
        else
            gap[4] = if street.solid(own, gap[1], gap[2], gap[3], true) == false then 0 else gap[4] + 1
            if gap[4] < 20 then return s - s0 end      -- two seconds of road before we trust it
            street.log("gps_tools: street: the road is there again, on")
            street.open = nil
        end
    end
    local far = math.clamp(30 + v * 3.2, 40, 100)
    for _ = 1, 6 do
        local d = (street.seek or 0) + 4
        if d > far then d = 4 end
        street.seek = d
        local i = math.floor((s0 + d) / 2) + 1
        local q, next_ = c.line[i], c.line[i + 2]
        if STREET_LOG and d == 40 and q ~= nil then      -- test runs only: what the game says is there
            local g = groundAt(q[1], q[2], q[3] + 2)
            street.log(string.format("ROAD at %.0f, %.0f: line %.1f, ground %s, solid %s", q[1], q[2], q[3], if g ~= nil then string.format("%.1f", g) else "-", tostring(street.solid(own, q[1], q[2], q[3], true))))
        end
        if q ~= nil and next_ ~= nil and street.solid(own, q[1], q[2], q[3], d < 70) == false and street.solid(own, next_[1], next_[2], next_[3], d < 70) == false and not (street.deck(own, q[1], q[2], d) and street.deck(own, next_[1], next_[2], d + 4)) then
            if street.roofed(own) then
                street.log(string.format("gps_tools: street: no road at %.0f, %.0f, %.0f m ahead, but there is a roof over us: no bridge", q[1], q[2], d))
                street.open, street.spanned = nil, { q[1], q[2], till = (street.now or 0) + 20 }
                return nil
            end
            street.open = { q[1], q[2], q[3], 0 }
            street.log(string.format("gps_tools: street: no road at %.0f, %.0f, %.0f m ahead: a bridge that is open? It waits", q[1], q[2], d))
            return d
        end
    end
    return nil
end
-- A queue at the corner where we turn off: there is no room to go back in before it. So past them on the inside of the turn, and round the corner from there
function street.nip(car: any, c: any, list: any, s0: number, v: number, at: number?): (number?, string)
    if c.from == nil or c.from - s0 < 4 or c.from - s0 > 60 then return nil, "no turn near" end
    local to = c.from - s0
    local side = at or PASS_LANE * math.sign(c.all)
    local nose = 0
    for _, q in list do
        if math.abs(q.o) < 2 and q.s > 2 and q.s - q.long < to + 3 then
            if q.fast > 1.5 then return nil, "the queue drives" end
            nose = math.max(nose, q.s + q.long)
        end
    end
    if nose == 0 or nose > to + 8 then return nil, "the queue stands on the crossing" end
    local past = math.max(nose + 3, to)
    local time = if street.rough then (math.sqrt(v * v + 2 * street.pull * (past + 5)) - v) / street.pull + math.clamp((6 - v) / 6, 0, 1) * 0.6 + 0.3
        else (math.sqrt(v * v + 6 * (past + 8)) - v) / 3 + math.clamp((6 - v) / 6, 0, 1) + 0.7
    for _, q in list do
        if math.abs(q.o - side) < 1.3 + q.wide then
            local there = q.s + q.v * time
            if math.max(q.s, there) > -(q.long + 5) and math.min(q.s, there) < past + 8 then return nil, string.format("a car beside the queue at %.0f m, %.0f m/s", q.s, q.v) end
        end
    end
    if at ~= nil then      -- an opening that is no lane
        if not street.strip(c, s0, side, math.max(4, to - 4)) then return nil, string.format("no room beside the queue at %.1f m", side) end
    else for d = 4, math.max(4, to - 4), 4 do
        if not street.laneThere(c.line, s0 + d, side) or (side < 0 and not street.laneThere(c.line, s0 + d, side - 1.2)) then return nil, string.format("no lane beside the queue after %d m", d) end
    end end
    local x, y, z = vec("ENTITY::GET_ENTITY_COORDS", "h,b->v3", car, true)
    local x0, y0 = wayAt(s0, 0, c.line)
    local x1, y1 = wayAt(s0 + to, 0, c.line)
    local l = math.max(1, math.sqrt((x1 - x0) ^ 2 + (y1 - y0) ^ 2))
    if x == nil or wayBlocked({ x = x0, y = y0, z = z, fx = (x1 - x0) / l, fy = (y1 - y0) / l } :: any, car, side, to) ~= nil then return nil, "something stands beside the queue" end
    return side, ""
end
-- On the way past them: true as long as it goes on
function street.nipOn(c: any, list: any, s0: number, v: number): boolean
    local to = c.from ~= nil and c.from - s0 or -9
    local still, beside, drives, comes = false, false, false, false
    for _, q in list do
        if math.abs(q.o) < 2 and q.s > -(q.long + 5) and q.s < to + 8 then
            still = true
            if q.s < q.long + 3 then beside = true elseif q.fast > 2.5 then drives = true end
        elseif math.abs(q.o - c.nip.side) < 1.3 + q.wide and q.s > 0 and q.v < -1.5 and q.s / (math.max(v, 6) - q.v) < math.max(1, to / math.max(v, 6) + 0.5) then comes = true end
    end
    local why = if not still or to < -4 then "past the queue" elseif not beside and drives then "the queue drives" elseif not beside and comes then "somebody comes" else nil
    if why == nil then return true end
    street.log(string.format("gps_tools: street: queue at the corner: %s, %.1f m/s, after %.1f s", why, v, c.age - c.nip.age))
    c.off, c.rest, c.nip = 0, if why == "past the queue" then 1 else 2, nil
    return false
end
-- Yeet mode: a line of our own through a turn, wide in, close to the inside, wide out, so it takes the turn faster with the same grip. Only over flat road without a kerb, and only when
-- nobody is or comes there. The road is felt out a few points at a time, so no frame takes long; until then, and when it does not fit, it is the line of the route
street.RACE_IN, street.RACE_OUT, street.RACE_SIDE, street.race = 1.8, 1.5, 1.45, true      -- metres off the line at most, on the inside and on the outside; half our car and some room (0.7 more on the inside: the steering itself cuts the corner a bit too)
-- Something solid right beside a line of our own, where it leaves the route: a pole or a wall on flat ground is no kerb, and nobody looked for it. Four hard hits in one night (2026-12-28)
function street.beside(car: any, line: any, was: any, from: number, to: number, inside: number): number?      -- inside: 1 when the turn goes to the left
    local z = nil :: number?
    for i = from, to - 2, 2 do
        local a, b = line[i], line[i + 2]
        if a == nil or b == nil then break end
        local z1 = groundAt(a[1], a[2], (z or a[3]) + 1) or z or a[3]
        local z2 = groundAt(b[1], b[2], z1 + 1) or z1
        z = z2
        street.work += 40
        if math.abs(a[1] - was[i][1]) + math.abs(a[2] - was[i][2]) + math.abs(b[1] - was[i + 2][1]) + math.abs(b[2] - was[i + 2][2]) > 0.5 then
            local dx, dy = b[1] - a[1], b[2] - a[2]
            local l = math.max(0.01, math.sqrt(dx * dx + dy * dy))
            for _, side in { -1.35, 0, 1.35, 1.9 * inside } do      -- the car cuts the corner a bit more than the line does: a sign post on the inside took it at 41 km/h
                local ox, oy = -dy / l * side, dx / l * side
                local id = call("SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE", "v3,v3,i32,h,i32->i32", a[1] + ox, a[2] + oy, z1 + 0.6, b[1] + ox, b[2] + oy, z2 + 0.6, 17, car, 4)
                if type(id) == "number" and id ~= 0 then
                    local hit, p, q, n = buffer.create(4), buffer.create(16), buffer.create(16), buffer.create(16)
                    if call("SHAPETEST::GET_SHAPE_TEST_RESULT", "i32,buf,buf,buf,buf,b->i32", id, hit, p, q, n, false) == 2 and buffer.readi32(hit, 0) ~= 0 and not street.beast(car, p, q) then return i end
                end
            end
        end
    end
    return nil
end
function street.raceTick(c: any, list: any, s0: number, v: number, car: any)
    local r = c.race
    if r == nil then
        if c.raced or not street.race or not street.rough or street.heavy or not c.bend or c.from == nil or c.over ~= nil or c.nip ~= nil or c.dodge ~= nil or math.abs(c.now) > 0.8 or math.abs(c.off) > 0.1
            or c.from - s0 < 10 or math.abs(c.all) < 40 or math.abs(c.all) > 130 then return end
        c.raced = true
        r = { first = math.floor(s0 / 2) + 5, last = math.min(#c.line - 3, math.floor(c.to / 2) + 13), low = {}, high = {}, line = c.line }
        if r.first < 2 or r.last - r.first < 14 then return end
        r.at = r.first; c.race = r
    end
    if r.line ~= c.line or r.last + 1 > #c.line or c.over ~= nil or c.nip ~= nil then c.race = nil return end      -- the line can get shorter under our hands, when the route is worked out again (2026-12-28)
    local inside = math.sign(c.all)
    for _ = 1, 8 do
        if r.at > r.last then break end
        local i = r.at
        local q = c.line[i]
        local z0 = groundAt(q[1], q[2], q[3] + 1)
        for _, way in { 1, -1 } do      -- 1 is to the left
            local most, free, was = if way == inside then street.RACE_IN else street.RACE_OUT, 0, z0
            local room = street.RACE_SIDE + (if way == inside then 0.7 else 0)
            if z0 ~= nil then
                for o = 0.5, most + room + 0.4, 0.5 do
                    local x, y = wayAt((i - 1) * 2, way * o, c.line)
                    local g = groundAt(x, y, was + 1)
                    if g == nil or math.abs(g - was) > 0.09 then break end
                    was = g; free = o
                end
            end
            if way == 1 then r.high[i] = math.clamp(free - room, 0, most) else r.low[i] = -math.clamp(free - room, 0, most) end
        end
        r.at += 2
    end
    if r.at <= r.last then return end
    c.race = nil
    -- The points 4 m apart, each pulled to where the line bends least, within that room
    local n, from = 0, r.first
    local px, py, nx, ny, low, high, d = {}, {}, {}, {}, {}, {}, {}
    for i = from, r.last, 2 do
        n += 1
        local a, b = c.line[i - 1], c.line[i + 1]
        local dx, dy = b[1] - a[1], b[2] - a[2]
        local l = math.max(0.01, math.sqrt(dx * dx + dy * dy))
        px[n], py[n], nx[n], ny[n], low[n], high[n], d[n] = c.line[i][1], c.line[i][2], -dy / l, dx / l, r.low[i], r.high[i], 0
    end
    for _ = 1, 260 do
        for i = 3, n - 2 do      -- the first two and the last two stay: there it joins the line of the route
            local tx, ty = 0, 0
            for k, w in { [-2] = -1, [-1] = 4, [1] = 4, [2] = -1 } do tx += w * (px[i + k] + nx[i + k] * d[i + k]); ty += w * (py[i + k] + ny[i + k] * d[i + k]) end
            d[i] = math.clamp(((tx / 6 - px[i]) * nx[i] + (ty / 6 - py[i]) * ny[i]), low[i], high[i])
        end
    end
    local line, most = table.clone(c.line), 0
    for i = from, from + (n - 1) * 2 do
        local k = (i - from) / 2 + 1
        local j = math.floor(k)
        local o = if j >= n then d[n] else d[j] + (d[j + 1] - d[j]) * (k - j)
        local x, y = wayAt((i - 1) * 2, o, c.line)
        line[i] = { x, y, c.line[i][3] }
        most = math.max(most, math.abs(o))
    end
    -- Faster this way? And is nobody there by the time we are
    local function tight(l: any): number
        local worst = 0
        for i = from, from + (n - 1) * 2 do worst = math.max(worst, math.rad(math.abs(streetBend(l, i))) / 4) end
        return worst
    end
    local was, now = tight(c.line), tight(line)
    if now > was * 0.92 then return end
    local here = math.floor(s0 / 2) + 1
    local pace = math.max(9, (v + math.sqrt(street.TURN_GRIP / math.max(0.01, now))) / 2)
    for i = from, from + (n - 1) * 2 do
        local x, y = line[i][1], line[i][2]
        if math.abs(x - c.line[i][1]) + math.abs(y - c.line[i][2]) > 0.4 then
            for _, q in list do
                local t = if q.fast > 1 then (i - here) * 2 / pace else 0
                local ex, ey = x - q.x - q.vx * t, y - q.y - q.vy * t
                if ex * ex + ey * ey < (2.3 + (if q.fast > 1 then 1.7 else 0.4) + q.long * 0.35) ^ 2 then
                    street.log(string.format("gps_tools: turn: its own line does not fit, somebody %.0f m ahead", q.s))
                    return
                end
            end
        end
    end
    local solid = street.beside(car, line, c.line, from, from + (n - 1) * 2, inside)
    if solid ~= nil then
        street.log(string.format("gps_tools: turn: its own line does not fit, something solid beside it at %.0f, %.0f", line[solid][1], line[solid][2]))
        return
    end
    c.line = line
    street.log(string.format("gps_tools: turn: its own line, up to %.1f m beside the route, %.0f km/h instead of %.0f", most, 3.6 * math.sqrt(street.TURN_GRIP / math.max(0.005, now)), 3.6 * math.sqrt(street.TURN_GRIP / math.max(0.005, was))))
end
-- The route goes back the way we came, after a stop say: turn round where we are, as a driver does. In with the wheel right over, back with it the other way, and on. Never over
-- a kerb. The game's driver had no answer to that: it stood there until it was put on the other side
function street.turnRound(car: any, gx: number, gy: number, side: number, v: number, x: number, y: number)
    street.round = { gx = gx, gy = gy, side = side, age = 0, step = 0, back = false, still = 0, x = x, y = y, moves = 0, wait = 0, free = 9, look = 0 }
    street.log(string.format("gps_tools: turns round at %.0f, %.0f, %.1f m/s, to the %s", x, y, v, if side > 0 then "left" else "right"))
end
-- Metres that are flat and free before the bumper, or behind it, along the bend it drives there
function street.roomFor(car: any, x: number, y: number, z: number, head: number, way: number, side: number): number
    local was = groundAt(x, y, z)
    if was == nil then return 9 end
    local base = was
    for d = 1, 7.5, 0.5 do      -- from the middle of the car
        local bent = head + side * way * math.max(0, d - 2.2) / 11      -- the nose swings to where the wheel points, the tail the other way
        local g = nil :: number?
        for _, w in { -0.8, 0.8 } do
            local px, py = x + math.cos(bent) * d * way - math.sin(bent) * w, y + math.sin(bent) * d * way + math.cos(bent) * w
            local here = groundAt(px, py, was + 0.6)
            if here == nil or math.abs(here - was) > 0.11 then return math.max(0, d - 2.7) end
            g = if g == nil then here else (g + here) / 2
        end
        was = g :: number
    end
    local tx, ty = x + math.cos(head + side * way * 0.25) * 6 * way, y + math.sin(head + side * way * 0.25) * 6 * way
    local id = call("SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE", "v3,v3,i32,h,i32->i32", x, y, base + 0.7, tx, ty, was + 0.7, 19, car, 4)
    if type(id) == "number" and id ~= 0 then
        local hit, a, b, c = buffer.create(4), buffer.create(16), buffer.create(16), buffer.create(16)
        if call("SHAPETEST::GET_SHAPE_TEST_RESULT", "i32,buf,buf,buf,buf,b->i32", id, hit, a, b, c, false) == 2 and buffer.readi32(hit, 0) ~= 0 and not street.beast(car, a, b) then
            local hx, hy = buffer.readf32(a, 0), buffer.readf32(a, 8)
            local far = math.sqrt((hx - x) ^ 2 + (hy - y) ^ 2)
            return if far > 0.5 and far < 7 then math.max(0, far - 2.7) else 1.5
        end
    end
    return 4.8
end
function street.roundTick(car: any, dt: number, x: number, y: number, z: number, vx: number, vy: number, fx: number, fy: number, v: number): boolean
    local r = street.round
    r.age += dt; r.step += dt; r.look -= dt
    street.stuck, street.held = 0, 0
    local head = math.atan2(fy, fx)
    local left = degrees(math.deg(math.atan2(r.gy, r.gx) - head))      -- degrees to go, above 0 to the left
    if left * r.side < -60 then left += 360 * r.side end      -- the long way round is the way we began
    local on = vx * fx + vy * fy
    if math.abs(left) < 28 and (not r.back or v < 1.5) then
        street.log(string.format("gps_tools: turned round after %.1f s, %d times back, at %.0f, %.0f", r.age, r.moves, x, y))
        street.round, street.rest, street.wait, passRest = nil, 0, 0, 0
        return true
    end
    if r.age > 16 or street.never or street.age > 6 then
        street.log(string.format("gps_tools: turning round: not done after %.0f s, %.0f degrees to go", r.age, math.abs(left)))
        street.round, street.noRound, passBack, passRest = nil, (street.now or 0) + 12, 0.15, 1.5
        return true
    end
    r.still = if v < 0.4 then r.still + dt else 0
    if r.slow ~= true then      -- first down to a walking pace, straight on
        if v > 6.5 and r.age < 3 then pad("INPUT_VEH_MOVE_LR", 0); pad("INPUT_VEH_CAR_BRAKE", 1); return true end
        r.slow, r.step = true, 0
    end
    if r.look <= 0 then
        r.look = 0.1
        r.free = street.roomFor(car, x, y, z, head, if r.back then -1 else 1, if r.back then -r.side else r.side)
    end
    local stop = r.free < 0.5 + math.abs(on) * 0.22 + on * on / 14
    if r.wait <= 0 and r.moves == 0 and not r.back and r.step < 3 and v < 3 then      -- before we lie across the road: whoever is nearly there goes first
        for _, q in carsAround(car, 60) or {} do
            local dx, dy = x - q.x, y - q.y
            local far, fast = math.sqrt(dx * dx + dy * dy), math.sqrt(q.vx * q.vx + q.vy * q.vy)
            if fast > 4 and (q.vx * dx + q.vy * dy) > 0.9 * fast * far and far / fast < 1.6 then pad("INPUT_VEH_MOVE_LR", 0); pad("INPUT_VEH_HANDBRAKE", 1); return true end
        end
    end
    r.wait = 1
    if (stop and math.abs(on) < 1.2 and r.step > 0.3) or (r.still > 0.7 and r.step > 0.9) or (r.back and math.abs(left) < 45 and r.step > 0.6) or (r.back and (x - r.x) ^ 2 + (y - r.y) ^ 2 > 36) then
        r.back = not r.back; r.step = 0; r.still = 0; r.look = 0; r.x = x; r.y = y; r.free = 5
        if r.back then r.moves += 1 end
        stop = false
    end
    pad("INPUT_VEH_MOVE_LR", if r.back then r.side else -r.side)
    if r.back then
        if on > 0.5 then pad("INPUT_VEH_CAR_BRAKE", 1)
        elseif stop then pad("INPUT_VEH_HANDBRAKE", 1)
        else pad("INPUT_VEH_CAR_BRAKE", if on > -4 then 0.9 else 0) end
    elseif on < -0.5 then pad("INPUT_VEH_CAR_ACCELERATE", 1)
    elseif stop or on > 6.5 then pad("INPUT_VEH_CAR_BRAKE", if on > 0.8 then 1 else 0); if on <= 0.8 then pad("INPUT_VEH_HANDBRAKE", 1) end
    else pad("INPUT_VEH_CAR_ACCELERATE", if on < 5 then 0.7 else 0.1) end
    return true
end
crossTick = function(dt: number): boolean
    street.age += dt
    street.rest -= dt
    if cross == nil and street.round == nil and (street.age > 1.2 or #street.raw < 2 or high ~= nil or street.never) then return false end
    local ped = call("PLAYER::PLAYER_PED_ID", "->h")
    local car = if ped ~= nil then call("PED::GET_VEHICLE_PED_IS_USING", "h,b->h", ped, false) else nil
    if car == nil or not vise.native.handle_valid(car) then cross = nil; street.round = nil return false end
    if cross == nil and street.round == nil then
        street.wait -= dt
        if street.wait > 0 then return false end
        street.wait = 0.15
    end
    local x, y, z = vec("ENTITY::GET_ENTITY_COORDS", "h,b->v3", car, true)
    local vx, vy = vec("ENTITY::GET_ENTITY_VELOCITY", "h->v3", car)
    local fx, fy = vec("ENTITY::GET_ENTITY_FORWARD_VECTOR", "h->v3", car)
    if x == nil or vx == nil or fx == nil then return cross ~= nil end
    local v = math.sqrt(vx * vx + vy * vy)
    if street.round ~= nil then return street.roundTick(car, dt, x, y, z, vx, vy, fx, fy, v) end
    if cross == nil then
        local line = streetLine(street.raw)
        if #line < 12 then return false end
        local s, o, wx, wy = onWay(x, y, line)
        local from, to, all = streetTurn(line, s)
        if street.rough and math.abs(o) < 12 and v < 9 and fx * wx + fy * wy < -0.5 and (from == nil or from - s > 12) and (street.now or 0) > (street.noRound or 0) then      -- the route goes the other way from here
            takeWheel(ped); passLoose()
            street.turnRound(car, wx, wy, if fx * wy - fy * wx < -0.35 then -1 else 1, v, x, y)
            return true
        end
        -- Yeet mode takes the wheel back sooner after a knock: further from the line and more askew, the slower the more
        local far, straight = if street.gap ~= nil then 5.5 else 2.5, 0.93
        if street.rough then far, straight = if v < 12 then 7 else math.max(far, 4), if v < 12 then 0.6 else 0.85 end
        if street.rough and v < 6 then straight = 0.4 end
        if math.abs(o) > (if street.rough then 14 else far) or fx * wx + fy * wy < straight or (from ~= nil and from - s < 3) then return false end
        street.level(line, s, x, y, z)
        if math.abs(o) > far then      -- too far beside it to steer straight at it
            local laid, free = street.aside(car, line, s, o, z, v)
            street.log(string.format("gps_tools: street: %.1f m beside the line at %.0f, %.0f: %s", o, x, y, if free then "back to it by ourselves" else "something solid in between, on beside it"))
            line = laid; s, o = onWay(x, y, line)
            from, to, all = streetTurn(line, s)
            if from ~= nil and from - s < 3 then from = nil end
        end
        cross = { line = line, from = from, to = to, all = all, age = 0, stood = 0, look = 0, go = v, turn = 0, rate = 0, head = nil, raw = street.raw, off = 0, now = o, rest = 1, slow = 0, told = -9, others = 99, wide = 0 }
        street.log(string.format("gps_tools: street: we drive, at %.0f, %.0f, %.1f m/s, %.1f m beside the line", x, y, v, o))
        passLoose()
        takeWheel(ped)
    end
    local c = cross
    c.age += dt; c.rest -= dt
    if v > 8 then street.kept = 0 end
    c.z = z
    if c.next ~= nil or c.base ~= nil then street.rebase(c, x, y, v) end
    local s, o = onWay(x, y, c.line)
    local turning = c.from ~= nil and c.from - s < 14 + v * 1.2
    if turning and not c.bend then
        c.bend, c.began, c.least, c.wide = true, c.age, v, 0
        street.log(string.format("gps_tools: turn: %.0f degrees to the %s in %.0f m, at %.0f, %.0f, %.1f m/s", math.abs(c.all), if c.all > 0 then "left" else "right", c.from - s, x, y, v))
    end
    if street.rough and turning and math.abs(c.all) > 150 and (c.to - c.from) < 24 and c.from - s < 2 + math.max(0, v * v - 40) / 14 and v < 25 and c.over == nil and (street.now or 0) > (street.noRound or 0) then
        local ax, ay = wayAt(c.to + 4, 0, c.line)
        local bx, by = wayAt(c.to + 12, 0, c.line)
        local l = math.sqrt((bx - ax) ^ 2 + (by - ay) ^ 2)
        if l > 4 then
            street.turnRound(car, (bx - ax) / l, (by - ay) / l, math.sign(c.all), v, x, y)
            cross = nil
            return true
        end
    end
    if c.bend then
        c.wide = math.max(c.wide, math.abs(o - c.now)); c.least = math.min(c.least, v)
        if s > c.to + 6 then
            street.log(string.format("gps_tools: turn: through it after %.1f s, %.1f m/s now, %.1f at the slowest, at most %.1f m beside the line", c.age - c.began, v, c.least, c.wide))
            c.bend, c.from, turning, c.raced, c.race = false, nil, false, nil, nil
        end
    end
    -- The line as the game has it now, but not in a turn or beside somebody: there we keep to the one we began with
    if not c.bend and c.over == nil and c.raw ~= street.raw and street.age < 1 and math.abs(c.off) < 0.1 and math.abs(c.now) < 1.2 then
        c.raw = street.raw
        local line = streetLine(street.raw)
        if #line >= 6 then
            local s2, o2, wx, wy = onWay(x, y, line)
            -- The route line sometimes jumps to the lane of those who come towards us. While our own lane goes on, we stay in it
            local jumps = street.rough and street.isTwoWay() and o2 - o < -2.6 and o2 > -6.5 and c.from == nil
            if jumps then street.level(line, s2, x, y, z) end
            if jumps and streetRoad(line, s2 + 25, o2) and streetRoad(line, s2 + 45, o2) and streetRoad(line, s2 + 70, o2) then
                local laid = {}
                for i, q in line do
                    local a, b = line[math.max(1, i - 1)], line[math.min(#line, i + 1)]
                    local dx, dy = b[1] - a[1], b[2] - a[2]
                    local l = math.max(0.01, math.sqrt(dx * dx + dy * dy))
                    laid[i] = { q[1] - dy / l * (o2 - o), q[2] + dx / l * (o2 - o), q[3] }
                end
                line = laid
                s2, o2, wx, wy = onWay(x, y, line)
                if c.kept ~= true then c.kept = true; street.log(string.format("gps_tools: street: the line goes to the other side at %.0f, %.0f, we stay on ours", x, y)) end
            end
            if math.abs(o2) < 6.5 and fx * wx + fy * wy > 0.8 then
                street.level(line, s2, x, y, z)
                c.now = c.now + (o2 - o); c.line = line; s, o = s2, o2      -- we stay where we are; when the line lies a lane further, over to that one
                c.from, c.to, c.all = streetTurn(line, s)
                turning = c.from ~= nil and c.from - s < 14 + v * 1.2
            end
        end
    end
    if c.over ~= nil and not c.bend and c.raw ~= street.raw and street.age < 1 then
        c.raw = street.raw
        local line = streetLine(street.raw)
        if #line >= 30 then
            local s2, _, wx, wy = onWay(x, y, line)
            local ax, ay = wayAt(s2 + 25, 0, line)
            local bx, by = wayAt(s2 + 45, 0, line)
            local _, k1 = onWay(ax, ay, c.line)
            local _, k2 = onWay(bx, by, c.line)
            if math.abs(k1 - k2) < 1 and math.abs(k1) < 6 and fx * wx + fy * wy > 0.8 then
                local k = if math.abs(k1) > 1.5 then k1 else 0      -- the game sees us in the other lane and draws it there
                local laid = {}
                for i, q in line do
                    local a, b = line[math.max(1, i - 1)], line[math.min(#line, i + 1)]
                    local dx, dy = b[1] - a[1], b[2] - a[2]
                    local l = math.max(0.01, math.sqrt(dx * dx + dy * dy))
                    laid[i] = { q[1] + dy / l * k, q[2] - dx / l * k, q[3] }
                end
                local s3, o3 = onWay(x, y, laid)
                street.level(laid, s3, x, y, z)
                c.over.free += s3 - s; c.now += o3 - o; c.line = laid; s, o = s3, o3
                c.from, c.to, c.all = streetTurn(laid, s)
            end
        end
    end
    local last = (#c.line - 1) * 2
    if high == nil and wayNew >= 9 and highAge < 1 and v >= 12 and not c.bend and (c.over == nil and math.abs(c.now) < 1.8 or c.over ~= nil and c.over.stay and math.abs(c.now - c.off) < 0.6) and street.rest <= 0 and not (street.isTwoWay() and street.now - (street.heldAt or -99) < 12) then      -- the highway: that has its own way of driving
        street.rest = if street.rough then 1 else 4      -- when the highway does not take it after all (the route turns off again): soon back to us, the game's driver stood still there
        street.log(string.format("gps_tools: street: onto the highway at %.0f, %.0f, %.1f m/s", x, y, v))
        cross = nil
        street.gap = 0.4
        return true
    end
    c.look -= dt
    if c.look <= 0 then
        c.look = 0.1
        local top = if c.over ~= nil then street.STREET_PASS * (if street.rough and (c.over.on or (v > 15 and (street.isTwoWay() or math.abs(c.over.side) > 3))) then 1.25 else 1) else street.STREET_TOP
        local list = streetSee(car, c.line, s)
        c.level = (c.level or 0) - 1
        if c.level <= 0 then c.level = 5; street.level(c.line, s, x, y, z) end      -- also further along the same line
        if street.rough and list ~= nil and (c.over == nil or c.over.stay) and c.nip == nil then      -- an empty road: as fast as it goes, as long as it can slow down for the first one on or beside our way
            local clear = if street.isTwoWay() then 320 else 230
            local first, meets, open = 0, 999,  street.isTwoWay() and c.from == nil      -- a country road: those in the other lane do not slow us
            for _, q in list do if street.besides(c, q) then
                -- in another lane, facing our way: no slower for them at all (the player, 2026-12-28)
            elseif q.s > -3 and q.s < clear and math.abs(q.o) < (if open and q.v < -5 and math.abs(q.o - c.off) > 2.6 then 0 else 7) then clear = q.s; first = q.v end if q.v < -5 and q.s > -3 and q.s < meets and math.abs(q.o) < 7 and (math.abs(q.o - c.off) < 2.6 or q.over * math.sign(q.o - c.off) < -0.8) then meets = q.s end end
            if open then top = math.max(top, math.min(first + 3, 38)) end      -- behind somebody: with them, not slower
            top = math.max(top, math.min(45 * street.PASS_PUSH, math.sqrt(top * top + 2 * street.TURN_BRAKE * 0.8 * math.max(0, clear - 45))))
            c.lim = string.format("cars around: %.0f m, %.0f m/s", clear, first)
            if open and meets < 230 then c.lim = "one who comes" top = math.min(top, math.max(first + 3, math.sqrt(street.STREET_TOP ^ 2 + 2 * street.TURN_BRAKE * 0.8 * math.max(0, meets - 45)))) end      -- one who comes and drifts into our lane: slower. Who stays in its own does not slow us
        end
        if c.over ~= nil and not c.over.stay then c.lim = "overtaking" elseif list == nil or c.nip ~= nil then c.lim = "top" end
        for i = math.max(3, math.floor(s / 2)), #c.line - 2 do
            local bend = street.curve(c.line, i)
            if bend > 0.005 then
                local fit = math.sqrt(street.TURN_GRIP / bend + 2 * street.TURN_BRAKE * math.max(0, (i - 1) * 2 - s - 3))
                if fit < top then top = fit; c.lim = "a bend"; c.limAt = { (i - 1) * 2 - s, 1 / bend } end
            end
        end
        local known = top
        if last < 140 then top = math.min(top, math.sqrt(36 + 2 * street.TURN_BRAKE * math.max(0, last - s - 12))) end      -- the route ends there
        top = math.min(top, math.max(street.STREET_TOP, math.sqrt(2 * street.TURN_BRAKE * math.max(0, last - s - 20))))      -- no faster than it can stop on the road it knows
        if top < known then c.lim = string.format("the road known ends in %.0f m", last - s) end
        local front = nil :: any
        if list == nil then c.others, c.why = 0, "not known"
        else c.others, c.why, front = crossOthers(c, list, s, v, turning) end
        if front ~= nil and front.v < top - 2 and front.s < 30 + v * 2.4 then street.heldAt = street.now end
        for _, q in list or {} do if (q.v < -5 or (q.fast < 1 and (q.nose or 1) < -0.94 and q.s > 0 and q.s < 80 and street.rough)) and q.s > -10 and c.over == nil and q.o - c.off > 2 and q.o - c.off < 6.5 and not turning then street.twoWay(q.o) end end
        if turning then street.turned = true elseif street.turned then street.turned, street.oursAt, street.farAt, street.twoAt = nil, nil, nil, nil end      -- round a corner it is another road: who went our way on the one before says nothing here (a double yellow line taken for one-way, 2026-12-28)
        for _, q in list or {} do
            -- Somebody drives our way there, so that lane is ours and the oncoming ones lie further over
            if q.v > 5 and (q.nose or 1) > 0.7 and math.abs(q.over) < 1 and q.o > 2 and q.o < 12 and q.s > -5 and not turning and street.isTwoWay() and street.twoO < q.o + 1.5 and street.now - street.twoAt > 0.5 then street.twoO = q.o + 3.6 end
            if q.v > 4 and math.abs(q.o - PASS_LANE) < 1.3 and q.s > 0 and not turning then street.oursAt = street.now end
            if q.v > 5 and math.abs(q.o - 2 * PASS_LANE) < 1.5 and math.abs(q.over) < 1.5 and not turning then street.farAt = street.now end      -- two lanes over as well, all the time: looked at only when held up it had never seen anybody, 7 times out of 7 (2026-12-28)
        end      -- somebody goes our way in the lane to the left: it is one of ours
        if list ~= nil then street.raceTick(c, list, s, v, car) end      -- from the next look on
        if list ~= nil and c.over == nil and c.nip == nil and c.sneak == nil then street.dodge(c, list, s, v, x, y) end
        if list ~= nil then street.sneak(c, list, s, o) end
        if list ~= nil and not turning then street.shyAway(c, list, s, v, car, z) end
        if c.around and math.abs(o - c.off) > 0.8 and front ~= nil and front.s - front.long < 9 then c.others = math.min(c.others, 2.2) end      -- first out from behind it, then on
        if list ~= nil and c.dodge == nil and #c.doubts > 0 then
            for _ = 1, 4 do      -- without that one there may be a next one
                if #c.doubts == 0 then break end
                for _, d in c.doubts do
                    street.pass(d[1].car, d[2], v)
                    local i = table.find(list, d[1])
                    if i ~= nil then table.remove(list, i) end
                end
                c.others, c.why, front = crossOthers(c, list, s, v, turning)
            end
        end
        c.behind = if c.why == "behind somebody" and c.others < math.min(top, v + 1) then (c.behind or 0) + 0.1 else math.max(0, (c.behind or 0) - 0.2)
        local limit = math.min(last - 4, if c.from ~= nil then c.from - 8 else 1e9)
        local hole = street.hole(car, c, s, v, list)
        if hole ~= nil then
            limit = math.min(limit, s + hole - 30)
            local fit = math.sqrt(2 * street.TURN_BRAKE * math.max(0, hole - 30))      -- in front of the barriers, too
            if fit < c.others then c.others, c.why = fit, "the bridge is open" end
        end
        if list ~= nil and c.nip ~= nil then
            if street.nipOn(c, list, s, v) then top = math.min(top, 9) end
        elseif list ~= nil and c.over ~= nil and c.over.far then street.farLane(car, c, list, s, v, limit, z, x, y)
        elseif list ~= nil and c.over ~= nil then      -- beside them: on while the lane is free, back in where there is room
            local over = c.over
            local beside, more, danger, ahead = nil :: any, nil :: any, false, false
            local shut = false      -- somebody stands in the lane we are in, further on
            local meet = 99      -- seconds until we meet the first one that comes
            for _, q in list do
                if math.abs(q.o) < 2 then
                    if q.s > 0 and q.s < (if street.rough then math.max(30, over.free - s) else 30) and q.v < v + 6 then ahead = true end      -- also the one we began for, when it is still far off
                    if q.s > -(q.long + (if street.rough then math.max(1.5, 3.6 - math.max(0, v - q.v) * 0.3) else 5)) and q.s < q.long + 5 + math.max(0, v - q.v) * 1.1 then beside = if beside == nil or q.s < beside.s then q else beside
                    elseif q.s > 0 and q.s < 45 and q.v < v - 4 and (more == nil or q.s < more.s) then more = q end
                elseif math.abs(q.o - over.side) < 1.3 + q.wide and q.s > 0 and q.v < -1.5 and q.s / (math.max(v, 8) - q.v) < math.max(1.6, (over.free - s) / math.max(v, street.STREET_PASS * 0.85) + 0.7) then danger = true; meet = math.min(meet, (q.s - q.long - 2.4) / math.max(4, v - q.v)); c.fear = string.format("one at %.0f m, %.0f m/s", q.s, q.v); if street.rough and street.GHOST >= 2 then table.insert(c.doubts, { q, "one comes while we overtake" }) end end
            end
            if street.rough then for _, q in list do if math.abs(q.o - over.side) < 1.1 + q.wide and math.abs(q.o) > 2 and q.s > 0 and q.s < 14 + v * 1.6 and q.v < 2 and q.v > -1.5 then shut = true end end end
            if c.age > (over.looked or 0) then
                over.looked = c.age + 0.3
                local was = over.wall
                over.wall = if math.abs(c.now - over.side) < 1.2 then street.wall(car, c.line, s, over.side, z, math.min(100, 14 + v * 2.4)) else nil
                if over.wall ~= nil then over.lost = 0
                elseif was ~= nil and was > s + 2 and (over.lost or 0) < 2 then over.lost = (over.lost or 0) + 1; over.wall = was - s end      -- not seen this once: it still stands there. Seen and not seen in turn was brake and gas in turn, 11 times in 4 s (2026-12-28)
                if over.wall ~= nil then over.wall += s; if over.lost == 0 then street.log(string.format("gps_tools: street: something solid in %.0f m beside the line while overtaking, at %.0f, %.0f, %.1f m/s, %.1f m beside the line, z %.1f, %s", over.wall - s, x, y, v, over.side, z, tostring(street.sawAt))) end end
            end
            if over.wall ~= nil then      -- back in before it; somebody beside us: slower, in behind them
                shut = true
                local room, last = over.wall - s, beside
                for _, q in list do if math.abs(q.o) < 2 and q.s > 0 and q.s < room and q.v < v and (last == nil or q.s > last.s) then last = q end end
                if beside ~= nil and (street.pastIn(last, v) + 0.6) * v > room - 15 then      -- not past them all before it: at once slower than they are, and if need be it waits in front of it
                    c.others, c.why = math.min(c.others, if beside.v > 5 then beside.v - 4 else 99, math.sqrt(12 * math.max(0, room - 12))), "something solid ahead"
                end
            end
            if danger and beside ~= nil then      -- nowhere to go back in: on, through who comes
                for _, d in c.doubts do if d[2] == "one comes while we overtake" then street.pass(d[1].car, d[2], v); danger = false end end
            end
            if street.rough and c.from ~= nil and not danger and s + 20 > limit and s + 9 > c.from - 8 and math.sign(c.all) == math.sign(over.side) and math.abs(over.side) < 4 then      -- beside them right at the corner, on the inside of it: round it from here
                c.others = math.min(c.others, 9)
                if over.round == nil then over.round = true; street.log(string.format("gps_tools: street: takes the corner on the inside at %.0f, %.0f, %.1f m/s", x, y, v)) end
                over.free = math.max(over.free, (c.to or s) + 12)
            elseif s + 20 > limit then danger = true; meet = math.min(meet, math.max(0, limit - s) / math.max(4, v)); c.fear = string.format("the turn or the end in %.0f m", limit - s) end
            if beside == nil and more ~= nil and not danger then
                local side, free = streetPass(car, c, list, more, s, v, limit, over.side)
                if side ~= nil and free > over.free + 1 then
                    if not street.rough then over.free = free
                    elseif free < (over.stop or 1e9) - 5 then      -- on past the next one: the road beside us was looked at up to where we meant to go back in, no further (2026-12-28: 8 of 11 rails and poles that came up halfway stood behind that)
                        local from = math.max(s, over.free - 6)
                        local at = street.wall(car, c.line, from, over.side, z, math.min(120, free - from))
                        if at == nil then over.free = free
                        else
                            over.stop = from + at
                            street.log(string.format("gps_tools: street: not on past the next one, at %.0f, %.0f, %.1f m/s: something solid in %.0f m", x, y, v, over.stop - s))
                        end
                    end
                end
            end
            -- Held up in the lane we overtake in, and nobody beside us: the other way. That was a quarter of all the time behind somebody (2026-12-28)
            over.held = if street.rough and beside == nil and c.why == "behind somebody" and c.others < math.min(top, v + 1) then (over.held or 0) + 0.1 else math.max(0, (over.held or 0) - 0.1)
            if over.stay and street.rough and c.base == nil and c.next == nil and not over.mind and not danger and not shut and c.age > (over.sought or 0) then
                over.sought = c.age + 0.3
                local slow = nil :: any
                for _, q in list do if q.s > 0 and q.v > -1.5 and math.abs(q.o - over.side) < 1.1 + q.wide and (slow == nil or q.s < slow.s) then slow = q end end
                if slow ~= nil and slow.v < top - 1.5 and slow.s - slow.long < 20 + v * 2.4 and limit - s > 50 and street.fromHere(car, c, list, x, y, v, s, limit, slow) and over.mind and beside ~= nil then over.mind = nil end
            end
            if over.held > 0.5 and v > 5 and not danger and c.age > (over.asked or 0) then
                over.asked = c.age + 0.5
                local slow, home = nil :: any, nil :: any
                for _, q in list do
                    if q.s > 0 and q.v > -1.5 and math.abs(q.o - over.side) < 1.1 + q.wide and math.abs(q.o) >= 1.6 and (slow == nil or q.s < slow.s) then slow = q
                    elseif q.s > 0 and math.abs(q.o) < 1.6 and (home == nil or q.s < home.s) then home = q end
                end
                local better = slow ~= nil and (home == nil or home.v > slow.v + 1.5 or home.s - home.long > slow.s - slow.long + 18)
                if slow ~= nil and not better and home ~= nil then better = streetPass(car, c, list, home, s, v, limit, -math.sign(over.side) * PASS_LANE) ~= nil end
                if slow ~= nil and not better and math.abs(over.side) == PASS_LANE and limit - s > 90 + v * 5 and streetPass(car, c, list, slow, s, v, limit, over.side * 2) ~= nil then
                    street.log(string.format("gps_tools: street: another lane over at %.0f, %.0f, %.1f m/s: held up on the %s by one at %.1f m/s", x, y, v, if over.side > 0 then "left" else "right", slow.v))
                    c.over = { side = over.side * 2, meant = over.side * 2, free = s + 60 + v, age = c.age, far = true, stay = true }
                    c.off = c.over.side; over = c.over
                elseif better then
                    street.log(string.format("gps_tools: street: changes its mind at %.0f, %.0f, %.1f m/s: held up on the %s by one at %.1f m/s, back to try the other way", x, y, v, if over.side > 0 then "left" else "right", slow.v))
                    c.shut = { over.side, c.age + 3 }; over.mind = true
                end
            end
            if beside == nil and danger and not shut and street.rough then      -- just begun, not beside it yet: once out we go through with it, as long as we are back in before we meet
                local first = nil :: any
                for _, q in list do if math.abs(q.o) < 2 and q.s > 0 and q.s < 60 and q.v < v + 6 and (first == nil or q.s < first.s) then first = q end end
                if first ~= nil and street.pastIn(first, v) + 0.6 < meet then danger = false; over.on = true end
            end
            if street.rough and beside == nil and not over.mind and (over.stay or s > over.free - 3 - v * 0.5 or (more == nil and not ahead)) then
                if not danger and not shut and street.stays(c, list, s, v, limit) then
                    if not over.stay then street.log(string.format("gps_tools: street: stays in the %s lane at %.0f, %.0f, %.1f m/s", if over.side > 0 then "left" else "right", x, y, v)) end
                    over.stay, over.free = true, s + 45 + v
                    over.side = math.sign(over.side) * PASS_LANE; over.meant = over.side; c.off = over.side
                    more, ahead = nil, true
                elseif over.stay then over.stay, over.free = nil, s end
            end
            if over.mind and beside == nil then c.off, c.over, c.rest = 0, nil, 0.2
            elseif beside == nil and (danger or shut or s > over.free - 3 - v * 0.5 or (more == nil and not ahead)) then
                street.log(string.format("gps_tools: street: back in at %.0f, %.0f, %.1f m/s, after %.1f s%s", x, y, v, c.age - over.age, if danger then ": " .. tostring(c.fear) elseif over.noStay ~= nil then ", does not stay: " .. over.noStay else ", does not stay: not asked"))
                c.off, c.over, c.rest = 0, nil, (if street.rough then 0.4 else 1)
            elseif beside ~= nil and danger and street.rough and street.pastIn(beside, v) + 0.45 < meet then
                if c.fear ~= nil and over.on == nil then over.on = true; street.log(string.format("gps_tools: street: finishes it at %.0f, %.0f, %.1f m/s, %s: past it is quicker than back", x, y, v, c.fear)) end
                if c.why == "somebody comes towards us" then c.others = 99 end
            elseif beside ~= nil and danger and street.rough and street.slot(list, v) then      -- past one, the next one a bit further on: in between them
                street.log(string.format("gps_tools: street: back in at %.0f, %.0f, %.1f m/s, after %.1f s, in between two: %s", x, y, v, c.age - over.age, tostring(c.fear)))
                c.off, c.over, c.rest = 0, nil, 0.4
            elseif beside ~= nil and danger and street.rough and street.between(list, beside) then      -- beside the gap between two, still too fast for it: slow down to the next one, not back behind both
                c.others, c.why = math.min(c.others, math.max(beside.v - 1, beside.v + (beside.s - beside.long - 8) * 0.35)), "in between two: " .. tostring(c.fear)
            elseif beside ~= nil and danger then 
                -- in behind it, or when they all stand still, on to the next opening: quicker than waiting there
                if beside.v > 3 or c.fear == nil then c.others, c.why = math.min(c.others, math.max(0, beside.v - 5)), "in behind it: " .. tostring(c.fear)
                else c.others = math.min(c.others, 7) end
            end
        elseif list ~= nil and c.sneak == nil and front ~= nil and (not turning or front.v < 1) and c.rest <= 0 and math.abs(c.now) < (if v < 1 then 1.5 else 0.6) then
            local gap = front.s - front.long - 2.4
            if c.still == nil or c.still[1] ~= front.car then c.still = { front.car, 0 } end      -- how long that one stands there. We had to stand ourselves first, 8 times out of 8 (night of 2026-12-28)
            c.still[2] = if math.abs(front.v) < 0.6 then c.still[2] + 0.1 else 0
            c.slow = if front.v < top - (if street.rough then 1.5 else 3) and gap < (if street.rough then 18 + v * 2.4 else 14 + v * 1.8) then c.slow + 0.1 else 0      -- held up, or soon: look for a way past at once
            if c.slow > (if v > 5 then (if street.rough then 0.05 else 0.2) else (if street.rough then 0.25 else 0.5)) and gap > (if street.rough then 4 + math.max(0, v - front.v) * 0.55 else 4.5 + math.max(0, v - front.v) * 0.9) then
                local side, free, why = nil :: number?, 0, "a turn"
                if not turning then side, free, why = streetPass(car, c, list, front, s, v, limit) end
                if street.dev then street.sides(c, side, why, turning) end
                if side ~= nil and street.rough then      -- a rail or a pole beside the road before we are past: not out at all. Halfway it cost 55 km/h each time (2026-12-28)
                    local first = 4 + v * 0.4
                    local far = math.min(120, free - s - first - 6)
                    local at = if far > 6 then street.wall(car, c.line, s + first, side, z, far) else nil
                    street.log(string.format("gps_tools: street: looked for a rail from %.0f to %.0f m at %.1f m beside the line, z %.1f: %s", first + 3, first + far, side, z, if at ~= nil then "in " .. tostring(at + first) .. " m, " .. tostring(street.sawAt) else "nothing"))
                    if at ~= nil then
                        street.log(string.format("gps_tools: street: does not pull out at %.0f, %.0f, %.1f m/s: something solid in %.0f m on the %s", x, y, v, at + first, if side > 0 then "left" else "right"))
                        c.shut = { side, c.age + 0.8 }; side = nil; why = "a rail or a pole there"
                    end
                end
                local round, no = nil :: number?, ""
                if side == nil and front.v < 1 and hole == nil then
                    round, no = street.nip(car, c, list, s, v); why ..= "; " .. no
                    if street.rough and round == nil and c.from ~= nil and c.from - s > 4 and c.from - s < 60 then      -- Yeet mode: any opening, on either side
                        local first = math.sign(c.all)
                        for _, o in { 2.6 * first, 3.1 * first, -2.6 * first, -3.1 * first, -3.6 * first, 4.6 * first } do
                            if round == nil then round = street.nip(car, c, list, s, v, o) end
                        end
                    end
                end
                local by = if turning and side == nil and round == nil and street.rough and front.v < 0.6 and (c.stood > 0.5 or (v < 14 and c.still[2] > 0.55)) and c.dodge == nil then street.around(car, c, list, front, s) else nil
                if by ~= nil then
                    street.log(string.format("gps_tools: street: round somebody who stands in the turn at %.0f, %.0f, %.1f m to the %s", x, y, math.abs(by), if by > 0 then "left" else "right"))
                    c.round = c.age
                    c.off, c.around, c.dodge, c.slow = by, true, c.age + 2 + (front.s + front.long + 6) / 5, 0
                elseif round ~= nil then
                    street.log(string.format("gps_tools: street: past the queue at the corner, on the %s, at %.0f, %.0f: turns off in %.0f m", if round > 0 then "left" else "right", x, y, c.from - s))
                    c.nip = { side = round, age = c.age }; c.off = round; c.slow = 0
                elseif side ~= nil then
                    street.log(string.format("gps_tools: street: overtakes on the %s at %.0f, %.0f: %.0f m behind one at %.1f m/s, we %.1f, back in after %.0f m", if side > 0 then "left" else "right", x, y, gap, front.v, v, free - s) .. (if math.abs(side) == 2 * PASS_LANE then ", two lanes over" elseif math.abs(side) ~= PASS_LANE then string.format(", through an opening %.1f m beside it", math.abs(side)) else "") .. (if (street.bent or 0) > 3 then ", in a bend" else "") .. (if street.cut ~= nil then string.format(", in front of one at %.0f m", street.cut) else ""))
                    c.over = { side = side, free = free, age = c.age, calm = side < 0 and front.v >= 12 and street.isTwoWay(), far = if math.abs(side) == 2 * PASS_LANE then true else nil, stay = if math.abs(side) == 2 * PASS_LANE then true else nil }      -- calm: over the shoulder of a narrow road, not into the rail
                   ; c.off = side; c.slow = 0
                elseif c.age > c.told + 4 then
                    c.told = c.age
                    street.log(string.format("gps_tools: street: stays behind at %.0f, %.0f, %.1f m/s, one at %.1f m/s in %.0f m, %.1f by %.1f m%s: %s", x, y, v, front.v, front.s, front.long * 2, front.wide * 2, if street.isTwoWay() then ", two-way" else "", why) .. (if street.opened ~= nil and c.age - (street.openedAt or -99) < 4 then "  openings:" .. street.opened else ""))
                end
            end
        else c.slow = 0 end
        -- Too close behind something to turn out, or against it: a bit back first, when there is room behind us
        if list ~= nil and c.back == nil and v < 0.7 and (c.backs or 0) < (if street.rough then 30 else 4) and ((c.stood > (if street.rough then 0.4 else 1.5) and not (street.rough and street.GHOST >= 3) and front ~= nil and front.v < 1 and front.s - front.long - 2.4 < 4.8 and (not turning or (c.from ~= nil and c.from - s > 6))) or (c.stood > 0.5 and c.hit)) and math.abs(o) < 2.5 then      -- not on a crossing behind a queue: there it waits
            local room = true
            for _, q in list do if q.s < 0 and q.s > -(q.long + 2.4 + 6) and math.abs(q.o - o) < 1.3 + q.wide then room = false end end
            local clock = street.clock or 0
            if street.rough and street.GHOST >= 2 and (street.nudged or -99) < clock - 6 then      -- backing up only costs seconds: through what we touch, and back only when that did not help (a wall)
                street.nudged, street.through, street.held, c.hit, c.stood = clock, 3, 0, false, 0
                street.log(string.format("gps_tools: Yeet mode: against something at %.0f, %.0f, through it", x, y))
                local _, _, height = vec("ENTITY::GET_ENTITY_COORDS", "h,b->v3", car, true)      -- things on the road too: right here, and in front of the bumper
                for _, on in { 0, 3 } do street.load(car, string.format("here%.0f %d", clock, on), x + fx * on, y + fy * on, height or 0) end
            elseif street.rough and street.rammed(car, ped, x, y) then return true
            elseif room then
                c.back, c.backs, c.hit = if street.rough and street.GHOST >= 2 then 1.4 else 2.8, (c.backs or 0) + 1, false
                street.log(string.format("gps_tools: street: a bit back, at %.0f, %.0f", x, y))
            end
        end
        local foot, who = crossPeople(car, c, s, v, if street.rough then 1.5 elseif turning then 2.7 else 2)
        if foot ~= nil then
            local fit = math.sqrt(2 * street.YIELD * math.max(0, foot - 6.5))
            if who ~= nil and street.doubt(v, fit) then street.pass(who, "somebody on foot", v); fit = 99 end
            if street.rough and foot > 3.6 and c.stood > 0.8 then c.creep = c.age + 1.5 end      -- waited for them: very slowly on
            if (c.creep or 0) > c.age and foot > 3 then fit = math.max(fit, 1.2) end
            if street.rough and foot > 5 then fit = math.max(fit, 4) end      -- slowly on, with the horn: they step aside
            if fit < c.others then c.others, c.why = fit, "somebody on foot" end
        end
        local slow, close = nil :: number?, nil :: any
        if list ~= nil and street.rough and c.over ~= nil and c.over.wall == nil and v > 10 and c.age - c.over.age > 0.8 then
            local over = c.over
            if over.meant == nil then over.meant = over.side end
            local to = over.meant + street.middle(list, over.meant, v)
            if math.abs(to - over.side) > 0.15 then
                if over.mid == nil then over.mid = true; street.log(string.format("gps_tools: street: to the middle of the gap at %.0f, %.0f, %.1f m/s: %.1f m to the %s", x, y, v, math.abs(to - over.meant), if to > over.meant then "left" else "right")) end
                over.side += math.clamp(to - over.side, -0.25, 0.25); c.off = over.side      -- no jerk at the wheel
            end
        end
        if list ~= nil then slow, close = street.tight(c, list, o, v) end
        if slow ~= nil and slow < c.others then
            if (c.over.slim or -9) < c.age - 2 then street.log(string.format("gps_tools: street: close past one at %.0f, %.0f, %.1f m/s: %.1f m beside it, %.1f m/s, in %.0f m, so %.1f", x, y, v, math.abs(close.o - o), close.v, close.s, slow)) end
            c.over.slim = c.age
            c.others, c.why = slow, "close past somebody"
        end
        if c.others < 2 and c.others < top and c.why ~= c.said then
            c.said = c.why
            street.log(string.format("gps_tools: street: gives way: %s, at %.0f, %.0f, %.1f m/s", tostring(c.why), x, y, v))
        elseif c.others > 6 then c.said = nil end
        c.go, c.top = math.min(top, c.others), top
        c.easy = street.rough and front ~= nil and street.easy(front.s - front.long - 2.4, v, front.v)
        if street.dev and c.why == "behind somebody" and c.over == nil and c.others < top - 1.5 and v > 5 and front ~= nil and c.age > c.told + 2 and c.age > (c.quiet or 0) then      -- held up, and nothing said about why it does not go past: only while testing
            c.quiet = c.age + 2
            street.log(string.format("gps_tools: street: quiet behind one at %.0f, %.0f: we %.1f, it %.1f in %.0f m, may go %.1f; beside the line %.1f, rest %.1f, slow %.2f, %s%s%s, turn in %s", x, y, v, front.v, front.s, top, c.now, c.rest, c.slow, if turning then "turning " else "", if c.sneak ~= nil then "sneaks " else "", if c.nip ~= nil then "nips " else "", if c.from ~= nil then string.format("%.0f m", c.from - s) else "-"))
        end
        if street.dev then
            local mind, over = c.mind, c.over
            local fresh = mind ~= nil and c.age - mind.at < 1.2
            local what = if c.others < top then tostring(c.why) elseif c.lim == "a bend" and c.limAt ~= nil then string.format("a bend in %.0f m", math.max(0, c.limAt[1])) elseif c.lim == "top" then "nothing, free road" else tostring(c.lim)
            street.tell({ wide = if fresh then mind.wide else nil, v = v, may = c.go, why = what, now = c.now, off = c.off, base = 0, list = list, line = c.line, s = s, z = z,
                act = if c.back ~= nil then "Backs up" elseif over ~= nil and over.far then (if over.side > 0 then "Two lanes to the left" else "Two lanes to the right") elseif over ~= nil and over.stay then (if over.side > 0 then "Stays in the left lane" else "Stays in the right lane") elseif over ~= nil then (if over.side > 0 then "Overtakes on the left" else "Overtakes on the right")
                    elseif c.nip ~= nil then "Slips past the queue" elseif c.sneak ~= nil then "Between two rows" elseif c.dodge ~= nil then "Moves out of the way" elseif turning then "Takes the turn" elseif c.others < top and c.why == "behind somebody" then "Looks for a way past" elseif c.others < top then "Gives way" else "Goes for it",
                left = if over ~= nil and over.side > 0 then "+here" elseif fresh then mind.left elseif over ~= nil and over.noStay ~= nil then "" else "", right = if over ~= nil and over.side < 0 then "+here" elseif fresh then mind.right else "" })
        end
        if street.dev and c.age > (c.limTold or 0) then      -- what holds the speed down: only while testing
            c.limTold = c.age + 0.5
            local why = if c.others < top then tostring(c.why) elseif c.lim == "a bend" and c.limAt ~= nil then string.format("a bend of %.0f m in %.0f m", c.limAt[2], c.limAt[1]) else tostring(c.lim)
            street.log(string.format("LIMIT %.1f of %.1f: %s", v, c.go, why))
        end
        if STREET_LOG then      -- test runs only
            local say = ""
            if c.why == "somebody crosses" and c.whom ~= nil then local q = c.whom; say = string.format(" <%s %.0f %.1f v%.1f x%.1f f%.1f>", if turning then "turn" else "on", q.s, q.o, q.v, q.over, q.fast) end
            for _, q in list or {} do if q.s > 0 and q.s < 60 and math.abs(q.o - c.now) < 3 then say ..= string.format(" [%.0f %.1f v%.1f l%.1f]", q.s, q.o, q.v, q.long) end end
            street.log(string.format("STREET %.1f slide %.0f go %.1f top %.1f o %.1f now %.1f off %.1f %s%s%s", v, c.slid or 0, c.go, top, o, c.now, c.off, tostring(c.why), if c.back ~= nil then " BACK" else "", say))
        end
    end
    local aside = dt * math.clamp(1.8 + v * 0.2, 0, if c.dodge ~= nil and not c.around and v > 20 then 5 elseif c.over ~= nil and c.over.calm then 2 else 3.2)      -- out of the way of one who comes: quicker
    c.now += math.clamp(c.off - c.now, -aside, aside)
    c.stood = if v < 0.7 then c.stood + dt else 0
    local hit = call("ENTITY::HAS_ENTITY_COLLIDED_WITH_ANYTHING", "h->b", car) == true
    if hit and v < 3 then c.hit = true elseif v > 5 then c.hit = false; c.backs = 0 end
    if c.back ~= nil then
        c.back -= dt; c.stood = 0; c.now = o; c.head = nil; c.turn = 0
        if c.back <= 0 then c.back = nil; c.slow = 1; c.look = 0
        elseif not pad("INPUT_VEH_MOVE_LR", 0) or not pad("INPUT_VEH_CAR_BRAKE", if v < 2.5 then 0.6 else 0) then c.back = nil end
        return true
    end
    -- Far from where it should be, and fast: never let go of the wheel then. The game's driver needs a second to begin, and twice it rolled on into something at 70 km/h (2026-12-27).
    -- From where it is now back to the line, and slower until it is there
    if math.abs(o - c.now) > 5 and v > 5 and math.abs(o) < 16 and (c.losts or 0) < 4 then
        c.losts, c.lost = (c.losts or 0) + 1, c.age
        street.log(string.format("gps_tools: street: %.1f m off its line at %.0f, %.0f, %.1f m/s: slower, and back to it", o - c.now, x, y, v))
        c.now, c.off, c.over, c.nip, c.dodge, c.around, c.race = o, 0, nil, nil, nil, nil, nil
    end
    if c.lost ~= nil then
        if math.abs(o) > 1.5 and c.age - c.lost < 5 then c.go = math.min(c.go, 8) elseif c.age - c.lost > 5 then c.lost, c.losts = nil, 0 end
    end
    if math.abs(o - c.now) > 5 or c.stood > (if c.why == "the bridge is open" or street.open ~= nil then 180 elseif c.why == "behind somebody" then 25 else 9) or (c.hit and c.stood > 4) or (s > last - 5 and street.age < 1) or street.age > 3 then
        crossEnd(ped, if c.hit then "a touch" elseif math.abs(o - c.now) > 5 then "off the line" elseif c.stood > 5 then "stands still" else "the line ends", v, if s > last - 5 then 0.5 else 4)
        return true
    end
    -- The wheel: towards a point a bit further on, corrected by how the car really turns
    local head = math.atan2(fy, fx)
    if c.head ~= nil and dt > 0.0005 then c.rate = c.rate * 0.7 + 0.3 * math.rad(degrees(math.deg(head - c.head))) / dt end
    c.head = head
    local far = math.clamp(2.5 + v * (if turning then 0.4 else 0.6), 4, 30)
    local ax, ay = wayAt(s + far, c.now, c.line)
    local dx, dy = ax - x, ay - y
    local off = math.rad(degrees(math.deg(math.atan2(dy, dx) - head)))
    local bend = 2 * math.sin(off) / math.max(far * 0.7, math.sqrt(dx * dx + dy * dy))
    local turn = math.deg(math.atan(TURN_CAR * bend)) / TURN_LOCK * (1 + v / 40) + (if v > 3 then (v * bend - c.rate) * TURN_WHEEL else 0)
    -- The tail steps out: steer against it, and less throttle until it is back in line
    local slide = if v > 4 then degrees(math.deg(head - math.atan2(vy, vx))) else 0
    c.slid = math.abs(slide)
    if c.slid > 3 then turn -= (slide - 3 * math.sign(slide)) / TURN_LOCK * 1.1 end
    local fast = if turning then 0 else math.clamp((v - 18) / 6, 0, 1)
    if fast > 0 then turn += (street.fastSteer(c, dt, x, y, vx, vy, math.deg(head), v, s, o, slide) - turn) * fast else c.more, c.at = 0, nil end
    c.turn += math.clamp(math.clamp(turn, -1, 1) - c.turn, -5 * dt, 5 * dt)
    local over = v - c.go
    -- No horn while it waits: in a car with nitrous that is the same button, and it went off at a standstill (the screen turns blue, no faster for it)
    if not pad("INPUT_VEH_MOVE_LR", -c.turn) then street.never = true; crossEnd(ped, "no controls", v) return true end
    if vx * fx + vy * fy < -0.4 then      -- rolling backwards, after a bit back say: the brake would only make that faster
        if c.go < 0.5 then pad("INPUT_VEH_HANDBRAKE", 1) else pad("INPUT_VEH_CAR_ACCELERATE", 0.7) end
    elseif c.go < 0.5 and v < 1.5 then pad("INPUT_VEH_HANDBRAKE", 1)      -- the brake would drive it backwards
    else
        local free = c.go == c.top      -- the road itself sets the speed: a bend, or those around us
        local bend = street.rough and free and string.sub(c.lim or "", 1, 4) ~= "cars"      -- for a bend: sooner on, and harder. It went in 5 km/h too fast (2026-12-28)
        local others = c.why == "behind somebody" or c.why == "close past somebody"
        local easy = if free then not bend elseif c.why == "behind somebody" then c.easy == true else false
        local foot, rest = street.foot(c, over, if bend then 0.5 else 0.8, math.clamp(over / (if bend then 2.2 else 3.5), 0.1, 1), dt, if not street.rough or (not free and not others) or (v < 8 and not easy) then nil else easy)
        if foot ~= nil then pad("INPUT_VEH_CAR_BRAKE", foot) else pad("INPUT_VEH_CAR_ACCELERATE", if rest then 0 else math.clamp(0.25 - over * 0.35, 0, math.max(0.1, math.min(if v < 4 then 1 else street.most(c, v), 1 - math.clamp((c.slid - 4) / 8, 0, 0.9))))) end
    end
    return true
end
-- Auto drive has ended while we were driving: along the line to a standstill, not straight on where the road bends
function street.rollOut(car: any, dt: number): boolean
    local r = street.roll
    local x, y = vec("ENTITY::GET_ENTITY_COORDS", "h,b->v3", car, true)
    local fx, fy = vec("ENTITY::GET_ENTITY_FORWARD_VECTOR", "h->v3", car)
    local v = call("ENTITY::GET_ENTITY_SPEED", "h->f32", car) or 0
    if x == nil or fx == nil or v < 1.2 then return false end
    local last, s, best = (#r.line - 2) * 2, 0, 1e9
    for at = 0, last, 2 do
        local px, py = wayAt(at, r.now, r.line)
        local d = (px - x) ^ 2 + (py - y) ^ 2
        if d < best then s, best = at, d end
    end
    local far = math.clamp(3 + v * 0.45, 4, 12)
    local ax, ay = wayAt(math.min(s + far, last), r.now, r.line)
    if s + far > last then                  -- past its end: on in the same direction
        local bx, by = wayAt(math.max(0, last - 4), r.now, r.line)
        local n = math.max(0.1, math.sqrt((ax - bx) ^ 2 + (ay - by) ^ 2))
        ax += (ax - bx) / n * (s + far - last); ay += (ay - by) / n * (s + far - last)
    end
    local off = math.rad(degrees(math.deg(math.atan2(ay - y, ax - x) - math.atan2(fy, fx))))
    local bend = 2 * math.sin(off) / math.max(far * 0.7, math.sqrt((ax - x) ^ 2 + (ay - y) ^ 2))
    local turn = math.deg(math.atan(TURN_CAR * bend)) / TURN_LOCK * (1 + v / 40)
    r.turn += math.clamp(math.clamp(turn, -1, 1) - r.turn, -5 * dt, 5 * dt)
    return pad("INPUT_VEH_MOVE_LR", -r.turn) and pad("INPUT_VEH_CAR_BRAKE", 0.9)
end
street.lineOf, street.ends, street.ground = streetLine, crossEnd, groundAt      -- for the jump of Yeet mode
end
local function passTick(dt: number): boolean
    passWait -= dt; passRest -= dt; passSaid -= dt
    if pass ~= nil then pass.age += dt end
    if passBack ~= nil then                 -- asked to take over again a moment after our order has gone
        passBack -= dt
        if passBack <= 0 then passBack = nil; call("PLAYER::_SET_PLAYER_BEHAVIOUR_OVERRIDE_CAMERA", "->") end
        return true
    end
    if pass == nil and passRest <= 0 and cross == nil and highTick(dt) then street.gap = nil return true end
    if pass == nil and (cross ~= nil or street.round ~= nil or passRest <= 0) and crossTick(dt) then if cross ~= nil then street.gap = nil end return true end
    if street.gap ~= nil and pass == nil then      -- from the highway into the city or the other way: the other one takes it at once, and if not, the game's driver
        street.gap -= dt
        if street.gap > 0 then return true end
        street.gap = nil; passBack = 0.15
        return true
    end
    if passWait > 0 then return pass ~= nil end
    passWait = if pass ~= nil then 0.05 else 0.3
    local ped = call("PLAYER::PLAYER_PED_ID", "->h")
    local car = if ped ~= nil then call("PED::GET_VEHICLE_PED_IS_USING", "h,b->h", ped, false) else nil
    if car == nil or not vise.native.handle_valid(car) then return pass ~= nil end
    local speed = call("ENTITY::GET_ENTITY_SPEED", "h->f32", car) or 0
    if pass ~= nil then
        local px, py = vec("ENTITY::GET_ENTITY_COORDS", "h,b->v3", car, true)
        local p = pass
        if px == nil then px, py = p.x, p.y end
        local ahead, left = (px - p.x) * p.fx + (py - p.y) * p.fy, (py - p.y) * p.fx - (px - p.x) * p.fy
        if p.step == 5 then                 -- through a crossing the game's driver creeps over
            local near = carsAround(car)
            local stop = near == nil or carsCross(near, 6 + speed * 1.5) or peopleAhead(car, 6 + speed * 1.5)
            if stop or ahead > p.free or p.age > 8 then
                street.log(string.format("gps_tools: through the crossing: %s, %.0f m on, %.1f m/s", if stop then "somebody comes" else "done", ahead, speed))
                passEnd(ped)
                call("PLAYER::_CLEAR_PLAYER_BEHAVIOUR_OVERRIDE_CAMERA", "->")
                passBack = 0.15
            end
            return true
        end
        if p.step == 0 then                 -- a bit back first, to have room to turn out
            if p.age < 1.2 then call("VEHICLE::SET_VEHICLE_FORWARD_SPEED", "h,f32,b->", car, -3, false) return true end
            call("VEHICLE::SET_VEHICLE_FORWARD_SPEED", "h,f32,b->", car, 0, false)
            p.step, p.age, p.x, p.y, p.free = 1, 0, px, py, p.free + 2
            passOut(ped, car, true, 0)
            return true
        end
        if p.corner and p.step ~= 3 and ahead > p.free - 3 then      -- up to the corner, in the lane on that side: the game takes the turn from there
            street.log(string.format("gps_tools: overtaking: done, at the corner, %.1f m/s", speed))
            passEnd(ped)
            call("PLAYER::_CLEAR_PLAYER_BEHAVIOUR_OVERRIDE_CAMERA", "->")
            passBack = 0.15
            return true
        end
        p.stood = if speed < 1 and p.age > 2.5 and p.aim ~= 0 then (p.stood or 0) + 0.05 else 0
        local done, failed = false, p.stood > 1.2 or p.age > 25 or (p.step ~= 2 and p.age > p.turned + 9) or (p.step == 1 and p.age > 2.5 and ahead < 1)
        local ox, oy = vec("ENTITY::GET_ENTITY_FORWARD_VECTOR", "h->v3", car)
        local out = if ox ~= nil then speed * (oy * p.fx - ox * p.fy) * (if p.side > 0 then 1 else -1) else 0      -- how fast it still goes to that side
        if p.step == 1 and (ahead > 25 + speed * 1.5 or math.abs(left) > 3.5 - out * 0.25) then
            p.step, p.look = 2, 0
            p.aim = ahead + math.max(45, speed * 2.5)
            local x, y, z = passAt(p, p.aim, p.side)
            passGo(ped, car, x, y, z, p.speed, PASS_ROAD)
        elseif p.step == 2 and p.age > p.look then      -- beside them: on past the next one too while the lane is free, back in where there is room
            p.look = p.age + 0.2
            local clear, beside, more = passRoom > 45, false, nil :: number?
            for _, c in carsAround(car) or {} do
                if math.abs(c.left) < 2.3 then
                    if c.ahead > 0 and math.min(c.ahead, c.ahead + (c.speed - speed) * 3) < 25 then clear = false end
                elseif math.abs(c.left + p.side) < 2 and c.ahead > -20 and c.ahead < 45 then
                    local long = halfLength(c.car) + 2.4                  -- when the bumpers meet
                    if c.ahead >= long + 2 and c.ahead < 40 and c.speed < p.speed - 8 and (more == nil or c.ahead > more) then more = c.ahead end
                    if c.ahead > -long - 5 and c.ahead < long + 3 + math.max(0, speed - c.speed) then beside = true end      -- and a second to slow down behind it
                end
            end
            if p.corner then beside, clear, more = true, true, nil end      -- it does not go back in
            if clear and more ~= nil then
                p.free = math.max(p.free, ahead + more + PASS_ROOM)
            elseif not beside and (ahead > p.free - 3 or not clear) then
                p.step, p.turned = 3, p.age
                local x, y, z = passAt(p, ahead + math.max(48, speed * 3), p.side * (if speed < 12 then -2 else -1.5))
                passGo(ped, car, x, y, z, p.speed, PASS_ROAD)
            end
            if p.step == 2 and beside and not clear and ahead > 6 then      -- somebody comes and there is one beside us: brake, and in behind it
                local x, y, z = passAt(p, ahead + 30, p.side)
                passGo(ped, car, x, y, z, 3, PASS_ROAD)
                p.aim = 0
            elseif p.step == 2 and ahead + 25 > p.aim then      -- on, before it reaches the point it drives to
                p.aim = ahead + math.max(45, speed * 2.5)
                local x, y, z = passAt(p, p.aim, p.side)
                passGo(ped, car, x, y, z, p.speed, PASS_ROAD)
            end
        elseif p.step == 3 then done = left / p.side < 0.3 or p.age > p.turned + 5 end
        if done or failed then
            street.log(string.format("gps_tools: overtaking: %s, %.0f m on, %.1f m/s", if done then "done" else "given up", ahead, speed))
            passEnd(ped)
            if failed then passRest = 4 end
            call("PLAYER::_CLEAR_PLAYER_BEHAVIOUR_OVERRIDE_CAMERA", "->")
            passBack = 0.15
        end
        return true
    end
    if speed > 25 * street.PASS_PUSH then passSlow = 0 return false end
    if speed > 5 then passWait = 0.15 end
    local near = carsAround(car)
    local px, py, pz = vec("ENTITY::GET_ENTITY_COORDS", "h,b->v3", car, true)
    local fx, fy = vec("ENTITY::GET_ENTITY_FORWARD_VECTOR", "h->v3", car)
    if near == nil or px == nil or fx == nil then return false end
    local l = math.sqrt(fx * fx + fy * fy)
    local front = nil :: any
    for _, c in near do
        if c.ahead > 2 and c.ahead < math.clamp(14 + speed * 2.5, 18, 75) and math.abs(c.left) < 1.8 and c.way > 0.5 and c.speed < PASS_MOVING and (front == nil or c.ahead < front.ahead) then front = c end
    end
    if front == nil or front.speed > 5 then passLoose() end
    passCrawl = if front == nil and speed > 0.5 and speed < 3.5 then passCrawl + passWait else 0
    if passCrawl > 1.4 and passRoom <= 25 then passStays(string.format("creeping, the route turns after %d m", passRoom)) end
    local open = passCrawl > 1.4 and passRoom > 25 and not carsCross(near, 20) and not peopleAhead(car, 20)
    if open then                            -- the car may stand askew: road in front of its nose, as wide as the car
        local from = { x = px, y = py, z = pz, fx = fx / l, fy = fy / l }
        for d = 5, math.min(THROUGH, passRoom - 8) + 10, 5 do
            for _, left in { -1, 1 } do
                local x, y, z = passAt(from, d, left)
                if open and call("PATH::IS_POINT_ON_ROAD", "v3->b", x, y, z) ~= true then open = false; passStays(string.format("creeping, no road straight ahead after %d m", d)) end
            end
        end
    end
    if open then
        -- Where the route comes past the same place twice the game's driver loses its way and creeps on at 2 m/s
        passCrawl = 0
        pass = { step = 5, age = 0, x = px, y = py, z = pz, fx = fx / l, fy = fy / l, free = math.min(THROUGH, passRoom - 8), side = 0, turned = 0, look = 0, aim = 0, speed = 14 }
        street.log(string.format("gps_tools: creeping at %.0f, %.0f: straight on for %.0f m", px, py, pass.free))
        local x, y, z = passAt(pass, pass.free + 45, 0)
        passGo(ped, car, x, y, z, 14, PASS_ROAD)
        return true
    end
    if front == nil then passSlow = 0 return if speed < 0.5 then passStays(string.format("nobody in front, %d cars around", #near)) else false end
    -- Room to the car in front at every stop, to be able to turn out
    local long = halfLength(front.car)
    local gap = front.ahead - long - halfLength(car)      -- between the bumpers
    passPace(gap, front.speed, speed)
    local rolls = math.max(0, front.speed) ^ 2 / 12      -- how far it still goes when it brakes now
    if front.speed < 5 and speed > 0.3 and gap + rolls < PASS_SPACE + 1 + speed * speed / (8 * street.PASS_PUSH) then
        call("VEHICLE::BRING_VEHICLE_TO_HALT", "h,f32,i32,b,b->", car, math.max(1, gap + rolls - PASS_SPACE), 1, false, false)
        passHeld = car
    elseif passHeld ~= nil and gap < PASS_SPACE + 3 and front.speed < 5 then      -- the brake lasts a second: again, or it creeps up to the bumper; and when that one drives off, let it get away first
        call("VEHICLE::BRING_VEHICLE_TO_HALT", "h,f32,i32,b,b->", car, 1, 1, false, false)
    elseif gap > PASS_SPACE + 3 and speed < 1 then passLoose() end
    if passRest > 0 then passSlow = 0 return false end
    passSlow += passWait
    if passSlow < (if speed > 5 then 0.25 else 0.6) then return false end
    local top = math.min(math.clamp(front.speed + 14, PASS_SPEED, 30) * street.PASS_PUSH, math.max(12, math.sqrt(math.max(0, passRoom - 10) * 10)))      -- and able to brake for the turn
    local fast = if speed < 5 then top - 9 else math.max(top - 5, speed)      -- on average, with pulling away
    local tight, room = gap < 6 and speed < 5, true
    for _, c in near do if c.ahead < 0 and c.ahead > -10 and math.abs(c.left) < 2.5 then room = false end end
    if speed >= 5 and gap < 5 + math.max(0, speed - front.speed) then return false end      -- no room to turn out at this speed
    if tight and speed >= 2 then return false end      -- first to a standstill, then a bit back
    if tight and not room and gap < 4.5 then return passStays(string.format("%.0f m behind a car and one behind us", gap)) end      -- it would only bump into it
    local free = nil :: number?
    for d = front.ahead + long - 2.4 + PASS_ROOM, PASS_FAR, 3 do      -- the first gap to go back in, where they all are by then
        local ok, time = true, d / fast
        for _, c in near do
            if math.abs(c.left) < 2 and c.ahead > 2 and math.abs(c.ahead + c.speed * time - d) < 10 then ok = false end
        end
        if ok and d > front.ahead + front.speed * time + PASS_ROOM - 4 then free = d break end
    end
    local corner = (free == nil or free + 16 > passRoom) and passTurn ~= 0 and passRoom >= 6 and passRoom < 60 and front.speed < 1.5
    if corner then free = passRoom end
    if free == nil then return passStays("no gap to go back in") end
    if not corner and free + 16 > passRoom then return passStays(string.format("back in after %.0f m, but the route turns after %d m", free, passRoom)) end
    local why = ""
    local p = { step = 1, age = 0, x = px, y = py, z = pz, fx = fx / l, fy = fy / l, free = free, side = 0, turned = 0, look = 0, aim = 0, speed = if corner then 9 else top, corner = corner }
    -- The other side too, when the turn comes after the first car of the queue: past them all and round in front of it
    local sides = { passTurn * PASS_LANE }
    if corner then
        local head = front.ahead + long
        for _, c in near do if math.abs(c.left) < 2 and c.ahead > head and c.ahead < passRoom + 5 and c.speed < 1.5 then head = c.ahead + 2.4 end end
        if passRoom > head + 4 then table.insert(sides, -passTurn * PASS_LANE) end
    end
    for _, side in ipairs(if corner then sides else { -PASS_LANE, PASS_LANE }) do      -- a free lane of our own on the right comes before the oncoming one
        local time = (free + 10) / fast + 1 / street.PASS_PUSH
        local ok = side < 0 or free + 15 * time < PASS_SEEN      -- one could come that we do not see yet
        if not ok then why ..= " too far to see;" end
        for d = 6, if ok then (if corner then free - 2 else free + 12) else 0, 6 do
            local x, y, z = passAt(p, d, side)
            local there = d > free or call("PATH::IS_POINT_ON_ROAD", "v3->b", x, y, z) == true
            if there and d <= free and side < 0 then      -- a whole lane, not a strip beside the road
                x, y, z = passAt(p, d, side - 1.2)
                there = call("PATH::IS_POINT_ON_ROAD", "v3->b", x, y, z) == true
            end
            if not there and side > 0 then there = islandFlat(p, d, side) end
            if not there then ok = false why ..= string.format(" no lane after %d m;", d) break end
            x, y, z = passAt(p, d, 0)
            if call("PATH::IS_POINT_ON_ROAD", "v3->b", x, y, z) ~= true then ok = false why ..= string.format(" no road after %d m;", d) break end
        end
        if ok then
            for _, c in near do             -- where it is now up to where it will be when we are past
                local there = c.ahead + c.speed * time
                -- the traffic that crosses, red light or not: where it is when we get there
                if math.abs(c.way) < 0.7 and math.abs(c.across) > 1 and c.ahead > 3 and c.ahead < free + 25 then
                    local when = c.ahead / fast
                    local from, to = c.left + c.across * (when - 0.7), c.left + c.across * (when + 0.7)
                    if math.min(from, to) < math.max(0, side) + 2.5 and math.max(from, to) > math.min(0, side) - 2.5 then ok = false why ..= string.format(" one crosses at %.0f m;", c.ahead) break end
                end
                if math.abs(c.left - side) < 2.3 and math.max(c.ahead, there) > -7 and math.min(c.ahead, there) < free + 6 then ok = false why ..= string.format(" a car at %.0f m, %.0f m/s;", c.ahead, c.speed) break end
            end
        end
        if ok then
            local at = wayBlocked(p, car, side, free)
            if at ~= nil then ok = false why ..= string.format(" something stands there after %.0f m;", at) end
        end
        if ok then
            passLoose()
            p.side, pass, passSlow = side, p, 0
            street.log(string.format("gps_tools: overtaking on the %s at %.0f, %.0f: %.0f m behind it at %.0f m/s, back in after %.0f m", if side > 0 then "left" else "right", px, py, gap, speed, free))
            if tight and room and speed < 2 then p.step = 0 else passOut(ped, car, tight, speed) end
            return true
        end
    end
    return passStays(why)
end
-- The game's driver only begins once the car rolls. When we gave it the wheel back standing still, on a crossing, it never did, and after a while the game ended the drive.
-- So with nobody in the way: asked to take over once more, and a little push.
local driveStill = 0
local function driveNudge(dt: number)
    local ped = call("PLAYER::PLAYER_PED_ID", "->h")
    local car = if ped ~= nil then call("PED::GET_VEHICLE_PED_IS_USING", "h,b->h", ped, false) else nil
    if car == nil or not vise.native.handle_valid(car) or passBack ~= nil or (call("ENTITY::GET_ENTITY_SPEED", "h->f32", car) or 0) > 0.7 then driveStill = 0 return end
    driveStill += dt
    if driveStill < 3 then return end
    driveStill = 0
    local near = carsAround(car)
    if near == nil or carsCross(near, 12) or peopleAhead(car, 12) then return end
    for _, c in near do if c.ahead > 0 and c.ahead < 12 and math.abs(c.left) < 2.8 then return end end
    street.log("gps_tools: the game's driver waits with nobody in front: a little push")
    call("PLAYER::_CLEAR_PLAYER_BEHAVIOUR_OVERRIDE_CAMERA", "->")
    passBack = 0.15
    call("VEHICLE::SET_VEHICLE_FORWARD_SPEED", "h,f32,b->", car, 4, false)
    if not driveBegun then street.rolls = 3 end
end
-- Our own driver can begin at a standstill, the game's cannot: with the route beside us we drive off at once. Only a car, a truck or a bike with the player at the wheel.
function street.begin(dt: number): boolean
    local ped = call("PLAYER::PLAYER_PED_ID", "->h")
    local car = if ped ~= nil then call("PED::GET_VEHICLE_PED_IS_USING", "h,b->h", ped, false) else nil
    if car == nil or not vise.native.handle_valid(car) then return false end
    if street.car ~= car then      -- a look once for every car
        street.car, street.ours = car, call("VEHICLE::GET_PED_IN_VEHICLE_SEAT", "h,i32,b->h", car, -1, false) == ped
        local model = call("ENTITY::GET_ENTITY_MODEL", "h->u64", car)
        for _, kind in { "BOAT", "HELI", "PLANE", "TRAIN" } do if model == nil or call("VEHICLE::IS_THIS_MODEL_A_" .. kind, "u64->b", model) == true then street.ours = false end end
    end
    return street.ours and (highTick(dt) or crossTick(dt)) and (high ~= nil or cross ~= nil or street.round ~= nil)
end
-- After the little push: gently on the gas until somebody takes the wheel, so it does not stop again after a few metres
function street.rollOn(dt: number)
    if (street.rolls or 0) <= 0 then return end
    street.rolls -= dt
    local ped = call("PLAYER::PLAYER_PED_ID", "->h")
    local car = if ped ~= nil then call("PED::GET_VEHICLE_PED_IS_USING", "h,b->h", ped, false) else nil
    if car == nil or not vise.native.handle_valid(car) or anyDown(BRAKES) ~= nil then street.rolls = 0 return end
    local speed = call("ENTITY::GET_ENTITY_SPEED", "h->f32", car) or 0
    local near = carsAround(car)
    if near == nil or speed < 0.7 and street.rolls < 2.5 or carsCross(near, 12) or peopleAhead(car, 12) then street.rolls = 0 return end      -- somebody there, or it stands against something
    for _, c in near do if c.ahead > 0 and c.ahead < 12 and math.abs(c.left) < 2.8 then street.rolls = 0 return end end
    if speed < 5 then street.gas(0.5) end
end
-- While auto drive is on nothing breaks the car, and the moment it is over everything is as it was. A car that was unbreakable already (another mod) is left alone.
function street.armour()
    local car = nil
    if driving and driveBegun or haltCar ~= nil then
        local ped = call("PLAYER::PLAYER_PED_ID", "->h")
        car = if ped ~= nil and inCar() then call("PED::GET_VEHICLE_PED_IS_USING", "h,b->h", ped, false) else nil
        if car ~= nil and not vise.native.handle_valid(car) then car = nil end
    end
    if street.rough then street.TURN_GRIP = if street.heavy then 8 else 12.5 end
    if car == street.hard then return end
    street.soften()
    street.heavy = car ~= nil and sizeOf(car) > 3.2      -- a truck: slower through the turns and not across the corner. At the speed of a car it ran up to 5 m wide, 6 hard hits in 29 km (2026-12-28)
    if car == nil then return end
    street.hard = car
    local me = call("PLAYER::PLAYER_PED_ID", "->h")      -- the driver as well: a hard hit took nearly all the health
    if me ~= nil and call("ENTITY::GET_ENTITY_CAN_BE_DAMAGED", "h->b", me) == true then
        street.safe = me
        call("ENTITY::SET_ENTITY_INVINCIBLE", "h,b,b->", me, true, false)
    end
    if call("ENTITY::GET_ENTITY_CAN_BE_DAMAGED", "h->b", car) ~= true then return end
    street.tyres = call("VEHICLE::GET_VEHICLE_TYRES_CAN_BURST", "h->b", car) == true
    street.hardened = car
    call("ENTITY::SET_ENTITY_INVINCIBLE", "h,b,b->", car, true, false)
    call("VEHICLE::SET_VEHICLE_CAN_BE_VISIBLY_DAMAGED", "h,b->", car, false)
    if street.tyres then call("VEHICLE::SET_VEHICLE_TYRES_CAN_BURST", "h,b->", car, false) end
end
function street.soften()
    local car = street.hardened
    street.hard, street.hardened = nil, nil
    local me = street.safe
    street.safe = nil
    if me ~= nil and vise.native.handle_valid(me) then call("ENTITY::SET_ENTITY_INVINCIBLE", "h,b,b->", me, false, false) end
    if car == nil or not vise.native.handle_valid(car) then return end
    call("ENTITY::SET_ENTITY_INVINCIBLE", "h,b,b->", car, false, false)
    call("VEHICLE::SET_VEHICLE_CAN_BE_VISIBLY_DAMAGED", "h,b->", car, true)
    if street.tyres then call("VEHICLE::SET_VEHICLE_TYRES_CAN_BURST", "h,b->", car, true) end
end
-- Dev mode, outside missions ("gps_tools:law", every second): no wanted level while testing. Only stars that are there are taken away, so there is nothing to put back
-- The cars of earlier random drives: only those we made ourselves, and never with somebody at the wheel
function street.hex(h: string): string return (string.gsub(h, ".", function(c) return string.format("%02x", string.byte(c)) end)) end
function street.sweep(dt: number)
    if not street.ownAsked then street.ownAsked = true; vise.events.emit("gps_tools:own?", "") end      -- the car from before the script was loaded again
    if street.junk == nil then return end
    for h, age in street.junk do
        if not vise.native.handle_valid(h) or call("ENTITY::DOES_ENTITY_EXIST", "h->b", h) ~= true then street.junk[h] = nil; vise.log("gps_tools: the car of the last drive is gone") continue end
        street.junk[h] = age + dt
        if age > 4 then
            street.junk[h] = nil; vise.log("gps_tools: the game keeps the car of the last drive: out of sight and left to the game")
            call("ENTITY::SET_ENTITY_VISIBLE", "h,b->", h, false)
            call("ENTITY::SET_ENTITY_COLLISION", "h,b,b,b->", h, false, false, false)
            local x, y = vec("ENTITY::GET_ENTITY_COORDS", "h,b->v3", h, true)
            call("ENTITY::FREEZE_ENTITY_POSITION", "h,b->", h, true)
            if x ~= nil then call("ENTITY::SET_ENTITY_COORDS", "h,v3,b,b,b,b,f32->", h, x, y, -150, false, false, false, false, 0) end
            local b = buffer.create(16) buffer.writestring(b, 0, h) call("ENTITY::SET_VEHICLE_AS_NO_LONGER_NEEDED", "buf->", b)
        elseif h ~= street.ownCar and math.floor(age * 2) ~= math.floor((age + dt) * 2) and call("VEHICLE::IS_VEHICLE_SEAT_FREE", "h,i32,b->b", h, -1, false) == true then
            call("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", "h,b,b->", h, true, true)
            local b = buffer.create(16) buffer.writestring(b, 0, h) call("VEHICLE::DELETE_VEHICLE", "buf->", b)
            if vise.native.handle_valid(h) and call("ENTITY::DOES_ENTITY_EXIST", "h->b", h) == true then
                buffer.writestring(b, 0, h) call("ENTITY::DELETE_ENTITY", "buf->", b)
                if vise.native.handle_valid(h) then call("ENTITY::_DELETE_ENTITY_DEFERRED", "h->", h) end
            end
        end
    end
end
street.ownListener = vise.events.on("gps_tools:own!", function(p: any)
    local hex, model = string.match(plain(p), "^(%x+)|(.+)$")
    if hex == nil or street.ownCar ~= nil then return end
    local h = string.gsub(hex, "%x%x", function(c) return string.char(tonumber(c, 16) :: number) end)
    street.ownWait = { h, model }
end)
street.lawListener = vise.events.on("gps_tools:law", function() street.lawAt = street.now or 0 end)
-- Random drives, Dev mode only: nobody after us. A car made for them counted as stolen, with a tracker, and that brought the police (2026-12-28). All of it back when the drives stop
function street.peace(on: boolean)
    if on == (street.peaceful == true) then return end
    local ped = call("PLAYER::PLAYER_PED_ID", "->h")
    if ped == nil then return end
    street.peaceful = on
    call("PLAYER::SET_MAX_WANTED_LEVEL", "i32->", if on then 0 else 6)
    call("PLAYER::SET_POLICE_IGNORE_PLAYER", "h,b->", ped, on)
    call("PLAYER::SET_EVERYONE_IGNORE_PLAYER", "h,b->", ped, on)
    vise.log("gps_tools: random drives: " .. (if on then "nobody comes after you" else "police and people as always"))
end
function street.clean(car: any)      -- not stolen, not looked for
    call("VEHICLE::SET_VEHICLE_IS_STOLEN", "h,b->", car, false)
    call("VEHICLE::SET_VEHICLE_INFLUENCES_WANTED_LEVEL", "h,b->", car, false)
    call("VEHICLE::SET_VEHICLE_IS_WANTED", "h,b->", car, false)
end
function street.law(dt: number)
    street.sweep(dt)
    if street.ownWait ~= nil then
        local w = street.ownWait; street.ownWait = nil
        if vise.native.handle_valid(w[1]) and tostring(call("ENTITY::GET_ENTITY_MODEL", "h->u64", w[1])) == w[2] then street.ownCar = w[1]; vise.log("gps_tools: knows its own car again") end
    end
    if street.peaceful then      -- a drive every so often keeps it on; a minute without one ends it
        if driving then street.peaceTill = (street.now or 0) + 60 end
        if (street.now or 0) > (street.peaceTill or 0) then street.peace(false) end
    end
    street.lawWait = (street.lawWait or 0) - dt
    if street.lawWait > 0 or street.lawAt == nil or (street.now or 0) - street.lawAt > 3 then return end
    street.lawWait = 0.25
    local ped = call("PLAYER::PLAYER_PED_ID", "->h")
    if ped == nil or (call("PLAYER::GET_PLAYER_WANTED_LEVEL", "h->i32", ped) or 0) <= 0 then return end
    call("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", "h->", ped)
    street.log("gps_tools: Dev mode: the wanted level is off again")
end
local function driveTick(dt: number)
    haltTick(dt)
    street.now = (street.now or 0) + dt
    street.armour()
    street.law(dt)
    if not driving then return end
    dt = math.min(dt, 0.1)                      -- the time the map was open does not count
    driveAge += dt
    driveHeard += dt
    if demoEmpty then
        for _, what in EMPTY do call(what, "f32->", 0) end
    end
    if driveHeard > DRIVE_SILENT then driveStop("Off", "no word from the plugin") return end
    if not inCar() then driveStop("Off, you left the car") return end
    if driveBegun and driveAge > DRIVE_HANDS then      -- before that the player may drive, to get it going
        local brake = if highClock - (padded.input_veh_car_brake or -9) < 0.3 then nil else anyDown(BRAKES)      -- not when that was us
        local hand = anyDown(if highClock - (padded.input_veh_handbrake or -9) < 0.5 then HANDS_OURS else HANDS)
        driveBrake = if brake ~= nil then driveBrake + dt else 0
        if driveBrake > BRAKE_HELD or hand ~= nil then driveStop("Off, you drive", "the player: " .. (hand or "brake held")) return end
    end
    if driveBegun and driveFast and passTick(dt) then driveIdle, driveStill = 0, 0 return end
    if driveBegun and driveFast then driveNudge(dt) end
    if not driveBegun and driveFast and not demoFast and passBack == nil and street.begin(dt) then
        driveBegun, driveIdle, driveStill, street.rolls = true, 0, 0, 0
        driveAge = -1.5
        tell("On. Steer or hold the brake to take over")
        return
    end
    if not driveBegun and driveFast then      -- standing still the game's driver does not begin at all: a little push gets it going
        street.rollOn(dt)
        if passBack ~= nil then
            passBack -= dt
            if passBack <= 0 then passBack = nil; call("PLAYER::_SET_PLAYER_BEHAVIOUR_OVERRIDE_CAMERA", "->") end
        elseif driveAge < 90 then
            driveNudge(dt)
            if passBack == nil and driveStill == 0 and driveAge > 3 then driveIdle = math.min(driveIdle, DRIVE_START - 5) end      -- it rolls, or somebody is in the way: that is no reason to give up
        end
    end
    if call("PLAYER::_IS_PLAYER_IN_VEHICLE_USING_AUTO_DRIVE", "->b") == true then
        driveIdle = 0
        if not driveBegun then
            driveBegun = true
            driveAge = if driveHinted then -1.5 else 0      -- time to let go of the keys
            tell("On. Steer or hold the brake to take over")
        end
        demoFastWait -= dt
        if demoFast and demoFastWait <= 0 then      -- the game sets its own again and again
            demoFastWait = 0.2
            local ped = call("PLAYER::PLAYER_PED_ID", "->h")
            if ped ~= nil then call("TASK::SET_DRIVE_TASK_CRUISE_SPEED", "h,f32->", ped, DEMO_SPEED) end
        end
    else
        driveIdle += dt
        if not driveBegun and not driveHinted and driveIdle > DRIVE_HINT and not (demoFast or demoReal) then
            driveHinted = true
            tell("Drive a few metres on the road, then it takes over")
        end
        if not driveBegun and driveIdle > DRIVE_START then driveStop("Not possible with this vehicle or here")
        elseif driveBegun and driveIdle > (if demoFast or driveFast then DEMO_START else DRIVE_LOST) then driveStop("Off, you drive", "the game ended it") end      -- also after a jump
    end
end

-- The demo run of Dev mode: a car on the nearest road, with the player in the driver's seat. The game takes the car away again by itself, as any car in the street.
local DEMO_CARS = { "banshee", "sultan", "buffalo", "dominator", "sentinel" }      -- the first one this game has
street.CARS = {      -- random drives: as far apart as they come in speed, grip and weight; names this game does not have are skipped
    { "very fast", "thrax", "emerus", "zorrusso", "furia", "tempesta", "italirsx", "cheetah2" }, { "heavy and slow", "mule", "benson", "pounder", "bus", "rumpo", "burrito3", "stockade" },
    { "small and light", "blista2", "futo", "panto", "issi2", "brioso", "asbo", "elegy" }, { "strong, little grip", "gauntlet4", "dominator", "banshee", "tampa", "phoenix", "buffalo", "coquette4" },
    { "high on its wheels", "sandking", "granger", "baller", "cavalcade", "bison", "dubsta", "rancherxl" } }
local DEMO_LOAD, DEMO_FIND, DEMO_SEAT, DEMO_FAR = 12, 6, 5, 150      -- seconds for each part; metres to the road
local demo: any = nil
local function demoDone(why: string)
    if demo ~= nil and demo.hash ~= nil then call("STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED", "u64->", demo.hash) end
    demo = nil
    street.log("gps_tools: demo car: " .. why)
    vise.events.emit("gps_tools:demoed", why)
end
local function coords(h: any): (number?, number?, number?)
    local ok, x, y, z = pcall(vise.native.call, "ENTITY::GET_ENTITY_COORDS", "h,b->v3", h, true)
    if ok and type(x) == "number" and type(y) == "number" and type(z) == "number" then return x, y, z end
    return nil, nil, nil
end
local function demoJump(places: string)
    local ped = call("PLAYER::PLAYER_PED_ID", "->h")
    if ped == nil or not inCar() then return end
    local car = call("PED::GET_VEHICLE_PED_IS_USING", "h,b->h", ped, false)
    if car == nil or not vise.native.handle_valid(car) then street.log("gps_tools: demo jump: no car") return end
    local first: any, free: any = nil, nil
    local taken = street.looker(car)
    for a, b, c, d in string.gmatch(places, "(%S+) (%S+) (%S+) (%S+)") do
        local x, y, z, h = tonumber(a), tonumber(b), tonumber(c), tonumber(d)
        if x == nil or y == nil or z == nil or h == nil then return end
        first = first or { x, y, z, h }
        if not taken(x, y, z, 4) then free = { x, y, z, h } break end
    end
    local to = free or first
    if to == nil then return end
    call("STREAMING::REQUEST_COLLISION_AT_COORD", "v3->", to[1], to[2], to[3])
    local ok, why = pcall(vise.native.call, "ENTITY::SET_ENTITY_COORDS_NO_OFFSET", "h,v3,b,b,b,f32->", car, to[1], to[2], to[3] + 0.8, false, false, false, 0)
    if not ok then street.log("gps_tools: demo jump: " .. tostring(why)) return end
    call("ENTITY::SET_ENTITY_HEADING", "h,f32->", car, to[4])
    call("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", "h,b,i32,b->b", car, true, 0, true)
    call("VEHICLE::SET_VEHICLE_FORWARD_SPEED", "h,f32,b->", car, 12, false)
    street.fresh(car)
end
local demoListener = vise.events.on("gps_tools:demo", function(p: any)
    local word = plain(p)
    if word == "fast" or word == "real" or word == "slow" or word == "empty" then
        demoFast, demoReal, demoEmpty = word == "fast" or word == "empty", word == "real", word == "empty"
        return
    end
    if word == "roll" then
        local ped = call("PLAYER::PLAYER_PED_ID", "->h")
        local car = if ped ~= nil and driving and not driveBegun then call("PED::GET_VEHICLE_PED_IS_USING", "h,b->h", ped, false) else nil
        if car ~= nil and vise.native.handle_valid(car) then call("VEHICLE::SET_VEHICLE_FORWARD_SPEED", "h,f32,b->", car, 4, false) end
        return
    end
    if word == "back" then      -- fast auto drive stands still; never ask the game for a new plan, that one goes straight to the end, past the stops
        local ped = call("PLAYER::PLAYER_PED_ID", "->h")
        if ped == nil or not driving or pass ~= nil or (cross ~= nil and street.open ~= nil) then return end
        local car = call("PED::GET_VEHICLE_PED_IS_USING", "h,b->h", ped, false)
        if car == nil or not vise.native.handle_valid(car) then return end
        local near = carsAround(car)
        if near == nil then return end
        local queue = false
        for _, c in near do if c.ahead > 0 and c.ahead < 16 and math.abs(c.left) < 3 then queue = true end end
        if queue and cross ~= nil and cross.why == "behind somebody" then return end      -- it waits its turn
        if not queue then vise.events.emit("gps_tools:shut", "1") end      -- nobody in front and still no way on: a barrier, say. The plugin draws the route around it
        for _, c in near do      -- into the car behind makes its driver come after you
            if c.ahead < 0 and c.ahead > -9 and math.abs(c.left) < 2.5 then return end
        end
        call("VEHICLE::SET_VEHICLE_FORWARD_SPEED", "h,f32,b->", car, -4, false)
        return
    end
    if string.sub(word, 1, 5) == "jump " and driving and cross ~= nil and street.open ~= nil then return end      -- waits for a bridge
    if string.sub(word, 1, 5) == "jump " and driving and driveFast and cross ~= nil and cross.why == "behind somebody" and (street.kept or 0) < 3 then
        street.kept = (street.kept or 0) + 1      -- just a queue, at a red light say: that is waiting, not being stuck. Only after about a minute and a half it is
        street.log("gps_tools: street: no jump, it waits in a queue")
        return
    end
    if string.sub(word, 1, 5) == "jump " and street.gate ~= nil and street.clock - street.gate.last < 30 then return end      -- something shut in front of us: street.leap finds the way
    if string.sub(word, 1, 5) == "jump " then street.kept = 0 demoJump(string.sub(word, 6)) return end
    if (word ~= "car" and string.sub(word, 1, 6) ~= "newcar") or demo ~= nil then return end
    if word ~= "car" then street.peaceTill = (street.now or 0) + 60 street.peace(true) demo = { step = "road", age = 0, wait = 0, random = true, only = tonumber(string.sub(word, 7)) or 0 } return end
    if inCar() then demoDone("ok") return end
    demo = { step = "road", age = 0, wait = 0 }
end)
-- The same wall for the third time: back 6 m and at it again was no standing still, so nothing helped it for 49 and 64 s, under a building (2026-12-29). Then to the road: along the route when there
-- is a roof over us (a garage, the line goes on through its wall), else to the nearest road, never through what may be a closed gate
function street.rammed(car: any, ped: any, x: number, y: number): boolean
    local now, r = street.clock or 0, street.ram
    if r == nil or (r.x - x) ^ 2 + (r.y - y) ^ 2 > 81 or now - r.last > 25 then street.ram = { x = x, y = y, n = 1, last = now } return false end
    if now - r.last < 1 then return false end      -- one and the same time
    r.n += 1; r.last = now
    if r.n < 3 then return false end
    street.ram = nil
    local _, _, z = coords(car)
    if z == nil then return false end
    vise.events.emit("gps_tools:shut", "1")
    if not street.toRoad(car, x, y, z, 25, not street.roofed(car)) then return false end
    street.log(string.format("gps_tools: Yeet mode: three times against the same thing at %.0f, %.0f: to the road", x, y))
    street.at, street.leapt, street.leaps = nil, 0, 1
    if cross ~= nil then street.ends(ped, "against a wall", 8, 0.1) end
    return true
end
-- Yeet mode: no way on for some seconds, then ahead along the route to the first free spot. Never past the next stop, and only where there is ground
function street.leap(dt: number)
    street.leapt = (street.leapt or 99) + dt
    street.clock = (street.clock or 0) + dt
    if not (street.rough and driving and driveBegun) or street.age > 1.2 or #street.raw < 2 then street.at = nil return end
    if street.first ~= nil and not street.first.done then street.at = nil return end      -- still where it began: street.start looks for a real road
    local ped = call("PLAYER::PLAYER_PED_ID", "->h")
    local car = if ped ~= nil and inCar() then call("PED::GET_VEHICLE_PED_IS_USING", "h,b->h", ped, false) else nil
    if car == nil or not vise.native.handle_valid(car) then street.at = nil return end
    local x, y, z = coords(car)
    if x == nil then return end
    local was = street.at
    if was == nil or (x - was.x) ^ 2 + (y - was.y) ^ 2 > 25 then street.at = { x = x, y = y, age = 0 } return end
    was.age += dt
    local open = cross ~= nil and cross.why == "the bridge is open" and (call("ENTITY::GET_ENTITY_SPEED", "h->f32", car) or 0) < 1      -- no use waiting there
    local more = if street.GHOST == 1 then street.STUCK else 0      -- first through what holds us, that is less of a jump
    if street.GHOST == 1 and street.through > 0 then      -- on its way past them: that gets its chance, and two seconds after it. Twice on one spot, then ahead: it went on trying for a minute (2026-12-28)
        if not was.passing then was.passing = true was.passes = (was.passes or 0) + 1 end
        if was.passes <= 2 then was.age = math.min(was.age, 2 + more) end
    else was.passing = false end
    if was.age < (if open then 1 else 4 + more) or (was.age < 7 + more and (call("ENTITY::GET_ENTITY_SPEED", "h->f32", car) or 0) > 3) then return end      -- on its way again: a moment more
    if street.GHOST == 1 and not open and (cross ~= nil or high ~= nil) and street.through <= 0 and (street.again or 0) <= 0 then      -- first past them after all, a jump only when that did not help
        street.stuck = 99; was.age = more
        return
    end
    was.age = if open then 0 else 3 + more      -- nothing free now: again in a second. In front of a bridge that was every frame, 4790 times (2026-12-28)
    local line = street.lineOf(street.raw)
    local near, on = 1e9, 1
    for i, q in line do local d = (q[1] - x) ^ 2 + (q[2] - y) ^ 2 if d < near then near, on = d, i end end
    local stop = list[1]
    local far = if street.leapt < 15 then math.min(4, (street.leaps or 1) * 2) else 1      -- stuck again right after a jump: it landed in the same queue, so twice as far
    local over = cross == nil or cross.why ~= "the bridge is open"      -- in front of an open bridge: only to the other side of it
    local edge = 0
    local taken = street.looker(car)
    if open then street.log(string.format("gps_tools: looks for the other side of the bridge from %.0f, %.0f", x, y)) end
    for i = on + (if over then 7 * far else 1), #line - 2, 2 do      -- 2 m a point
        local q = line[i]
        local ground = street.ground(q[1], q[2], q[3] + 2)
        local solid = ground ~= nil and math.abs(ground - q[3]) < 3
        if not solid then over = true; edge = i + 8 end      -- 8 m past the edge of the bridge: at the edge itself it hit the end of it
        local other = false      -- only asked where it could land: for every point of a long bridge at once the game stopped (2026-12-28)
        if over and i > edge and solid then other = taken(q[1], q[2], q[3], 8) end
        if over and i > edge and solid and not other then
            -- A closed gate, a wall: not through it. In the compound behind one everybody shoots at you (2026-12-28). First the plugin draws the route around it
            local shut = if edge == 0 and not open then street.wall(car, line, (on - 1) * 2, 0, z, (i - on) * 2) else nil
            if shut ~= nil then
                local g = street.gate
                if g == nil or (g.x - x) ^ 2 + (g.y - y) ^ 2 > 400 or street.clock - g.last > 30 then
                    g = { x = x, y = y, from = street.clock, last = street.clock } street.gate = g
                    street.log(string.format("gps_tools: something shut %.0f m ahead at %.0f, %.0f: no jump through it, another way round", shut, x, y))
                end
                g.last = street.clock
                vise.events.emit("gps_tools:shut", "1")
                if street.clock - g.from > 15 then      -- no other way came: to the nearest road, not along this line
                    street.gate = nil
                    if street.toRoad(car, x, y, z, 25, true) then
                        street.log(string.format("gps_tools: still shut at %.0f, %.0f: to the nearest road", x, y))
                        street.at, street.leapt, street.leaps = nil, 0, 1
                        if cross ~= nil then street.ends(ped, "a shut gate", 8, 0.1) end
                    end
                end
                return
            end
            local dx, dy = line[i + 2][1] - q[1], line[i + 2][2] - q[2]
            local ok, why = pcall(vise.native.call, "ENTITY::SET_ENTITY_COORDS_NO_OFFSET", "h,v3,b,b,b,f32->", car, q[1], q[2], ground + 0.8, false, false, false, 0)
            if not ok then street.log("gps_tools: Yeet mode jump: " .. tostring(why)) return end
            call("ENTITY::SET_ENTITY_HEADING", "h,f32->", car, math.atan2(-dx, dy))
            call("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", "h,b,i32,b->b", car, true, 0, true)
            call("VEHICLE::SET_VEHICLE_FORWARD_SPEED", "h,f32,b->", car, 12, false)
            street.fresh(car)
            street.log(string.format("gps_tools: Yeet mode: stuck at %.0f, %.0f, jumps %.0f m ahead: %s", x, y, (i - on) * 2, if cross ~= nil then tostring(cross.why) else "not known"))
            street.at, street.leapt, street.leaps = nil, 0, far
            if cross ~= nil then street.ends(ped, "a jump", 12, 0.1) end
            return
        end
        if stop ~= nil and (q[1] - stop[1]) ^ 2 + (q[2] - stop[2]) ^ 2 < 144 then return end
    end
    if open then street.log("gps_tools: no other side found, looks again") end
end
local function demoFind(): any      -- a car of that model at the spot that was not there before
    local function plainHash(v: any): string return (string.gsub(string.lower(if type(v) == "number" then string.format("%x", v) else tostring(v)), "^0x0*", "")) end
    local want = plainHash(demo.hash)
    for _, q in street.nearCars(nil, demo.x, demo.y, demo.z, 9) do
        if q[1] ~= demo.old and plainHash(call("ENTITY::GET_ENTITY_MODEL", "h->u64", q[1])) == want then return q[1] end
    end
    return nil
end
-- The nearest road. The game only sees one about 40 m away (measured), so we ask in rings around the player.
local function demoRoad(x: number, y: number, z: number): (any, any, any, any)
    for ring = 0, DEMO_FAR, 30 do
        local best, bx, by, bz, bh = DEMO_FAR + 1, nil, nil, nil, nil
        local count = math.max(1, ring // 5)
        for i = 0, count - 1 do
            local turned = i / count * 2 * math.pi
            local at, turn = buffer.create(16), buffer.create(4)
            local ok, found = pcall(vise.native.call, "PATH::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING", "v3,buf,buf,i32->b", x + math.cos(turned) * ring, y + math.sin(turned) * ring, z, at, turn, 1)
            if not ok then street.log("gps_tools: demo road: " .. tostring(found)) return nil, nil, nil, nil end
            if found == true then
                local nx, ny, nz, nh = buffer.readf32(at, 0), buffer.readf32(at, 4), buffer.readf32(at, 8), buffer.readf32(turn, 0)
                local far = math.sqrt((nx - x) ^ 2 + (ny - y) ^ 2)
                if far < best and nh == nh then best, bx, by, bz, bh = far, nx, ny, nz, nh end
            end
        end
        if bx ~= nil then
            street.log(string.format("gps_tools: demo road %.0f m away, at %.0f, %.0f", best, bx, by))
            return bx, by, bz, bh
        end
    end
    return nil, nil, nil, nil
end
-- A piece of road nearby where nobody stands or gets to within a second and a half: x, y, z, heading and how much room there is. own: that one does not count
function street.freeSpot(own: any, x: number, y: number, z: number, h: number): (number, number, number, number, number)
    local cars = street.nearCars(own, x, y, z, 110)
    local best, bx, by, bz, bh = -1, x, y, z, h
    for _, k in { 0, 14, -14, 28, -28, 42, -42, 60, -60, 80, -80 } do
        local px, py, pz, ph = x, y, z, h
        if k ~= 0 then
            local at, turn = buffer.create(16), buffer.create(4)
            local ok, found = pcall(vise.native.call, "PATH::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING", "v3,buf,buf,i32->b", x - math.sin(h) * k, y + math.cos(h) * k, z, at, turn, 1)
            if not ok or found ~= true then continue end
            ph = buffer.readf32(turn, 0)
            if ph ~= ph then continue end
            px, py, pz = buffer.readf32(at, 0) + math.cos(ph) * 2.5, buffer.readf32(at, 4) + math.sin(ph) * 2.5, buffer.readf32(at, 8) + 0.5      -- the right-hand lane
        end
        local room = 99
        for _, q in cars do
            for _, s in { 0, 0.75, 1.5 } do room = math.min(room, math.sqrt((q[2] + q[4] * s - px) ^ 2 + (q[3] + q[5] * s - py) ^ 2)) end
        end
        if room > best then best, bx, by, bz, bh = room, px, py, pz, ph end
        if best >= 13 then break end
    end
    return bx, by, bz, bh, best
end
-- Auto drive was just asked for and the car does not get away from where it stands, on a parking lot, against a wall: after a few seconds it goes to a road. First choice: the first free piece
-- of road on the line of the route; else the nearest road there is
street.START, street.STARTS = 25, 3      -- so many metres away it is on its way; so many times
function street.toRoad(car: any, x: number, y: number, z: number, far: number, off: boolean?): boolean
    local to: any = nil
    local line = if not off and street.age < 1.2 and #street.raw > 1 then street.lineOf(street.raw) else {}
    local stop, near, on = list[1], 1e9, 1
    local taken = street.looker(car)
    for i, q in line do local d = (q[1] - x) ^ 2 + (q[2] - y) ^ 2 if d < near then near, on = d, i end end
    for i = on, math.min(#line - 2, on + 150), 2 do      -- 2 m a point
        local q = line[i]
        if stop ~= nil and (q[1] - stop[1]) ^ 2 + (q[2] - stop[2]) ^ 2 < 144 then break end      -- never past a stop
        if (q[1] - x) ^ 2 + (q[2] - y) ^ 2 >= far * far and call("PATH::IS_POINT_ON_ROAD", "v3->b", q[1], q[2], q[3]) == true then
            local ground = street.ground(q[1], q[2], q[3] + 2)
            if ground ~= nil and math.abs(ground - q[3]) < 3 and not taken(q[1], q[2], q[3], 8) then
                to = { q[1], q[2], ground, math.atan2(-(line[i + 2][1] - q[1]), line[i + 2][2] - q[2]) }
                break
            end
        end
    end
    if to == nil then
        local nx, ny, nz, nh = demoRoad(x, y, z)
        if nx == nil then return false end
        nx, ny = nx + math.cos(nh) * 2.5, ny + math.sin(nh) * 2.5      -- the right-hand lane, facing along the road
        nx, ny, nz, nh = street.freeSpot(car, nx, ny, nz, nh)
        to = { nx, ny, street.ground(nx, ny, nz + 2) or nz, nh }
    end
    call("STREAMING::REQUEST_COLLISION_AT_COORD", "v3->", to[1], to[2], to[3])
    local ok, why = pcall(vise.native.call, "ENTITY::SET_ENTITY_COORDS_NO_OFFSET", "h,v3,b,b,b,f32->", car, to[1], to[2], to[3] + 0.8, false, false, false, 0)
    if not ok then street.log("gps_tools: to the road: " .. tostring(why)) return false end
    call("ENTITY::SET_ENTITY_HEADING", "h,f32->", car, to[4])
    call("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", "h,b,i32,b->b", car, true, 0, true)
    call("VEHICLE::SET_VEHICLE_FORWARD_SPEED", "h,f32,b->", car, 8, false)
    street.fresh(car)
    street.log(string.format("gps_tools: could not drive off at %.0f, %.0f: to the road at %.0f, %.0f, %.0f m away", x, y, to[1], to[2], math.sqrt((to[1] - x) ^ 2 + (to[2] - y) ^ 2)))
    return true
end
function street.start(dt: number)
    if not driving or demoFast then street.first = nil return end
    local was = street.first
    if was ~= nil and was.done then return end
    local ped = call("PLAYER::PLAYER_PED_ID", "->h")
    local car = if ped ~= nil and inCar() then call("PED::GET_VEHICLE_PED_IS_USING", "h,b->h", ped, false) else nil
    if car == nil or not vise.native.handle_valid(car) then return end
    local x, y, z = coords(car)
    if x == nil then return end
    if was == nil then
        local model, ours = call("ENTITY::GET_ENTITY_MODEL", "h->u64", car), call("VEHICLE::GET_PED_IN_VEHICLE_SEAT", "h,i32,b->h", car, -1, false) == ped
        for _, kind in { "BOAT", "HELI", "PLANE", "TRAIN" } do if model == nil or call("VEHICLE::IS_THIS_MODEL_A_" .. kind, "u64->b", model) == true then ours = false end end
        street.first = { x = x, y = y, age = 0, tries = 0, done = not ours }
        return
    end
    if (x - was.x) ^ 2 + (y - was.y) ^ 2 > street.START ^ 2 then was.done = true return end      -- it is on its way
    if cross ~= nil and cross.why == "the bridge is open" then return end
    if (call("ENTITY::GET_ENTITY_SPEED", "h->f32", car) or 0) < 4 then was.age += math.min(dt, 0.1) end
    if was.age < (if cross ~= nil and cross.why == "behind somebody" then 12 elseif driveFast then 5 else 8) then return end      -- behind somebody: a red light, say
    was.tries += 1
    local went = street.toRoad(car, x, y, z, 12 * was.tries)
    if went then
        street.round, street.noRound = nil, (street.now or 0) + 3      -- it was still turning round: on the road it went on with that, and stood there again (2026-12-28)
        if cross ~= nil then street.ends(ped, "a new start", 8, 0.1) end
        street.at, street.leapt, driveIdle = nil, 0, 0
        tell("Moved to the road, it could not drive off")
        x, y = coords(car)
    end
    if x == nil or was.tries >= street.STARTS then was.done = true return end
    was.x, was.y, was.age = x, y, 0
end
local function demoTick(dt: number)
    if demo == nil then return end
    demo.age += dt
    demo.wait -= dt
    if demo.wait > 0 then return end
    demo.wait = 0.2
    local ped = call("PLAYER::PLAYER_PED_ID", "->h")
    if ped == nil then demoDone("the player is not there") return end
    local function go(step: string) demo.step, demo.age = step, 0 end
    if demo.step == "road" then
        local x, y, z = coords(ped)
        if x == nil then demoDone("the player has no place") return end
        local rx, ry, rz, h = demoRoad(x :: number, y :: number, z :: number)
        if rx == nil then demoDone("no road within " .. DEMO_FAR .. " m") return end
        if demo.random then
            local dice = function(n: number): number return (math.random(1, 100000) + math.floor(math.abs((x :: number) * 100))) % n + 1 end
            for _ = 1, 80 do
                local kind = if street.CARS[demo.only] ~= nil then demo.only else dice(#street.CARS)
                local names = street.CARS[kind]
                local name = names[1 + dice(#names - 1)]
                local hash = vise.mm3_64(name)
                if (kind ~= street.kindWas or kind == demo.only) and call("STREAMING::IS_MODEL_VALID", "u64->b", hash) == true then demo.hash, demo.name, demo.kind = hash, name, kind break end
            end
            if inCar() then rx, ry = (rx :: number) - math.sin(h :: number) * 14, (ry :: number) + math.cos(h :: number) * 14 end      -- not on top of the car we sit in
        end
        for _, name in ipairs(if demo.random then {} else DEMO_CARS) do
            local hash = vise.mm3_64(name)
            if call("STREAMING::IS_MODEL_VALID", "u64->b", hash) == true then demo.hash = hash break end
        end
        if demo.hash == nil then demoDone("none of the cars is in this game") return end
        demo.x, demo.y, demo.z, demo.h = rx + math.cos(h) * 2.5, ry + math.sin(h) * 2.5, rz + 0.5, h      -- the right-hand lane, facing along the road
        go("load")
    elseif demo.step == "load" then
        call("STREAMING::REQUEST_MODEL", "u64->", demo.hash)
        if call("STREAMING::HAS_MODEL_LOADED", "u64->b", demo.hash) == true then
            demo.old = demoFind()
            if demo.old ~= nil and call("VEHICLE::IS_VEHICLE_SEAT_FREE", "h,i32,b->b", demo.old, -1, false) == true then      -- ours from the last time still stands there
                demo.car = demo.old
                call("PED::SET_PED_INTO_VEHICLE", "h,h,i32->", ped, demo.car, -1)
                go("seat")
            else go("make") end
        elseif demo.age > DEMO_LOAD then demoDone("the car did not load") end
    elseif demo.step == "make" then
        demo.first = demo.first or { demo.x, demo.y, demo.z, demo.h }
        local a, b, c, d, room = street.freeSpot(nil, demo.first[1], demo.first[2], demo.first[3], demo.first[4])
        if room < 8 and demo.age < 4 then return end      -- never inside somebody: wait until there is room
        if room < 98 then street.log(string.format("gps_tools: demo car: %.0f m of room around it, %.0f m from the first place", room, math.sqrt((a - demo.first[1]) ^ 2 + (b - demo.first[2]) ^ 2))) end
        demo.x, demo.y, demo.z, demo.h = a, b, c, d
        local ok, made = pcall(vise.native.call, "VISE::_CREATE_VEHICLE", "u64,v3,f32->i32", demo.hash, demo.x, demo.y, demo.z, demo.h)
        if made == 1 then go("find")
        elseif made ~= 0 or demo.age > DEMO_FIND then demoDone("the game refused the car (" .. (if ok then "" else "error: ") .. tostring(made) .. ")") end      -- 0: busy, again
    elseif demo.step == "find" then
        local car = demoFind()
        if car ~= nil then
            demo.car = car
            street.fresh(car, { demo.x, demo.y, demo.z, demo.h })
            call("PED::SET_PED_INTO_VEHICLE", "h,h,i32->", ped, car, -1)
            go("seat")
        elseif demo.age > DEMO_FIND then demoDone("the car did not appear") end
    elseif demo.step == "seat" then
        if demo.random and inCar() then      -- once, when we sit in it
            local old = street.ownCar      -- only a car of an earlier random drive: taken away, it stood there in view (the player, 2026-12-29)
            if old ~= nil and old ~= demo.car and vise.native.handle_valid(old) then
                street.junk = street.junk or {}; street.junk[old] = 0
            end
            street.ownCar, street.kindWas = demo.car, demo.kind
            if demo.car ~= nil then vise.events.emit("gps_tools:own", street.hex(demo.car) .. "|" .. tostring(call("ENTITY::GET_ENTITY_MODEL", "h->u64", demo.car))) end
            if demo.car ~= nil then street.clean(demo.car) end
            -- turns: 12.5 instead of 9.5 won in the night of 2026-12-28 (99 km with 1 hard hit against 112 km with 16). 14.5 swings 3.5 m wide in the tests: no
            vise.log("gps_tools: random drive in a " .. tostring(demo.name) .. ", " .. (if demo.kind ~= nil then street.CARS[demo.kind][1] else "the kind is not known"))
        end
        if inCar() then demoDone("ok")
        elseif demo.age > 1 and demo.age < DEMO_SEAT then call("PED::SET_PED_INTO_VEHICLE", "h,h,i32->", ped, demo.car, -1)      -- some take a moment: again
        elseif demo.age > DEMO_SEAT then demoDone("the player did not get in") end
    end
end

-- The stops in the world, as pins on the screen; the next one is bigger, with its distance, and waits at the side when it is out of view.
local PINS = { [0] = { 15, 19, 11 }, { 18, 24, 13 }, { 22, 30, 15 } }      -- small, medium, large: a stop, the next one, its distance
local PIN_HIGH, PIN_NEAR, PIN_EDGE = 4, 30, 34     -- metres above the road; no pin closer than this; from the side of the screen
local bx, by = buffer.create(8), buffer.create(8)
local function onScreen(x: number, y: number, z: number): (number?, number?)
    if call("GRAPHICS::GET_SCREEN_COORD_FROM_WORLD_COORD", "v3,buf,buf->b", x, y, z, bx, by) ~= true then return nil, nil end
    local sx, sy = buffer.readf32(bx, 0), buffer.readf32(by, 0)
    if not (sx >= 0 and sx <= 1 and sy >= 0 and sy <= 1) then return nil, nil end
    return sx * Draw.width(), sy * Draw.height()
end
local function pin(i: number, x: number, y: number, size: number, a: number)
    if mapIcon(i, x - size / 2 - 1, y - size / 2 - 1, size + 2, a) then return end      -- the same icon as in the list
    local c, n = colourOf(i), math.abs(list[i][3])
    Draw.shape("circle", x - size / 2 - 2, y - size / 2 - 2, size + 4, size + 4, { 12, 12, 18, 0.8 * a })
    Draw.shape("circle", x - size / 2, y - size / 2, size, size, { c[1], c[2], c[3], a })
    if i == #list then
        Draw.shape("circle", x - size / 6, y - size / 6, size / 3, size / 3, { 12, 12, 18, a })
    elseif n > 0 then
        local s = size * 0.62
        Draw.text(tostring(n), x, y - 0.7 * s, { size = s, face = "bold", color = { 12, 12, 18, a }, align = "center" })
    end
end
UI.hud(function(_dt: number)
    if held or me == nil or #list < 1 or #heights ~= #list then return end
    local small, big, letters = table.unpack(PINS[pinSize])
    for i = #list, 1, -1 do                                -- the next one last, over the others
        local p = list[i]
        local d = math.sqrt((p[1] - me[1]) ^ 2 + (p[2] - me[2]) ^ 2)
        if d >= PIN_NEAR then
            local x, y = onScreen(p[1], p[2], heights[i] + PIN_HIGH)
            if x ~= nil and y ~= nil then
                x, y = math.clamp(x, PIN_EDGE, Draw.width() - PIN_EDGE), math.clamp(y, PIN_EDGE, Draw.height() - PIN_EDGE)
            elseif i == 1 then
                -- which side: the camera's turn is in radians, 0 is north
                local ok, _, _, turn = pcall(vise.native.call, "CAMERA::GET_GAMEPLAY_CAM_ROT", "i32->v3", 2)
                if ok and type(turn) == "number" then
                    local right = (p[1] - me[1]) * math.cos(turn) + (p[2] - me[2]) * math.sin(turn) >= 0
                    x, y = if right then Draw.width() - PIN_EDGE else PIN_EDGE, Draw.height() / 2
                end
            end
            if x ~= nil and y ~= nil then
                pin(i, x, y, if i == 1 then big else small, if i == 1 then 0.95 else 0.7)
                if i == 1 then
                    Draw.text(metres(d), math.clamp(x, 44, Draw.width() - 44), y + big / 2 + 3, { size = letters, face = "bold", color = { 255, 255, 255, 0.95 }, align = "center" })
                end
            end
        end
    end
end)

-- Minimap on foot: shown for as long as the plugin asks for it twice a second.
local mapShown, mapHeard = false, 0
local function mapShow(on: boolean)
    if on == mapShown then return end
    mapShown = on
    call("MAP::_SET_SHOW_MINIMAP_OVERRIDE", "b->", on)
end
local mapListener = vise.events.on("gps_tools:minimap", function(p: any)
    mapHeard = 0
    mapShow(plain(p) == "1")
end)

local untilTell = 0
-- Dev mode only: who is at the wheel. "gps_tools:dev": "1" while auto drive is on and Dev mode too
local devShow = false
-- Yeet mode, a setting of its own: flat out, brakes late, takes every opening. Without it: fast, but with room to spare
street.mood(false)
-- "0": no Dev mode, "1": Dev mode, "2": and Yeet mode, "3": Yeet mode without Dev mode
local devListener = vise.events.on("gps_tools:dev", function(p: any) local s = plain(p); devShow = s == "1" or s == "2"; street.dev = devShow; street.mood(s == "2" or s == "3") end)
UI.hud(function(_dt: number)
    street.said = (street.said or 0) - _dt      -- test runs only: why the label shows or not
    if street.talk and street.said <= 0 then street.said = 5 street.log(string.format("gps_tools: label: dev %s, driving %s, begun %s, width %.0f", tostring(devShow), tostring(driving), tostring(driveBegun), Draw.width())) end
    if not devShow or not driving or not driveBegun then return end
    local who, c = "GAME DRIVES", { 90, 170, 255 }
    if (high ~= nil and high.own) or cross ~= nil then who, c = "MOD DRIVES", { 90, 220, 120 }
    elseif high ~= nil or pass ~= nil then who, c = "GAME DRIVES, MOD SAYS WHERE", { 225, 215, 110 } end
    if drift ~= nil then who, c = "MOD DRIFTS", { 255, 170, 60 } end
    if street.rough then who, c = "YEET MODE: " .. who, { 255, 105, 180 } end
    local w, mid = Draw.measure(who, SIZE, "bold") + 26, Draw.width() / 2
    Draw.round_rect(mid - w / 2, 32, w, 30, 7, { 12, 12, 18, 0.8 })
    Draw.text(who, mid, 47 - 0.7 * SIZE, { size = SIZE, face = "bold", color = { c[1], c[2], c[3], 1 }, align = "center" })
end)
street.beat = 0
function street.main(dt: number)
    street.work = 0
    untilTell -= dt
    if untilTell <= 0 then                      -- first: without this the plugin shows nothing at all
        untilTell = 0.25
        tellPlayer()
    end
    mapHeard += dt
    if mapShown and mapHeard > 2 then mapShow(false) end
    if street.rough and driving and driveAge == 0 then driveStill = 2.7 end      -- standing still at the start: the little push comes at once
    street.clearing(dt)
    street.ghost(dt)
    street.water(dt)
    driveTick(dt)
    street.leap(dt)
    street.start(dt)
    demoTick(dt)
    UI.tick(dt)
    street.beat += 1
end
-- One mistake in one frame is not the end of the drive: on in the next one. Twenty in a row are, or some seconds of it with good ones in between: then the car goes back to the player as below
street.slips = 0
function street.safely(dt: number)
    local ok, why = pcall(street.main, dt)
    if ok then street.slips = math.max(0, street.slips - 1) return end
    street.slips += 3      -- also when only every third frame goes wrong
    street.slipped = (street.slipped or 0) + 1
    if street.slipped <= 8 then vise.log("gps_tools: went wrong in one frame, on with the next: " .. string.sub(tostring(why), 1, 200)) end
    if street.slips > 60 then error(why, 0) end
    street.beat += 1
end
vise.on_tick(function(dt: number) street.safely(dt) end)
-- The game can stop that one for good, in the middle of a drive. Then nobody would let go of the car, and no key would do anything. This one sees it: the car goes back to the player at once,
-- and it does the work from then on
vise.on_tick(function(dt: number)
    if street.dead then street.safely(dt) return end
    if street.beat ~= street.beatWas then street.beatWas, street.still = street.beat, 0 return end
    street.still = (street.still or 0) + 1
    if street.still < 5 then return end
    street.dead = true
    vise.log("gps_tools: the game stopped the script: the car is the player's again")
    if driving then
        cross, high, pass, street.roll = nil, nil, nil, nil
        call("TASK::CLEAR_PED_TASKS", "h->", call("PLAYER::PLAYER_PED_ID", "->h"))
        driveStop("Off, you drive", "the game stopped the script")
    end
    local car = if inCar() then call("PED::GET_VEHICLE_PED_IS_USING", "h,b->h", call("PLAYER::PLAYER_PED_ID", "->h"), false) else nil
    if car ~= nil and vise.native.handle_valid(car) then call("VEHICLE::STOP_BRINGING_VEHICLE_TO_HALT", "h->", car) end
end)
vise.on_unload(function()
    street.peace(false)
    street.soften()
    driveStop(nil)
    mapShow(false)
    vise.events.off(mapListener)
    vise.events.off(street.mindListener)
    vise.events.off(driveListener)
    vise.events.off(devListener)
    vise.events.off(wayListener)
    vise.events.off(street.listener)
    vise.events.off(demoListener)
    vise.events.off(listener)
    vise.events.off(stopsListener)
    vise.events.off(tripListener)
    vise.events.off(nameListener)
end)
vise.log("gps_tools_ui: ready")
