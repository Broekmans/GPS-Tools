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
-- "gps_tools:drive": "1" twice a second while the player wants auto drive, "0" when not any more; answered with "gps_tools:driven" when it ends here.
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
local places: { string } = {}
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
    local size = field(p, "size")
    pinSize = if size == 1 or size == 2 then size else 0
    listMode = mode
    listAge = if type(since) == "number" and since >= 0 then since else LIST_SECONDS
end)

local function plain(p: any): string
    return if type(p) == "string" then (string.gsub(p, '"', "")) else ""
end
local tripListener = vise.events.on("gps_tools:trip", function(p: any)
    trip, tripAge = plain(p), 0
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
    local h = LIST_HEAD + #rows * LIST_ROW + 3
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

-- For the plugin's drive times: "x y in-a-vehicle wanted-level", 4 times a second.
local function call(name: string, sig: string, ...: any): (any, any)
    local ok, a, b = pcall(vise.native.call, name, sig, ...)
    if ok then return a, b end
    return nil, nil
end
local function tellPlayer()
    local ped = call("PLAYER::PLAYER_PED_ID", "->h")
    if ped == nil then return end
    local x, y = call("ENTITY::GET_ENTITY_COORDS", "h,b->v3", ped, true)
    if type(x) ~= "number" or type(y) ~= "number" then return end
    me = { x, y }
    local car = call("PED::IS_PED_IN_ANY_VEHICLE", "h,b,b,b->b", ped, false, false, false) == true
    local wanted = call("PLAYER::GET_PLAYER_WANTED_LEVEL", "h->i32", ped)
    vise.events.emit("gps_tools:player", string.format("%.2f %.2f %d %d", x, y, if car then 1 else 0, if type(wanted) == "number" then wanted else 0))
end

-- Auto drive: the game's own, without its cinematic camera. It begins as soon as the car can and there is a route; it is the game that drives.
-- What is switched on here is always switched off again: at the end, when the player takes over, when the plugin falls silent, and when this script goes.
-- in lower case: that is how the game makes the number of a key
local BRAKES, BRAKE_HELD = { "input_veh_brake", "input_veh_car_brake" }, 0.7      -- a tap is the game's own "one speed down" (it has three), only holding it takes over
local HANDS = { "input_veh_handbrake", "input_veh_car_handbrake", "input_veh_exit", "input_veh_move_left_only", "input_veh_move_right_only" }
local DRIVE_START, DRIVE_LOST, DRIVE_SILENT, DRIVE_HANDS = 6, 4, 2, 1      -- seconds: to begin; without driving; without word from the plugin; before the keys count
local driving, driveAge, driveIdle, driveHeard, driveBegun, driveBrake = false, 0, 0, 0, false, 0
local function anyDown(names: { string }): boolean
    for _, k in ipairs(names) do
        if call("PAD::IS_CONTROL_PRESSED", "i32,u32->b", 0, vise.joaat(k)) == true then return true end
    end
    return false
end
local function tell(note: string)
    popup, age = { title = "Auto drive", note = note }, if popup ~= nil then math.min(age, FADE) else 0
end
local function inCar(): boolean
    local ped = call("PLAYER::PLAYER_PED_ID", "->h")
    return ped ~= nil and call("PED::IS_PED_IN_ANY_VEHICLE", "h,b,b,b->b", ped, false, false, false) == true
end
local function driveStop(note: string?)
    if not driving then return end
    driving = false
    call("PLAYER::_CLEAR_PLAYER_BEHAVIOUR_OVERRIDE_CAMERA", "->")
    call("PLAYER::_SET_PLAYER_AUTOPILOT_DISABLED", "b,b->", false, true)      -- not forbidden, but stop now
    if note ~= nil then tell(note) end
    vise.events.emit("gps_tools:driven", "0")
end
local driveListener = vise.events.on("gps_tools:drive", function(p: any)
    if plain(p) ~= "1" then
        driveStop("Off")
        return
    end
    driveHeard = 0
    if driving then return end
    if not inCar() then
        tell("Get in a car first, then choose it on the map again")
        vise.events.emit("gps_tools:driven", "0")
        return
    end
    driving, driveAge, driveIdle, driveBegun, driveBrake = true, 0, 0, false, 0
    if not pcall(vise.native.call, "PLAYER::_SET_PLAYER_BEHAVIOUR_OVERRIDE_CAMERA", "->") then
        driveStop("This version of the game does not have it")
    end
end)
local function driveTick(dt: number)
    if not driving then return end
    dt = math.min(dt, 0.1)                      -- the time the map was open does not count
    driveAge += dt
    driveHeard += dt
    if driveHeard > DRIVE_SILENT then driveStop("Off") return end
    if not inCar() then driveStop("Off, you left the car") return end
    if driveAge > DRIVE_HANDS then
        driveBrake = if anyDown(BRAKES) then driveBrake + dt else 0
        if driveBrake > BRAKE_HELD or anyDown(HANDS) then driveStop("Off, you drive") return end
    end
    if call("PLAYER::_IS_PLAYER_IN_VEHICLE_USING_AUTO_DRIVE", "->b") == true then
        driveIdle = 0
        if not driveBegun then
            driveBegun = true
            tell("On. Steer or hold the brake to take over")
        end
    else
        driveIdle += dt
        if not driveBegun and driveIdle > DRIVE_START then driveStop("Not possible with this vehicle or here")
        elseif driveBegun and driveIdle > DRIVE_LOST then driveStop("Off, you drive") end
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

local untilTell = 0
vise.on_tick(function(dt: number)
    untilTell -= dt
    if untilTell <= 0 then                      -- first: without this the plugin shows nothing at all
        untilTell = 0.25
        tellPlayer()
    end
    driveTick(dt)
    UI.tick(dt)
end)
vise.on_unload(function()
    driveStop(nil)
    vise.events.off(driveListener)
    vise.events.off(listener)
    vise.events.off(stopsListener)
    vise.events.off(tripListener)
    vise.events.off(nameListener)
end)
vise.log("gps_tools_ui: ready")
