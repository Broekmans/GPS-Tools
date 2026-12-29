-- Runs scripts/gps_tools_ui.luau with stand-ins for VISE. To run: put the script in place of the SCRIPT line and run the result with luau.
local draws, huds, handler, stops, logs = {}, {}, nil :: any, nil :: any, {}
local told, onTick, broken = {}, nil :: any, false
local answers = { ["PAD::SET_CONTROL_VALUE_NEXT_FRAME"] = { "i32,u32,f32->b", function() error("not in this game") end }, ["CLOCK::GET_CLOCK_HOURS"] = { "->i32", 9 }, ["CLOCK::GET_CLOCK_MINUTES"] = { "->i32", 40 }, ["CLOCK::GET_MILLISECONDS_PER_GAME_MINUTE"] = { "->i32", 2000 }, ["MISC::_SHOULD_USE_24_HOUR_CLOCK"] = { "->b", true },
    ["PLAYER::PLAYER_PED_ID"] = { "->h", "ped" }, ["ENTITY::GET_ENTITY_COORDS"] = { "h,b->v3", -1201.077, 356.5358, 0.9 },
    ["PED::IS_PED_IN_ANY_VEHICLE"] = { "h,b,b,b->b", true }, ["PLAYER::GET_PLAYER_WANTED_LEVEL"] = { "h->i32", 2 } }
local Draw = {
    width = function() return 1920 end, height = function() return 1080 end,
    round_rect = function(x, y, w, h, r, c) assert(#c == 4 and c[4] >= 0 and c[4] <= 1); table.insert(draws, { box = true, x = x, w = w, top = y, h = h }) end,
    rect = function(x, y, w, h, c) assert(#c == 4); table.insert(draws, { bar = y }) end,
    shape = function(n, x, y, w, h, c) assert(#c == 4 and w == h); table.insert(draws, { dot = n, color = c, x = x, top = y, h = h }) end,
    GAME_PICTURES = {}, backend = function() return "game" end,
    icon = function(n, x, y, w, h, c) assert(#c == 4 and w == h); table.insert(draws, { icon = n, color = c, x = x, top = y, h = h }); return true end,
    measure = function(t, size, face) return #t * size * 0.55 end,
    text = function(t, x, y, o) assert(type(t) == "string" and #o.color == 4 and o.color[4] >= 0 and o.color[4] <= 1); table.insert(draws, { text = t, color = o.color, y = y, x = x, align = o.align, size = o.size }); return 0, 0 end,
}
local UI = { hud = function(f) table.insert(huds, f) end, tick = function(_) end }
local function require(n) return if n == "ui_kit" then UI elseif n == "ui_kit_draw" then Draw else error(n) end
local setThere = false
local demoAsk, demoed, demoCalls = nil :: any, nil :: any, {} :: any
local drive, driven, overridden, auto, stopped, keys, unload = nil :: any, 0, false, false, 0, {} :: any, nil :: any
local trip, naming, named = nil :: any, nil :: any, nil :: any
local road, hudDraw, lineDraws, camera = nil :: any, nil :: any, {}, { 0, 0, 5 }
local os, debug, task, coroutine, io, loadstring, game, workspace, shared, script = nil      -- VISE has none of these, so the script may not use them
answers["0x42128CC45D5AE796"] = { "u64,u32->b", true }
local mapAsk: any = nil
local devSay = nil :: any
local way_, pace_ = nil :: any, nil :: any
local vise = { gameui = { texture_set = function(k) assert(k == "0x6D1CC0F2D54799BB"); return setThere end }, events = { on = function(n, f) if n == "gps_tools:popup" then handler = f elseif n == "gps_tools:road" then road = f elseif n == "gps_tools:trip" then trip = f elseif n == "gps_tools:demo" then demoAsk = f elseif n == "gps_tools:minimap" then mapAsk = f elseif n == "gps_tools:way" then way_ = f elseif n == "gps_tools:line" then line_ = f elseif n == "gps_tools:drive" then drive = f elseif n == "gps_tools:name" then naming = f elseif n == "gps_tools:dev" then devSay = f elseif n == "gps_tools:law" then lawSay = f else assert(n == "gps_tools:stops"); stops = f end; return 1 end, off = function() end, emit = function(n, p) if n == "gps_tools:pace" then pace_ = p; return elseif n == "gps_tools:named" then named = p; return elseif n == "gps_tools:shut" then return elseif n == "gps_tools:driven" then driven += 1; return elseif n == "gps_tools:demoed" then demoed = p; return end; assert(n == "gps_tools:player"); table.insert(told, p) end },
    ui = { on_hud = function(f) hudDraw = f end, viewport_size = function() return 1920, 1080 end,
        draw_line = function(...) local q = { ... }; assert(#q == 9); for _, v in q do assert(type(v) == "number" and v == v and math.abs(v) < 1e6) end; assert(q[8] > 0 and q[8] <= 1 and q[9] >= 1); table.insert(lineDraws, q) end },
    native = { call = function(n, sig, ...) if broken then error("no such native") end; 
        if n == "PLAYER::_SET_PLAYER_BEHAVIOUR_OVERRIDE_CAMERA" then assert(sig == "->"); overridden = true; return end
        if n == "PLAYER::_CLEAR_PLAYER_BEHAVIOUR_OVERRIDE_CAMERA" then assert(sig == "->"); overridden = false; return end
        if n == "PLAYER::_SET_PLAYER_AUTOPILOT_DISABLED" then local a, b = ...; assert(sig == "b,b->" and a == false and b == true and not overridden); stopped += 1; auto = false; return end
        if n == "PLAYER::_IS_PLAYER_IN_VEHICLE_USING_AUTO_DRIVE" then assert(sig == "->b"); return auto end
        if n == "PAD::IS_CONTROL_PRESSED" then local a, k = ...; assert(sig == "i32,u32->b" and a == 0); return keys[k] == true end
        if n == "GRAPHICS::GET_SCREEN_COORD_FROM_WORLD_COORD" and camera.on then          -- a camera that looks north
            local x, y, z, bx, by = ...
            local d = y - camera[2]
            if d < 0.5 then return false end
            buffer.writef32(bx, 0, 0.5 + (x - camera[1]) / d / (1920 / 1080)); buffer.writef32(by, 0, 0.5 - (z - camera[3]) / d)
            return true
        end
        demoCalls[n] = { ... }; local a = answers[n]; assert(a and a[1] == sig, n); if type(a[2]) == "function" then return a[2](...) end; return table.unpack(a, 2) end, handle_valid = function(h) return h ~= nil and h ~= 0 end },
    on_tick = function(f) onTick = f end, joaat = function(n) return n end, mm3_64 = function(n) return "0x" .. n end, on_unload = function(f) unload = f end, log = function(s) table.insert(logs, s) end }
do
--SCRIPT--
isRough = function() return street.rough end
STUCK = false      -- Yeet mode that only goes through others when it is really stuck
ROUGH = false      -- both ways are tested: popup.sh turns this on for the second run
function LAWTEST() LAW = { answers["PLAYER::GET_PLAYER_WANTED_LEVEL"], 2, 0 }      -- Dev mode: no wanted level, and hands off once the plugin stops saying so
    answers["PLAYER::GET_PLAYER_WANTED_LEVEL"] = { "h->i32", function() return LAW[2] end }; answers["PLAYER::CLEAR_PLAYER_WANTED_LEVEL"] = { "h->", function() LAW[2] = 0; LAW[3] += 1 end }
    for i = 1, 20 do onTick(0.1) end; assert(LAW[3] == 0, "stars, without Dev mode"); lawSay('"0"'); for i = 1, 10 do onTick(0.1) end; assert(LAW[3] == 1 and LAW[2] == 0, "stars, Dev mode")
    for i = 1, 40 do onTick(0.1) end; LAW[2] = 3; for i = 1, 20 do onTick(0.1) end; assert(LAW[3] == 1, "stars, Dev mode off again"); answers["PLAYER::GET_PLAYER_WANTED_LEVEL"], answers["PLAYER::CLEAR_PLAYER_WANTED_LEVEL"] = LAW[1], nil end
if ROUGH then devSay('"2"') end      -- Dev mode with Yeet mode; "0" after a label test puts it back
end
local function frame(dt) draws = {}; huds[2](dt); return #draws end
local function has(t) for _, d in draws do if d.text == t then return d end end return nil end
assert(frame(0.1) == 0)
handler('{"title":"GPS Tools: ON","c0":7.1,"c1":4.0,"l0":2224,"l1":2504,"h0":0,"h1":38,"t0":178,"t1":192}')
assert(frame(0.3) == 17)
local function active(t) local d = has(t) :: any; return d.color[1] == 255 end
local function bar() local b = nil; for _, d in draws do if d.bar then b = d.bar end end; return b end
for _, k in { "ON", "4.0", "2.5 km", "38%", "3:12" } do assert(active(k), k); local d = has(k) :: any; assert(d.y > bar() and d.y + d.size < bar() + 28, k) end
for _, k in { "OFF", "7.1", "2.2 km", "0%", "2:58", "Corners", "Highway" } do assert(not active(k), k) end
assert((has("ON") :: any).y < (has("OFF") :: any).y)
-- no two texts on a line run into each other
for _, d in draws do for _, e in draws do
    if d.text and e.text and d ~= e and d.y == e.y then
        local function span(q) local w = Draw.measure(q.text, q.size); return if q.align == "left" then q.x else q.x - w, if q.align == "left" then q.x + w else q.x end
        local a0, a1 = span(d); local b0, b1 = span(e); assert(a1 <= b0 or b1 <= a0, d.text .. " / " .. e.text)
    end
end end
handler('{"title":"GPS Tools: OFF, game\'s route","c0":4.0,"c1":7.1,"l0":2504,"l1":2224,"h0":38,"h1":0,"t0":192,"t1":178}')
assert(frame(0.1) == 17); local first, on = has("ON") :: any, has("4.0") :: any
assert(first.y == on.y and active("OFF") and active("7.1") and not active("4.0") and (has("7.1") :: any).y > bar())
assert(frame(6) == 0 and frame(0.1) == 0)
handler('{"title":"GPS Tools: OFF, game\'s route","note":"From the next route on: there is no waypoint"}')
assert(frame(0.3) == 3 and has("From the next route on: there is no waypoint"))
handler('{"title":"GPS Tools: ON","note":"From the next route on: a mission is active"}')
assert(frame(0.1) == 3 and has("GPS Tools disabled during missions") and has("Outside missions: ON"))
handler('{"title":"GPS Tools: OFF, game\'s route","note":"From the next route on: a mission is active"}')
assert(frame(0.1) == 3 and has("GPS Tools disabled during missions") and has("Outside missions: OFF"))
handler({ title = "GPS Tools: ON", c0 = 1, c1 = 2, l0 = 1, l1 = 1, h0 = 0, h1 = 0, t0 = 59.7, t1 = 59.7 }); assert(frame(0.1) == 17 and has("1:00") and active("2.0"))
handler('{"title":"GPS Tools: ON","c0":7.1,"c1":4.0,"l0":2224,"l1":2504,"h0":0,"h1":38,"t0":178,"t1":192,"via":2}'); assert(frame(0.1) == 17 and has("Detour: 2 markers") and not has("GPS Tools"))
handler('{"title":"GPS Tools: ON","c0":7.1,"c1":4.0,"l0":2224,"l1":2504,"h0":0,"h1":38,"t0":178,"t1":192,"via":1}'); assert(frame(0.1) == 17 and has("Detour: 1 marker"))
handler('{"title":"GPS Tools: ON","c0":7.1,"c1":4.0,"l0":2224,"l1":2504,"h0":0,"h1":38,"t0":178,"t1":192,"via":3,"stops":1}'); assert(frame(0.1) == 17 and has("Detour: 3 stops"))
handler({ title = "GPS Tools: ON", c0 = 1, c1 = 2, l0 = 1, l1 = 1, h0 = 0, h1 = 0, t0 = 59.7, t1 = 59.7, via = 0 }); assert(frame(0.1) == 17 and has("GPS Tools") and active("2.0"))
handler("nonsense"); handler(nil); handler('{"title":"y","c0":1}'); assert(frame(0.1) == 17)
onTick(0.02); assert(#told == 1 and told[1] == "-1201.08 356.54 1 2 0.90", told[1])
for _ = 1, 100 do onTick(0.02) end; assert(#told >= 8 and #told <= 10, #told)
broken = true; told = {}; for _ = 1, 100 do onTick(0.02) end; assert(#told == 0)
-- the list of stops: the player is at -1201, 357
local function listed(dt) draws = {}; huds[1](dt); return #draws end
assert(listed(0.1) == 0)
stops('{"mode":1,"s":"-1201,677,2;-1201,-1643,-3;0,0","since":-1.00}')
assert(listed(100) == 15 and listed(100) == 15, #draws)           -- always there: box, 3 of the title, 2 of the next one, 3 x 3
local dots = {}; for _, d in draws do if d.dot then table.insert(dots, d) end end      -- stop 1 was driven already: the others keep number and colour
assert(#dots == 3 and dots[1].dot == "circle" and dots[1].color[1] == 255 and dots[1].color[2] == 130 and dots[2].dot == "ring" and dots[2].color[1] == 240 and dots[3].color[1] == 34 and dots[1].top > bar() and dots[1].top + 12 < bar() + 25)
for _, k in { "Stop 2", "320 m" } do assert(active(k), k); local d = has(k) :: any; assert(d.y > bar() and d.y + d.size < bar() + 25, k) end
assert(active("ROUTE")); for _, k in { "2 stops to go", "Stop 3", "2.0 km", "End", "1.3 km" } do assert(not active(k), k) end
assert((has("Stop 2") :: any).y < (has("Stop 3") :: any).y and (has("Stop 3") :: any).y < (has("End") :: any).y)
local function inside() local b = draws[1]; assert(b.box and b.x + b.w == 1880 and b.top + b.h == 848 and b.top > 500)      -- the game's button hints begin at 864
   
    for _, d in draws do if d.text then local w = Draw.measure(d.text, d.size); local l = if d.align == "left" then d.x else d.x - w; assert(l > b.x and l + w < b.x + b.w and d.y > b.top and d.y + d.size < b.top + b.h, d.text) end end end
inside(); stops('{"mode":1,"s":"1,1;2,2;3,3;4,4;5,5;6,6;7,7;8,8;9,9","since":3.00}'); assert(listed(0.1) == 19 and has("Stop 3") and not has("Stop 4") and has("+5 more") and has("End") and has("8 stops to go")); inside()
stops('{"mode":1,"s":"-1201,677;0,0","since":3}'); assert(listed(0.1) == 12 and has("1 stop to go") and has("End") and not has("Stop 2"))
stops('{"mode":1,"s":"-1201,677","since":3}'); assert(listed(0.1) == 9 and has("last stop") and active("End") and active("320 m")); inside()
stops('{"mode":2,"s":"-1201,677;0,0","since":-1.00}'); assert(listed(0.1) == 0)                 -- the map was not opened yet
stops('{"mode":2,"s":"-1201,677;0,0","since":0.00}'); assert(listed(1) == 12 and listed(6) == 12 and listed(2) == 0 and listed(1) == 0)
stops('{"mode":2,"s":"-1201,677;0,0","since":7.00}'); assert(listed(0.5) == 12 and listed(1) == 0)      -- told again: does not start over
stops('{"mode":1,"s":"-1201,677,1;5,5,-2;6,6,3;0,0","names":"Calle Paraíso|A very long name of a shop in the South - Port Gellhorn||Omega Pkwy","since":-1.00}'); assert(listed(0.1) == 18); inside()
for _, k in { "1. Calle Paraíso", "Stop 3", "Omega Pkwy" } do assert(has(k), k) end; assert(not has("End") and not has("End: Omega Pkwy"))
for _, d in draws do if d.text and d.align == "left" then assert(d.x + Draw.measure(d.text, d.size) <= 1880 - 70, d.text); if string.sub(d.text, 1, 2) == "2." then assert(string.sub(d.text, -3) == "...") end end end
stops('{"mode":1,"s":"-1201,677,1;0,0","names":"íííííííííííííííííííííííííííííííííííííííííííííííííííííííííííí|","since":-1.00}'); assert(listed(0.1) == 12 and has("End"))
for _, d in draws do if d.text then assert(utf8.len(d.text), d.text) end end
stops('{"mode":1,"s":"1,1,1;5,5,-2;6,6,3;0,0","names":"|||","colours":"FFD22E|FF74A6|zz|77D777","since":-1.00}'); assert(listed(0.1) == 18)
dots = {}; for _, d in draws do if d.dot then table.insert(dots, d) end end      -- the colours of the icons, the usual one when there is none
assert(#dots == 4 and dots[1].color[2] == 210 and dots[2].color[1] == 255 and dots[2].color[2] == 116 and dots[2].color[3] == 166 and dots[3].color[1] == 240 and dots[4].color[1] == 119 and dots[4].color[2] == 215)
-- the whole trip in place of the number of stops, as long as the plugin keeps saying it
stops('{"mode":1,"s":"-1201,677,1;0,0","since":-1.00}'); trip('"over 12.4 km"'); listed(0.1); assert(has("over 12.4 km") and not has("1 stop to go")); trip('"12.4 km, about 14 min"'); listed(0.1); assert(has("12.4 km, about 14 min")); inside()
for _, d in draws do if d.text == "12.4 km, about 14 min" then assert(d.x - Draw.measure(d.text, d.size) > draws[1].x + 10 + Draw.measure("ROUTE", 11)) end end
listed(4); assert(has("1 stop to go")); trip(nil); listed(0.1); assert(has("1 stop to go"))
-- a name for a saved route
naming('"Old"'); draws = {}; huds[2](0.3); assert(has("This version of VISE has no keyboard to type a name with")); huds[2](9)
local asked: any = nil; (UI :: any).keyboard = function(o) return { open = function() asked = o end } end
naming('"Old"'); assert(asked and asked.max == 32 and named == nil); asked.on_done("My round"); assert(named == "My round"); asked.on_cancel(); assert(named == "")
stops('{"mode":0,"s":"","since":1}'); assert(listed(0.1) == 0); stops("nonsense"); stops(nil); assert(listed(0.1) == 0)
-- the pins in the world: the player is at -1201, 357
broken = false; local seen: any = {}
answers["CAMERA::GET_GAMEPLAY_CAM_ROT"] = { "i32->v3", 0, 0, 0 }
local plain = vise.native.call
vise.native.call = function(n, sig, ...)
    if n ~= "GRAPHICS::GET_SCREEN_COORD_FROM_WORLD_COORD" then return plain(n, sig, ...) end
    assert(sig == "v3,buf,buf->b"); if broken then error("no such native") end
    local x, y, z, bx, by = ...; table.insert(seen, { x, y, z }); local s = answers[x]; if not s then return false end
    buffer.writef32(bx, 0, s[1]); buffer.writef32(by, 0, s[2]); return true
end
local function pins() draws = {}; seen = {}; huds[3](0.02); local c = 0; for _, d in draws do if d.dot then c += 1 end end; return c end
stops('{"mode":1,"s":"-1000,677,1;500,5,-2;0,0","since":-1.00}'); assert(pins() == 0 and #seen == 0)      -- an older plugin, or switched off
answers[-1000] = { 0.5, 0.4 }; answers[500] = { 0.25, 0.5 }; answers[0] = { 0.999, 0.001 }
-- the icons of the map: a dot until the game has the pictures, and for a stop that is on none
local withIcons = '{"mode":1,"s":"1,1,1;5,5,-2;0,0","names":"||","colours":"||","icons":"|B634C66C111111FFDAD5|6A1DF6AB11111177D777","since":-1.00}'
local function count(k) local n = 0; for _, d in draws do if d[k] then n += 1 end end; return n end
stops(withIcons); listed(0.1); assert(count("dot") == 3 and count("icon") == 0); local before = #logs; setThere = true; listed(0.1); assert(count("icon") == 0); listed(1); assert(count("icon") == 2 and count("dot") == 1)
local shown = {}; for _, d in draws do if d.icon then table.insert(shown, d) end end
assert(shown[1].color[1] == 17 and shown[1].x > draws[1].x and Draw.GAME_PICTURES["gps_tools_B634C66C"].hash == 0xB634C66C and shown[2].top - shown[1].top == 23)
assert(#logs == before)      -- not in Dev mode: nothing written down
stops('{"mode":1,"dev":1,"s":"1,1,-1;0,0","names":"|","colours":"|","icons":"65FAEDAD111111FFDAD5|","since":-1.00}'); listed(0.1); listed(2); assert(#logs > before)
stops('{"mode":1,"s":"1,1,-1;0,0","names":"|","colours":"|","icons":"zz|B634C66C11","since":-1.00}'); listed(0.1); assert(count("dot") == 2 and count("icon") == 0)      -- nonsense
stops('{"mode":0,"s":"-1000,677,1;500,5,-2;0,0","names":"||","colours":"FFD22E|FF74A6|","since":-1.00,"heights":"12|-3|40","held":0}')
assert(listed(0.1) == 0 and pins() == 7 and #seen == 3 and seen[3][3] == 16 and seen[2][3] == 1 and seen[1][3] == 44)      -- also without the list
local t: any = has("380 m"); assert(t and t.x == 960 and t.y > 432 and has("1") and has("2") and not has("1.7 km"))
local last: any = nil; for _, d in draws do if d.dot then last = d end end; assert(last.x == 950.5 and math.abs(last.top - 422.5) < 0.01 and last.color[1] == 255 and last.color[2] == 210)      -- on its place, and drawn last
assert(draws[1].x >= 0 and draws[1].top >= 0 and draws[1].x + draws[1].h <= 1920)      -- in the corner: whole on the screen
answers[-1000] = nil; assert(pins() == 7); t = has("380 m"); assert(t.x > 1800 and t.y > 540 and t.y < 600)      -- out of view, to the east
answers["CAMERA::GET_GAMEPLAY_CAM_ROT"] = { "i32->v3", 0, 0, math.pi }; pins(); assert((has("380 m") :: any).x < 100)          -- looking south it is on the left
answers[500] = nil; assert(pins() == 5); answers[0] = { 0 / 0, 0.5 }; assert(pins() == 2)      -- only the next one waits at the side
answers["CAMERA::GET_GAMEPLAY_CAM_ROT"] = { "i32->v3", 0, 0, 0 }; answers[-1000] = { 0.5, 0.4 }; answers[500] = { 0.25, 0.5 }; answers[0] = { 0.7, 0.5 }      -- a stop on an icon has that icon as its pin, in three sizes
for size, want in { [0] = 18, 23, 29 } do
    stops('{"mode":0,"s":"-1000,677,-1;500,5,2;0,0","names":"||","colours":"||","icons":"B634C66C111111FFDAD5||6A1DF6AB11111177D777","since":-1.00,"size":' .. size .. ',"heights":"12|-3|40","held":0}')
    assert(pins() == 2 and count("icon") == 2 and has("2") and not has("1") and count("text") == 2)      -- the dot with its rim, and the two icons
    local next_: any = nil; for _, d in draws do if d.icon then next_ = d end end
    assert(next_.h == want and math.abs(next_.x + next_.h / 2 - 960) < 0.01 and math.abs(next_.top + next_.h / 2 - 432) < 0.01, next_.h); local far: any = has("380 m"); assert(far.size == 11 + 2 * size and far.y > next_.top + next_.h)
end
answers[-1000] = nil; answers[500] = nil; answers[0] = { 0 / 0, 0.5 }
stops('{"mode":1,"s":"-1000,677,1;0,0","since":-1.00,"heights":"12|40","held":1}'); assert(pins() == 0 and listed(0.1) == 12)      -- the game shows its own
stops('{"mode":1,"s":"-1201,360,1;0,0","since":-1.00,"heights":"12|40","held":0}'); assert(pins() == 0)                      -- as good as there
stops('{"mode":1,"s":"-1000,677,1;0,0","since":-1.00,"heights":"12","held":0}'); assert(pins() == 0)
stops('{"mode":1,"s":"-1000,677,1;0,0","since":-1.00,"heights":"12|40","held":0}'); broken = true; assert(pins() == 0); broken = false
stops('{"mode":0,"s":"","since":1}'); assert(pins() == 0)
-- auto drive
broken = false; answers["PED::IS_PED_IN_ANY_VEHICLE"][2] = true
local how = '"1"'
local function drives(seconds, heard) local was = driven; for _ = 1, seconds * 10 do if heard and driven == was then drive(how) end; onTick(0.1) end end      -- the plugin stops asking once it is told
local function says(t) draws = {}; huds[2](0.3); assert(has(t), t); huds[2](9) end
drive('"0"'); drives(1); assert(driven == 0 and stopped == 0 and not overridden)                 -- nothing was on: nothing is touched
drive('"1"'); assert(overridden); auto = true; drives(1, true); says("On. Steer or hold the brake to take over"); assert(has(if isRough() then "Yeet mode" else "Auto drive"), "the title says how it drives"); onTick(60); drives(30, true); assert(overridden and driven == 0)      -- the map was open for a minute
auto = false; drives(2, true); auto = true; drives(2, true); assert(overridden)                  -- a new route: it waits a moment
drive('"0"'); assert(not overridden and stopped == 1 and driven == 1); says("Off")
driven, stopped = 0, 0; drive('"1"'); auto = true; drives(1, true); handler('{"title":"Arrived","note":"5.0 km in 6 min, 3 stops"}'); drive('"0"'); assert(not overridden and driven == 1); says("5.0 km in 6 min, 3 stops"); driven, stopped = 1, 1      -- arrived: how far it was stays, not that auto drive is off
for i, k in { "input_veh_brake", "input_veh_car_brake", "input_veh_handbrake", "input_veh_car_handbrake", "input_veh_exit", "input_veh_move_left_only", "input_veh_move_right_only" } do
    drive('"1"'); auto = true; keys[k] = true; drives(0.5, true); assert(overridden, k); drives(1.5, true); keys[k] = nil; drive('"0"'); assert(not overridden and driven == 1 + i, k); says("Off, you drive")
end
drive('"1"'); auto = true; drives(2, true); for _ = 1, 5 do keys["input_veh_brake"] = true; drives(0.4, true); keys["input_veh_brake"] = nil; drives(0.2, true) end; assert(overridden); drive('"0"')      -- taps on the brake: the game's own slower
do      -- the car cannot break while auto drive is on, and is as before after it
    local soft, burst, dents, sets = true, true, true, 0
    answers["ENTITY::GET_ENTITY_CAN_BE_DAMAGED"] = { "h->b", function() return soft end }; answers["VEHICLE::GET_VEHICLE_TYRES_CAN_BURST"] = { "h->b", function() return burst end }
    answers["ENTITY::SET_ENTITY_INVINCIBLE"] = { "h,b,b->", function(_, on) sets += 1; soft = not on end }; answers["VEHICLE::SET_VEHICLE_TYRES_CAN_BURST"] = { "h,b->", function(_, on) burst = on end }; answers["VEHICLE::SET_VEHICLE_CAN_BE_VISIBLY_DAMAGED"] = { "h,b->", function(_, on) dents = on end }
    local wasCar = answers["PED::GET_VEHICLE_PED_IS_USING"]; answers["PED::GET_VEHICLE_PED_IS_USING"] = { "h,b->h", function() return "mine" end }
    auto = false; drive('"1"'); drives(1, true); assert(soft and sets == 0, "not before it drives")
    auto = true; drives(1, true); assert(not soft and not burst and not dents and sets == 1, "unbreakable while it drives"); drives(2, true); assert(sets == 1, "said once")
    drive('"0"'); drives(8); assert(soft and burst and dents and sets == 2, "as before after it")
    drive('"1"'); auto = true; drives(1, true); assert(not soft); keys.input_veh_handbrake = true; drives(2, true); keys.input_veh_handbrake = nil; drive('"0"'); onTick(0.1); assert(soft and burst and dents, "the player takes over")
    soft, sets = false, 0; drive('"1"'); auto = true; drives(1, true); drive('"0"'); drives(8); assert(sets == 0 and not soft, "another mod did that: left alone"); soft = true
    answers["PED::GET_VEHICLE_PED_IS_USING"] = wasCar
end
driven, stopped = 0, 0; drive('"1"'); auto = true; drives(3); assert(not overridden and driven == 1 and stopped == 1)      -- the plugin is gone
drive('"1"'); drives(5, true); assert(overridden); says("Drive a few metres on the road, then it takes over"); for _ = 1, 260 do if overridden then drives(0.1, true) end end; assert(not overridden and driven == 2); says("Not possible with this vehicle or here")
do      -- the player drives a little, with everything that takes: it takes over, and then leaves time to let go
    local was, off = driven, stopped; auto = false; drive('"1"'); drives(6, true); keys["input_veh_move_left_only"], keys["input_veh_brake"] = true, true; drives(5, true); assert(overridden); auto = true; drives(2, true); assert(overridden)
    keys["input_veh_move_left_only"], keys["input_veh_brake"] = nil, nil; drives(3, true); assert(overridden); keys["input_veh_move_left_only"] = true; drives(0.3, true); assert(not overridden); keys["input_veh_move_left_only"] = nil; driven, stopped = was, off
end
drive('"1"'); auto = true; drives(1, true); answers["PED::IS_PED_IN_ANY_VEHICLE"][2] = false; onTick(0.1); assert(not overridden and driven == 3); says("Off, you left the car")
drive('"1"'); assert(not overridden and driven == 4 and stopped == 3); says("Get in a car first, then choose it on the map again")
answers["PED::IS_PED_IN_ANY_VEHICLE"][2] = true; drive('"1"'); assert(overridden); unload(); assert(not overridden and stopped == 4)      -- nothing stays on
-- the demo run's car
do
    local here = false; local car: any = nil; local loaded = false; local makes = 1; local near, roads = 40, 0      -- how far the game sees a road
    answers["PED::IS_PED_IN_ANY_VEHICLE"] = { "h,b,b,b->b", function() return here end }
    answers["PATH::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING"] = { "v3,buf,buf,i32->b", function(x, y, z, at, turn, n) roads += 1; if math.sqrt((x + 1190) ^ 2 + (y - 360) ^ 2) > near then return false end; buffer.writef32(at, 0, -1190); buffer.writef32(at, 4, 360); buffer.writef32(at, 8, 2); buffer.writef32(turn, 0, 0); return true end }
    answers["STREAMING::IS_MODEL_VALID"] = { "u64->b", function(h) return h == "0xsultan" end }
    answers["STREAMING::REQUEST_MODEL"] = { "u64->" }; answers["STREAMING::HAS_MODEL_LOADED"] = { "u64->b", function() return loaded end }; answers["STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED"] = { "u64->" }
    answers["VEHICLE::GET_CLOSEST_VEHICLE"] = { "v3,f32,u64,i32->h", function() return car end }
    answers["VISE::_CREATE_VEHICLE"] = { "u64,v3,f32->i32", function() if makes == 1 then car = "car2" end; return makes end }
    answers["PED::SET_PED_INTO_VEHICLE"] = { "h,h,i32->", function(p, c, seat) assert(p == "ped" and c == "car2" and seat == -1); here = true end }
    local function pass(s) for _ = 1, s * 10 do onTick(0.1) end end
    demoCalls = {}; pass(3); assert(not demoCalls["VISE::_CREATE_VEHICLE"] and demoed == nil)      -- never by itself
    demoAsk('"x"'); pass(1); assert(demoed == nil); car = "car1"      -- a sultan that is there already
    demoAsk('"car"'); pass(3); assert(demoed == nil and not demoCalls["VISE::_CREATE_VEHICLE"]); loaded = true; pass(2); assert(demoed == "ok" and here)
    local c = demoCalls["VISE::_CREATE_VEHICLE"]; assert(c[1] == "0xsultan" and c[2] == -1187.5 and c[3] == 360 and c[4] == 2.5 and c[5] == 0 and demoCalls["STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED"][1] == "0xsultan")
    demoed = nil; demoAsk('"car"'); assert(demoed == "ok")      -- in a car already
    here, car, demoed, makes = false, nil, nil, 0; demoAsk('"car"'); pass(12); assert(demoed == "the game refused the car (0)"); demoed = nil; makes = 1; loaded = false; demoAsk('"car"'); pass(14); assert(demoed == "the car did not load")
    loaded, demoed = true, nil; answers["VISE::_CREATE_VEHICLE"][2] = function() return 1 end; demoAsk('"car"'); pass(9); assert(demoed == "the car did not appear"); demoed = nil
    for _, away in { 0, 39, 55, 100, 140 } do      -- 55: as it was in the game
        for turn = 0, 5 do
            here, car, demoed, roads = false, nil, nil, 0; answers["ENTITY::GET_ENTITY_COORDS"] = { "h,b->v3", -1190 + math.cos(turn) * away, 360 + math.sin(turn) * away, 0 }; answers["VISE::_CREATE_VEHICLE"][2] = function() car = "car2"; return 1 end
            demoAsk('"car"'); pass(3); assert(demoed == "ok" and here and roads < 110, away)
        end
    end
    here, car, demoed = false, nil, nil; answers["ENTITY::GET_ENTITY_COORDS"] = { "h,b->v3", 5000, 5000, 0 }; demoAsk('"car"'); pass(1); assert(demoed == "no road within 150 m")
    -- fast, and a jump
    here, overridden, auto = true, false, false; local speeds, puts_, busy = 0, {} :: any, {} :: any
    answers["PED::IS_PED_IN_ANY_VEHICLE"] = { "h,b,b,b->b", function() return here end }; answers["PED::GET_VEHICLE_PED_IS_USING"] = { "h,b->h", function() return "mine" end }
    answers["TASK::SET_DRIVE_TASK_CRUISE_SPEED"] = { "h,f32->", function(p, v) assert(p == "ped" and v == 30); speeds += 1 end }
    drive('"1"'); auto = true; drives(2, true); assert(speeds == 0); demoAsk('"fast"'); drives(2, true); assert(speeds >= 8 and speeds <= 12, speeds); demoAsk('"slow"'); speeds = 0; drives(1, true); assert(speeds == 0)
    drive('"0"'); auto = false; demoAsk('"fast"'); drive('"1"'); drives(20, true); assert(overridden); auto = true; drives(1, true); auto = false; drives(15, true); assert(overridden); auto = true; drives(1, true); assert(overridden); drive('"0"')      -- the game may take its time to begin
    auto = false; demoAsk('"fast"'); drive('"1"'); drives(32, true); assert(not overridden); auto = true; drive('"1"')
    demoAsk('"fast"'); drives(1, true); drive('"0"'); speeds = 0; drive('"1"'); drives(1, true); assert(speeds == 0); drive('"0"')      -- only for that drive
    answers["STREAMING::REQUEST_COLLISION_AT_COORD"] = { "v3->" }; answers["VEHICLE::GET_CLOSEST_VEHICLE"] = { "v3,f32,u64,i32->h", function(x) return busy[x] end }
    answers["ENTITY::SET_ENTITY_COORDS_NO_OFFSET"] = { "h,v3,b,b,b,f32->", function(c, x, y, z) assert(c == "mine"); table.insert(puts_, x) end }; answers["ENTITY::SET_ENTITY_HEADING"] = { "h,f32->" }; answers["VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY"] = { "h,b,i32,b->b", true }; answers["VEHICLE::SET_VEHICLE_FORWARD_SPEED"] = { "h,f32,b->" }
    local two = '"jump 100.00 -20.50 3.25 -1.570 93.00 -20.50 3.20 -1.570"'
    demoAsk(two); assert(#puts_ == 1 and puts_[1] == 100 and demoCalls["ENTITY::SET_ENTITY_HEADING"][2] == -1.57); busy[100] = "other"; demoAsk(two); assert(puts_[2] == 93); busy[93] = "other"; demoAsk(two); assert(puts_[3] == 100); busy = { [100] = "mine" }; demoAsk(two); assert(puts_[4] == 100)
    local pushed = 0; answers["VEHICLE::SET_VEHICLE_FORWARD_SPEED"][2] = function(c, v) pushed += 1; assert(v == 4) end; demoAsk('"roll"'); assert(pushed == 0)
    auto = false; demoAsk('"real"'); drive('"1"'); draws = {}; drives(5, true); huds[2](0.3); assert(not has("Drive a few metres on the road, then it takes over")); demoAsk('"roll"'); assert(pushed == 1); auto = true; speeds = 0; drives(1, true); demoAsk('"roll"'); assert(pushed == 1 and speeds == 0); drive('"0"')
    demoAsk('"jump x y z h"'); demoAsk('"jump "'); here = false; demoAsk(two); assert(#puts_ == 4)
    -- fast auto drive, and what it does when it stands still
    here, auto = true, false; local quick, style, plans, backs, wants = 0, {} :: any, 0, 0, 40
    answers["TASK::SET_DRIVE_TASK_CRUISE_SPEED"] = { "h,f32->", function(p, v) assert(p == "ped" and v == wants); quick += 1 end }
    answers["TASK::SET_DRIVE_TASK_DRIVING_STYLE"] = { "h,u32->", function(p, v) assert(p == "ped"); table.insert(style, v) end }
    answers["TASK::_REQUEST_DRIVE_TASK_REPLAN"] = { "h->", function(p) assert(p == "ped"); plans += 1 end }
    answers["VEHICLE::SET_VEHICLE_FORWARD_SPEED"][2] = function(c, v) backs += 1; assert(c == "mine" and v == -4) end
    demoAsk('"back"'); assert(plans == 0 and backs == 0)                    -- not driving
    how = '"2 200"'; drives(1, true); assert(quick == 0 and #style == 0); auto = true
    drives(2, true); assert(quick == 0 and #style == 0)      -- the plugin does that
    demoAsk('"back"'); assert(backs == 0)                     -- not known what is behind: stays
    local behind = -5; local cars_, made = { "mine", "other" }, 0
    answers["ITEMSETS::CREATE_ITEMSET"] = { "b->i32", function() made += 1; return 7 end }; answers["ITEMSETS::DESTROY_ITEMSET"] = { "i32->", function(s) assert(s == 7); made -= 1 end }
    answers["ENTITY::_GET_ENTITIES_NEAR_POINT"] = { "v3,f32,i32,i32->i32", 2 }; answers["ITEMSETS::GET_ITEMSET_SIZE"] = { "i32->i32", 2 }; answers["ITEMSETS::GET_INDEXED_ITEM_IN_ITEMSET"] = { "i32,i32->i32", function(i) return i + 1 end }
    answers["MISC::_GET_VEHICLE_FROM_INDEXED_ITEM"] = { "i32->h", function(i) return cars_[i] end }; local oldAt, oldSpeed = answers["ENTITY::GET_ENTITY_COORDS"], answers["ENTITY::GET_ENTITY_SPEED"]
    answers["ENTITY::GET_ENTITY_COORDS"] = { "h,b->v3", function(h) if h == "other" then return 0, behind, 0 end return 0, 0, 0 end }; answers["ENTITY::GET_ENTITY_FORWARD_VECTOR"] = { "h->v3", function() return 0, 1, 0 end }; answers["ENTITY::GET_ENTITY_SPEED"] = { "h->f32", 0 }
    demoAsk('"back"'); assert(backs == 0 and made == 0)       -- a car close behind: into it makes its driver come after you
    behind = -20
    demoAsk('"back"'); assert(plans == 0 and backs == 1 and made == 0)      -- a new plan would leave out the stops
    do      -- overtaking
        local mx, my, orders, cleared, road, others, v = 0, 0, {} :: any, 0, "left" :: any, {} :: any, 0
        local people = {} :: any; answers["MISC::_GET_PED_FROM_INDEXED_ITEM"] = { "i32->h", function(i) return people[i] end }; local kind = 2
        answers["ENTITY::_GET_ENTITIES_NEAR_POINT"][2] = function(x, y, z, far, set, k) kind = k; return 2 end
        answers["ITEMSETS::GET_ITEMSET_SIZE"][2] = function() return if kind == 1 then #people else #others end; answers["MISC::_GET_VEHICLE_FROM_INDEXED_ITEM"][2] = function(i) return others[i] end
        answers["ENTITY::GET_ENTITY_COORDS"][2] = function(h) if type(h) == "table" then return h.x, h.y, 0 end return mx, my, 0 end
        answers["ENTITY::GET_ENTITY_FORWARD_VECTOR"][2] = function(h) if type(h) == "table" and h.cross then return h.cross, 0, 0 end return 0, if type(h) == "table" and h.back then -1 else 1, 0 end
        answers["ENTITY::GET_ENTITY_SPEED"][2] = function(h) return if type(h) == "table" then h.v or 0 else v end
        local size = 2.4; answers["ENTITY::GET_ENTITY_MODEL"] = { "h->u64", function(h) return if type(h) == "table" then "other" else "mine" end }
        answers["MISC::GET_MODEL_DIMENSIONS"] = { "u64,buf,buf->", function(m, a, b) local s = if m == "other" then size else 2.4; buffer.writef32(a, 4, -s); buffer.writef32(b, 4, s) end }
        answers["PATH::IS_POINT_ON_ROAD"] = { "v3->b", function(x) return road == true or (type(road) == "number" and x < road) or (road == "right" and x >= 0) or (road == "left" and x <= 0) end }
        answers["TASK::TASK_VEHICLE_DRIVE_STRAIGHT_TO_POINT"] = { "h,h,v3,f32,f32,u32,b->", function(p, c, x, y, z, s) assert(p == "ped" and c == "mine"); table.insert(orders, { x, y, s }) end }
        answers["TASK::CLEAR_PED_TASKS"] = { "h->", function(p) assert(p == "ped"); cleared += 1 end }
        answers["VEHICLE::SET_VEHICLE_FORWARD_SPEED"][2] = function(c, s) assert(s == -3 or s == 0); if s == -3 then my -= 0.1 end end
        drives(2, true); assert(#orders == 0)                                                     -- nobody in front
        others = { { x = 0, y = 12 } }; how = '"1"'; drives(3, true); assert(#orders == 0)          -- calm waits
        how = '"2 30"'; drives(3, true); assert(#orders == 0)       -- the route turns soon
        how = '"2 200"'; drives(1.5, true); assert(#orders == 1 and orders[1][1] < -5 and cleared == 0)      -- to the left
        mx, my = -2.5, 8; drives(0.3, true); assert(#orders == 1); mx = -3.6; drives(0.3, true); assert(#orders == 2 and math.abs(orders[2][1] + 3.6) < 0.1)  -- straight on beside it
        mx, my = -3.6, 30; drives(0.5, true); assert(#orders == 3 and orders[3][1] > 5 and cleared == 0)  -- back in
        mx, my = -0.8, 45; others = {}; drives(0.5, true); assert(cleared == 1 and overridden and made == 0)      -- and the game drives again
        others = { { x = 0, y = 57 }, { x = -3.6, y = 118, back = true, v = 15 } }; mx = 0; road = "left"; drives(4, true); assert(#orders == 3)      -- one comes towards us
        road = "right"; drives(1.5, true); assert(#orders == 4 and orders[4][1] > 5)               -- then past it on the other side
        demoAsk('"back"'); drives(3, true); assert(cleared == 2)                                  -- did not move: given up
        road = false; drives(8, true); assert(#orders == 4)                                       -- no lane beside it
        size = 5; others = { { x = 0, y = my + 8.5 }, { x = 0, y = my - 7 } }; road = true; drives(6, true); assert(#orders == 4); size = 2.4      -- right behind a truck and one behind us: no room to turn
        others = { { x = 0, y = 51 } }; road = true; local at_ = my; drives(1.6, true); assert(my < at_ - 0.5)       -- close behind it: a bit back first
        drives(1.2, true); assert(#orders == 5); drive('"0"'); drives(1, false); assert(cleared == 3)      -- switched off half way: our order goes too
        road = "left"
        auto = true; how = '"2 200"'; others = {}; drives(3, true)      -- from a distance, at speed, and past the next one too
        mx, my, v, orders, cleared = 0, 100, 18, {}, 0; others = { { x = 0, y = 135, v = 4 } }; drives(1, true); assert(#orders == 1 and orders[1][2] > my + 40, "from afar")
        mx, my = -3.6, 130; drives(0.3, true); assert(#orders == 2)
        others = { { x = 0, y = 135, v = 0 }, { x = 0, y = 158, v = 0 } }; mx, my = -3.6, 152; drives(0.6, true); assert(cleared == 0 and orders[#orders][1] < -3, "stays out")
        others = { { x = 0, y = 135, v = 0 }, { x = 0, y = 158, v = 0 } }; my = 176; drives(0.6, true); assert(orders[#orders][1] > 5, "back in")
        mx, my = -0.5, 190; drives(0.6, true); assert(cleared == 1)
        mx, my, orders = 0, 250, {}; v = 12; others = { { x = 0, y = 256, v = 8 } }; drives(3, true); assert(#orders == 0); v = 18      -- too close behind to turn out while driving
        v = 3; others = { { x = 0, y = 257, v = 3 } }; drives(3, true); assert(#orders == 0); v = 18      -- nor while it still crawls
        -- somebody comes round the corner while we are beside a car: brake, then in behind it
        mx, my, orders, cleared = 0, 300, {}, 0; others = { { x = 0, y = 335, v = 4 } }; drives(2.5, true); assert(#orders == 1); mx, my = -3.6, 328; drives(0.3, true); local slowly = 0
        answers["TASK::TASK_VEHICLE_DRIVE_STRAIGHT_TO_POINT"][2] = function(p, c, x, y, z, s) table.insert(orders, { x, y, s }); if s == 3 then slowly += 1 end end
        others = { { x = 0, y = 335, v = 4 }, { x = -3.6, y = 380, back = true, v = 15 } }; drives(0.5, true); assert(slowly > 0 and cleared == 0)
        v = 4; others[1].y = 340; drives(0.5, true); assert(orders[#orders][1] > 5); mx = -0.5; drives(0.6, true); assert(cleared == 1); v = 0; others = {}
        -- it hits something beside the car it passes: not on and on against it
        auto = true; mx, my, orders, cleared, v = 0, 400, {}, 0, 18; road = "left"; how = '"2 200"'; others = { { x = 0, y = 435, v = 4 } }; people = {}; drives(1.5, true); assert(#orders == 1); mx, my = -3.6, 428; drives(2, true); v = 0; others = {}; drives(3.5, true); assert(cleared == 1, "pushing on")
        drives(5, true)
        -- creeping over a crossing with nobody there: through it ourselves; not with somebody on foot or a car across, and not when a turn comes
        local inCar_ = answers["PED::IS_PED_IN_ANY_VEHICLE"]; local wasIn = inCar_[2]; inCar_[2] = function(p) if type(p) == "table" then return false end if type(wasIn) == "function" then return wasIn(p) end return wasIn end
        auto = true; road = "left"; mx, my, orders, cleared, v, others = 0, 500, {}, 0, 2, {}; people = { { x = 1, y = 510 } }; drives(4, true); assert(#orders == 0, "somebody on foot")
        people = { { x = 9, y = 510 } }; how = '"2 20"'; drives(4, true); assert(#orders == 0, "a turn")
        how = '"2 200"'; drives(4, true); assert(#orders == 0, "off the road"); road = true; drives(2.5, true); assert(#orders == 1 and orders[1][1] == 0 and orders[1][2] > 570 and orders[1][3] == 14 and cleared == 0, "through")
        my = 545; v = 12; drives(0.6, true); assert(cleared == 1 and overridden and made == 0, "and the game drives again")
        v = 2; drives(2.5, true); assert(#orders == 2); people = { { x = 0, y = 552 } }; drives(0.6, true); assert(cleared == 2, "somebody steps out"); people = {}; road = "left"
        -- a free lane on the right comes before the oncoming one; a strip that is too narrow does not count
        mx, my, orders, v, how = 0, 700, {}, 18, '"2 200"'; road = true; others = { { x = 0, y = 735, v = 4 } }; drives(1.5, true); assert(#orders == 1 and orders[1][1] > 1, "on the right")
        auto = true; drive('"0"'); v = 0; drives(3, false); others = {}; auto = true; drives(1, true); orders = {}; v = 18; road = 4.5 :: any; others = { { x = 0, y = my + 35, v = 4 } }; drives(2.5, true); assert(#orders == 1 and orders[1][1] < -1, "too narrow")
        auto = true; drive('"0"'); v = 0; drives(3, false); others = {}; road = "left"; auto = true
        -- a queue at the lights before a turn: 8 m from the last car, then the lane on the side of the turn, up to the corner
        do local held = {} :: any; answers["VEHICLE::BRING_VEHICLE_TO_HALT"] = { "h,f32,i32,b,b->", function(c, far) assert(c == "mine"); table.insert(held, far) end }; answers["VEHICLE::STOP_BRINGING_VEHICLE_TO_HALT"] = { "h->", function() end }
            mx, my, orders, cleared, v, people = 0, 800, {}, 0, 8, {}; road = "left"; how = '"2 24 -1"'; others = { { x = 0, y = 820 } }; drives(1.5, true)
            assert(#held > 0 and math.abs(held[1] - (20 - 4.8 - 8)) < 0.1, "8 m"); assert(#orders == 0, "no lane on that side")
            held = {}; my, v = 806, 6; others = { { x = 0, y = 820, v = 4 } }; drives(0.5, true); assert(#held > 0, "both braking"); held = {}; v = 0; others[1].v = 2; my = 812; drives(0.6, true); assert(#held > 0, "it goes first"); others = { { x = 0, y = 820 } }
            how = '"2 30 -1"'; my, v, road = 807, 0, "right"; drives(2, true); assert(#orders == 1 and orders[1][1] > 1, "the lane of the turn"); mx, my, v = 3.6, 822, 8; drives(0.4, true); assert(cleared == 0)
            my = 836; drives(0.6, true); assert(cleared == 1 and #orders >= 2 and overridden, "and the game takes the turn"); others = {}; v = 0; how = '"2 200"'; road = "left"; auto = true; drive('"0"'); drives(3, false); auto = true
        end
        -- a red light: past the whole queue over the other lane and on; not when one crosses just then; and a turn away from that lane, in front of the first car
        answers["VEHICLE::BRING_VEHICLE_TO_HALT"] = { "h,f32,i32,b,b->", function() end }; answers["VEHICLE::STOP_BRINGING_VEHICLE_TO_HALT"] = { "h->", function() end }
        auto = true; mx, my, orders, cleared, v, people = 0, 900, {}, 0, 0, {}; road = "left"; how = '"2 200"'; others = { { x = 0, y = 913 }, { x = 0, y = 920 }, { x = 24, y = 940, cross = -1, v = 6 } }; drives(1.5, true); assert(#orders == 0, "one crosses")
        others[3] = nil; drives(1, true); assert(#orders == 1 and orders[1][1] < -1, "past the queue"); mx, my, v, others = 0, 960, 5, {}; drives(6, true); orders = {}
        mx, my, v, how = 0, 1000, 0, '"2 22 -1"'; others = { { x = 0, y = 1013 }, { x = 0, y = 1019 } }; drives(6, true); assert(#orders == 0, "no room to turn in front of it")
        how = '"2 34 -1"'; drives(1.5, true); assert(#orders == 1 and orders[1][1] < -1, "round in front of it"); mx, my, v, others = 0, 1080, 5, {}; drives(6, true); how = '"2 200"'; v = 0
        auto = true; drive('"0"'); drives(3, false); auto = true
        -- a painted island beside us and the empty lane beyond it: over it; not over a kerb, and not into a barrier
        do local kerb, wall = 0, false
            answers["MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD"] = { "v3,buf,buf->b", function(x, y, z, out) buffer.writef32(out, 0, if x < -1.5 and x > -5 then kerb else 0); return true end }
            answers["SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE"] = { "v3,v3,i32,h,i32->i32", function(x1, y1, z1, x2, y2, z2, what, own) assert(what == 17 and own == "mine"); return 9 end }
            answers["SHAPETEST::GET_SHAPE_TEST_RESULT"] = { "i32,buf,buf,buf,buf,b->i32", function(id, hit) assert(id == 9); buffer.writei32(hit, 0, if wall then 1 else 0); return 2 end }
            local was = answers["PATH::IS_POINT_ON_ROAD"][2]; answers["PATH::IS_POINT_ON_ROAD"][2] = function(x) return (x >= -1.5 and x <= 2) or x < -5 end
            auto = true; mx, my, orders, cleared, v, people, how = 0, 1200, {}, 0, 0, {}, '"2 200"'; others = { { x = 0, y = 1213 } }; kerb = 0.15; drives(2, true); assert(#orders == 0, "a kerb")
            kerb, wall = 0.03, true; drives(2, true); assert(#orders == 0, "a barrier")
            wall = false; drives(1, true); assert(#orders == 1 and orders[1][1] < -1, "over the paint"); answers["PATH::IS_POINT_ON_ROAD"][2] = was; mx, my, v, others = 0, 1280, 5, {}; drives(6, true); v = 0
            auto = true; drive('"0"'); drives(3, false); auto = true
        end
        -- the highway, driven by us: a car that goes where it is sent, two slow ones and one coming up from behind, a bend, and the end of it
        do local wasAt, wasWay, wasGo, wasSpeed = answers["ENTITY::GET_ENTITY_COORDS"][2], answers["ENTITY::GET_ENTITY_FORWARD_VECTOR"][2], answers["TASK::TASK_VEHICLE_DRIVE_STRAIGHT_TO_POINT"][2], answers["ENTITY::GET_ENTITY_SPEED"][2]
            local line, bend = {}, 400; do local x, y, a = 0, 0, math.pi / 2; for i = 0, 320 do line[i + 1] = { x, y }; if i * 20 > 1200 and i * 20 < 1700 then a -= 20 / bend elseif i * 20 > 2050 and i * 20 < 2200 then a += 20 / 90 end; x += 20 * math.cos(a); y += 20 * math.sin(a) end end
            local aside = 0
            local lane, lanes = 0, 0      -- the game draws the line in the lane the car is in
            local cx, cy, ca, cv, tx, ty, tv, sent, most, turned, hits, swings, lastW = 0, 5, math.pi / 2, 25, 0, 100, 25, 0, 0, 0, 0, 0, 0
            local function spot(s, o) local i = math.floor(s / 20) + 1; local a, b = line[i], line[i + 1]; local f = s / 20 - i + 1; local dx, dy = (b[1] - a[1]) / 20, (b[2] - a[2]) / 20; return a[1] + (b[1] - a[1]) * f - dy * o, a[2] + (b[2] - a[2]) * f + dx * o, dx, dy end
            local cars = { { s = 150, o = 0, v = 22 }, { s = 190, o = 4, v = 20 }, { s = 700, o = -4, v = 24 }, { s = 720, o = 0, v = 24 }, { s = 1500, o = 0, v = 20 } }
            answers["ENTITY::GET_ENTITY_COORDS"][2] = function(h) if type(h) == "table" then local x, y = spot(h.s, h.o); return x, y, 0 end return cx, cy, 0 end
            answers["ENTITY::GET_ENTITY_FORWARD_VECTOR"][2] = function(h) if type(h) == "table" then local _, _, dx, dy = spot(h.s, h.o); return dx, dy, 0 end return math.cos(ca), math.sin(ca), 0 end
            answers["ENTITY::GET_ENTITY_SPEED"][2] = function(h) return if type(h) == "table" then h.v else cv end
            answers["TASK::TASK_VEHICLE_DRIVE_STRAIGHT_TO_POINT"][2] = function(p, c, x, y, z, s) tx, ty, tv = x, y, s; sent += 1 end
            road = true; others, people, how, cleared = cars, {}, '"2 200"', 0; auto = true; local along, ended = 5, false
            for step = 1, 1200 do
                if step % 5 == 1 then      -- what the plugin sends: from beside the car, the highway ends at 2600 m
                    local best, at = 1e9, 0; for s = math.max(0, along - 30), along + 60, 1 do local x, y = spot(s, 0); local d = math.sqrt((x - cx) ^ 2 + (y - cy) ^ 2); if d < best then best, at = d, s end end; along = at; do local a, b, dx, dy = spot(at, 0); local o = (cy - b) * dx - (cx - a) * dy; if at > 2070 and at < 2200 then aside = math.max(aside, math.abs(o - lane)) end; if math.abs(o - lane) > 2.4 then lane = math.floor(o / 4 + 0.5) * 4; lanes += 1 end end
                    local say_ = {}; for s = along, math.min(along + 300, 2600), 20 do local x, y = spot(s, lane); table.insert(say_, string.format("%.1f,%.1f", x, y)) end; drive(how); way_('"' .. table.concat(say_, ";") .. '"')
                end
                onTick(0.1); if cleared > 0 then ended = true break end
                for _, c in cars do c.s += c.v * 0.1; local x, y = spot(c.s, c.o); if math.sqrt((x - cx) ^ 2 + (y - cy) ^ 2) < 2.6 then hits += 1 end end
                if sent > 0 then local a = (math.atan2(ty - cy, tx - cx) - ca + math.pi) % (2 * math.pi) - math.pi; local w = math.clamp(a * 1.5, -0.5, 0.5); ca += w * 0.1; turned = math.max(turned, math.abs(w)); if math.abs(w) > 0.03 then if w * lastW < 0 then swings += 1 end lastW = w end; cv = math.clamp(tv, cv - 0.8, cv + 0.6) end
                cx += cv * math.cos(ca) * 0.1; cy += cv * math.sin(ca) * 0.1; most = math.max(most, cv)
            end
            print(string.format("  highway: %.0f m, at most %.0f m/s, %d orders, steering at most %.2f rad/s, %d swings, %d hits, %.1f m/s at the end, %d times in another lane, %.1f m beside it on the ramp", along, most, sent, turned, swings, hits, cv, lanes, aside))
            assert(ended and hits == 0 and most > 40 and along > 2300 and cv < 30 and turned < 0.51 and aside < 1.3 and swings < 14 and lanes >= 2 and lanes < 8, "the highway")
            do -- a U-turn 200 m on: it hands over before that, slowly enough
                cx, cy, ca, cv, tx, ty, tv, sent, cleared, ended, others = 0, -250, math.pi / 2, 30, 0, 100, 30, 0, 0, false, {}
                way_('""'); for i = 1, 25 do if i % 5 == 1 then drive(how) end onTick(0.1) end; cleared = 0
                for step = 1, 300 do
                    if step % 5 == 1 then local say_ = {}; for s = cy, math.min(200, cy + 300), 20 do table.insert(say_, string.format("0,%.1f", s)) end; if cy + 300 > 205 then table.insert(say_, "-12,205"); for s = 195, 60, -20 do table.insert(say_, "-14," .. s) end end; drive(how); way_('"' .. table.concat(say_, ";") .. '"') end
                    onTick(0.1); if cleared > 0 then ended = true break end
                    if sent > 0 then cv = math.clamp(tv, cv - 0.8, cv + 0.6) end; cy += cv * 0.1
                    if sent > 0 then assert(math.abs(tx) < 2, "aims into the U-turn") end
                end
                print(string.format("  U-turn: hands over %.0f m before it at %.0f m/s", 200 - cy, cv)); assert(ended and cy < 175 and cv < 30, "the U-turn")
            end
            for _, queue in { false, true } do -- looks far ahead: a slow one far off, over in good time; but not into a lane with somebody quick in front and a queue further on
                local onRoad, wasSpot = answers["PATH::IS_POINT_ON_ROAD"][2], answers["ENTITY::GET_ENTITY_COORDS"][2]
                answers["PATH::IS_POINT_ON_ROAD"][2] = function(x) return x > -6.2 and x < 2.2 end
                answers["ENTITY::GET_ENTITY_COORDS"][2] = function(h) if type(h) == "table" then return -h.o, h.s, 0 end return cx, cy, 0 end
                answers["ENTITY::GET_ENTITY_FORWARD_VECTOR"][2] = function(h) if type(h) == "table" then return 0, 1, 0 end return math.cos(ca), math.sin(ca), 0 end
                cx, cy, ca, cv, tx, ty, tv, sent, cleared = 0, 0, math.pi / 2, 40, 0, 100, 40, 0, 0
                others = if queue then { { s = 200, o = 0, v = 20 }, { s = 70, o = 4, v = 40 }, { s = 260, o = 4, v = 3 } } else { { s = 290, o = 0, v = 12 } }
                way_('""'); for i = 1, 25 do if i % 5 == 1 then drive(how) end onTick(0.1) end; cleared = 0
                local over, bumps = nil, 0
                for step = 1, if queue then 25 else 150 do
                    if step % 5 == 1 then local say_, l = {}, if cx < -2.4 then -4 else 0; for s = cy, cy + 300, 20 do table.insert(say_, string.format("%.1f,%.1f", l, s)) end; drive(how); way_('"' .. table.concat(say_, ";") .. '"') end
                    onTick(0.1)
                    for _, c in others do c.s += c.v * 0.1; if math.abs(c.s - cy) < 4.6 and math.abs(-c.o - cx) < 1.9 then bumps += 1 end end
                    if over == nil and cx < -1 then over = others[1].s - cy end
                    if sent > 0 then local a = (math.atan2(ty - cy, tx - cx) - ca + math.pi) % (2 * math.pi) - math.pi; ca += math.clamp(a * 1.5, -0.5, 0.5) * 0.1; cv = math.clamp(tv, cv - 0.8, cv + 0.6) end
                    cx += cv * math.cos(ca) * 0.1; cy += cv * math.sin(ca) * 0.1
                end
                print(string.format("  far ahead, %s: over at %s m, %d bumps, %.1f m/s at the end", if queue then "a queue there" else "a slow one here", if over == nil then "-" else string.format("%.0f", over), bumps, cv))
                assert(bumps == 0 and if queue then over == nil else over ~= nil and over > 150, "looks far ahead")
                answers["PATH::IS_POINT_ON_ROAD"][2], answers["ENTITY::GET_ENTITY_COORDS"][2] = onRoad, wasSpot; others = {}
            end
            for _, what in { "third of 3", "fourth of 4", "slope", "empty" } do -- wide roads: an empty lane further over is found, past one hardly better in between; on a slope no lane "ends"; and in an empty lane it stays
                local onRoad, wasSpot = answers["PATH::IS_POINT_ON_ROAD"][2], answers["ENTITY::GET_ENTITY_COORDS"][2]
                local edge = if what == "fourth of 4" then -14 else -10
                answers["PATH::IS_POINT_ON_ROAD"][2] = function(x, y, z) return x > edge and x < 2 and (what ~= "slope" or math.abs(z - math.max(0, y - 60) * 0.05) < 1) end
                local function height() return if what == "slope" then math.max(0, cy - 60) * 0.05 else 0 end
                answers["ENTITY::GET_ENTITY_COORDS"][2] = function(h) if type(h) == "table" then return -h.o, h.s, height() end return cx, cy, height() end
                answers["ENTITY::GET_ENTITY_FORWARD_VECTOR"][2] = function(h) if type(h) == "table" then return 0, 1, 0 end return math.cos(ca), math.sin(ca), 0 end
                cx, cy, ca, cv, tx, ty, tv, sent, cleared = 0, 0, math.pi / 2, 30, 0, 100, 30, 0, 0
                others = if what == "empty" then { { s = 90, o = 4, v = 20 } } elseif what == "fourth of 4" then { { s = 130, o = 0, v = 15 }, { s = 135, o = 4, v = 15 }, { s = 140, o = 8, v = 15 } } else { { s = 130, o = 0, v = 15 }, { s = 150, o = 4, v = 16 } }
                if what == "slope" then others = { { s = 130, o = 0, v = 15 } } end
                way_('""'); for i = 1, 25 do if i % 5 == 1 then drive(how) end onTick(0.1) end; cleared = 0
                local least, bumps, moves, side = 0, 0, 0, 0
                for step = 1, 400 do
                    if step % 5 == 1 then local say_, l = {}, -4 * math.floor(-cx / 4 + 0.5); for s = cy, cy + 300, 20 do table.insert(say_, string.format("%.1f,%.1f", l, s)) end; drive(how); way_('"' .. table.concat(say_, ";") .. '"') end
                    onTick(0.1)
                    for _, c in others do c.s += c.v * 0.1; if math.abs(c.s - cy) < 4.6 and math.abs(-c.o - cx) < 1.9 then bumps += 1 end end
                    local now_ = math.floor(-cx / 4 + 0.5); if now_ ~= side then moves += 1; side = now_ end
                    if sent > 0 then local a = (math.atan2(ty - cy, tx - cx) - ca + math.pi) % (2 * math.pi) - math.pi; ca += math.clamp(a * 1.5, -0.5, 0.5) * 0.1; cv = math.clamp(tv, cv - 0.8, cv + 0.6) end
                    cx += cv * math.cos(ca) * 0.1; cy += cv * math.sin(ca) * 0.1; least = math.min(least, cx)
                end
                print(string.format("  wide road, %s: furthest left %.1f m, %d times over, %d bumps, %.0f m on, %.1f m/s", what, -least, moves, bumps, cy, cv))
                assert(bumps == 0, "wide road, bumps"); assert(if what == "third of 3" then least < -7 and moves == 2 elseif what == "fourth of 4" then least < -11 and moves == 3 elseif what == "slope" then moves == 1 else moves == 0, "wide road, " .. what)
                answers["PATH::IS_POINT_ON_ROAD"][2], answers["ENTITY::GET_ENTITY_COORDS"][2] = onRoad, wasSpot; others = {}
            end
            for _, what in { "free", "traffic", "barrier", "post", "slow", "plane", "facing", "cutin", "ramp" } do -- a wide sharp bend: through it sideways, but not with others there, something beside it, or too slow
                local onRoad, wasSpot, ground, probe, result = answers["PATH::IS_POINT_ON_ROAD"][2], answers["ENTITY::GET_ENTITY_COORDS"][2], answers["MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD"], answers["SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE"], answers["SHAPETEST::GET_SHAPE_TEST_RESULT"]
                local wasPad, wasVel, wasHit = answers["PAD::SET_CONTROL_VALUE_NEXT_FRAME"], answers["ENTITY::GET_ENTITY_VELOCITY"], answers["ENTITY::HAS_ENTITY_COLLIDED_WITH_ANYTHING"]
                local line, R = {}, if what == "ramp" then 138 else 55
                local turn_ = if what == "ramp" then 1.4 else 2
                for d = 0, 900, 20 do local a = math.clamp((d - 260) / R, 0, turn_) local on = math.max(0, d - 260 - turn_ * R); table.insert(line, { -R + R * math.cos(a) - on * math.sin(a), math.min(d, 260) + R * math.sin(a) + on * math.cos(a) }) end
                local function off_(x, y)      -- how far from the line
                    local best = 1e9
                    for i = 1, #line - 1 do local p, q = line[i], line[i + 1]; local ux, uy = q[1] - p[1], q[2] - p[2]; local l = ux * ux + uy * uy; if l > 0.01 then local f = math.clamp(((x - p[1]) * ux + (y - p[2]) * uy) / l, 0, 1); best = math.min(best, math.sqrt((x - p[1] - ux * f) ^ 2 + (y - p[2] - uy * f) ^ 2)) end end
                    return best
                end
                answers["PATH::IS_POINT_ON_ROAD"][2] = function(x, y) return what ~= "ramp" or off_(x, y) < 2.2 end
                answers["MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD"] = { "v3,buf,buf->b", function(x, y, z, out) buffer.writef32(out, 0, 0); return true end }
                local blocked = false
                answers["SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE"] = { "v3,v3,i32,h,i32->i32", function(x1, y1) blocked = what == "barrier" and math.sqrt((x1 + R) ^ 2 + (y1 - 260) ^ 2) > R + 4 and y1 > 265; return 9 end }
                answers["SHAPETEST::GET_SHAPE_TEST_RESULT"] = { "i32,buf,buf,buf,buf,b->i32", function(id, hit) buffer.writei32(hit, 0, if blocked then 1 else 0); return 2 end }
                answers["SHAPETEST::START_SHAPE_TEST_CAPSULE"] = { "v3,v3,f32,i32,h,i32->i32", function(x1, y1, z1, x2, y2, z2, wide_)      -- a post 5 m to the inside, halfway the bend
                    local px_, py_ = -R + (R - 5) * math.cos(1), 260 + (R - 5) * math.sin(1)
                    local ux, uy = x2 - x1, y2 - y1; local f = math.clamp(((px_ - x1) * ux + (py_ - y1) * uy) / math.max(ux * ux + uy * uy, 0.01), 0, 1)
                    return if what == "post" and (x1 + ux * f - px_) ^ 2 + (y1 + uy * f - py_) ^ 2 < wide_ ^ 2 then 77 else 78
                end }
                answers["SHAPETEST::GET_SHAPE_TEST_RESULT"][2] = function(id, hit) buffer.writei32(hit, 0, if id == 77 or (id == 9 and blocked) then 1 else 0); return 2 end
                local braking, into, past, near2 = 0, 0, false, 99
                local va, gas, wheel, hand, pulls, padded = math.pi / 2, 0, 0, false, 0, 0
                answers["PAD::SET_CONTROL_VALUE_NEXT_FRAME"] = { "i32,u32,f32->b", function(g, n, value) padded += 1; if n == vise.joaat("INPUT_VEH_MOVE_LR") then wheel = -value elseif n == vise.joaat("INPUT_VEH_CAR_ACCELERATE") then gas = value elseif n == vise.joaat("INPUT_VEH_CAR_BRAKE") then braking = value elseif n == vise.joaat("INPUT_VEH_HANDBRAKE") then hand = true else error("another control") end return true end }
                answers["ENTITY::GET_ENTITY_COORDS"][2] = function(h) if type(h) == "table" then return h.x, h.y, 0 end return cx, cy, 0 end
                answers["ENTITY::GET_ENTITY_FORWARD_VECTOR"][2] = function(h) if type(h) == "table" then if h.cut and h.x < 4 and h.x > 0 then return -0.07, 0.9975, 0 end return 0, if h.facing then -1 else 1, 0 end return math.cos(ca), math.sin(ca), 0 end
                answers["ENTITY::GET_ENTITY_VELOCITY"] = { "h->v3", function() return math.cos(va) * cv, math.sin(va) * cv, 0 end }
                answers["ENTITY::HAS_ENTITY_COLLIDED_WITH_ANYTHING"] = { "h->b", false }
                cx, cy, ca, cv, tx, ty, tv, sent, cleared = 0, if what == "slow" then 232 else 0, math.pi / 2, if what == "slow" then 14 else 36, 0, 300, 36, 0, 0
                others = if what == "traffic" then { { s = 0, o = 0, v = 0, x = -3, y = 300 } } elseif what == "plane" then { { s = 0, o = 0, v = 0, x = 14, y = 200 } } elseif what == "cutin" then { { s = 0, o = 0, v = 23, x = 4, y = 110, cut = true } } elseif what == "facing" then { { s = 0, o = 0, v = 25, x = 0, y = 260, facing = true } } else {}
                local wasModel, wasSize = answers["ENTITY::GET_ENTITY_MODEL"], answers["MISC::GET_MODEL_DIMENSIONS"]
                if what == "plane" then      -- its middle beside the road, a wing over it
                    answers["ENTITY::GET_ENTITY_MODEL"] = { "h->u64", function(h) return if type(h) == "table" then "plane" else "mine" end }
                    answers["MISC::GET_MODEL_DIMENSIONS"] = { "u64,buf,buf->", function(m, a, b) local l, w = if m == "plane" then 20 else 2.4, if m == "plane" then 18 else 1; buffer.writef32(a, 0, -w); buffer.writef32(b, 0, w); buffer.writef32(a, 4, -l); buffer.writef32(b, 4, l) end }
                end
                if what == "cutin" then drive('"0"'); auto = true end way_('""'); for i = 1, 25 do if i % 5 == 1 then drive(how) end onTick(0.1) end; cleared = 0
                local most, wide, washand, after, ours_ = 0, 0, false, 0, 0
                for step = 1, 360 do
                    local near_, at_ = 1e9, 1
                    for i, q in line do local d = (q[1] - cx) ^ 2 + (q[2] - cy) ^ 2; if d < near_ then near_, at_ = d, i end end
                    if step % 10 == 1 then local say_ = {}; for i = at_, math.min(#line, at_ + 15) do table.insert(say_, string.format("%.1f,%.1f", line[i][1], line[i][2])) end; drive(how); way_('"' .. table.concat(say_, ";") .. '"') end
                    if what == "cutin" then local c = others[1]; c.y += c.v * 0.05; if c.y - cy < 45 or c.x < 4 then c.x = math.max(0, c.x - 1.6 * 0.05) end; near2 = math.min(near2, if math.abs(c.x - cx) < 1.9 then math.abs(c.y - cy) - 4.8 else 99) end
                    if what == "facing" then local c = others[1]; c.y -= c.v * 0.05; near2 = math.min(near2, math.sqrt((c.x - cx) ^ 2 + (c.y - cy) ^ 2)) end
                    if math.abs(cy - 200) < 20 and cx > -4 - 1 then into += 1 end; if cy > 225 then past = true end
                    sent, padded, hand, gas, braking = 0, 0, false, 0, 0
                    onTick(0.05)
                    wide = math.max(wide, off_(cx, cy)); if padded > 0 then ours_ += 1 end
                    if padded > 0 then      -- our own steering
                        local grip = if hand then 0.5 else 1
                        ca += (wheel * (if hand then 1.5 else 1.1)) * 0.05
                        cv = math.max(1, cv + (gas * 8 - braking * 9 - (if hand then 11 else 2)) * 0.05)
                        if hand and not washand then pulls += 1 end; washand = hand; after = 0
                    else
                        local a = (math.atan2(ty - cy, tx - cx) - ca + math.pi) % (2 * math.pi) - math.pi; ca += math.clamp(a * 1.5, -0.5, 0.5) * 0.05; cv = math.clamp(tv, cv - 0.5, cv + 0.3); after += 1
                    end
                    va += math.clamp((ca - va + math.pi) % (2 * math.pi) - math.pi, -20 / cv * 0.05, 20 / cv * 0.05)
                    most = math.max(most, math.abs(math.deg((ca - va + math.pi) % (2 * math.pi) - math.pi)))
                    cx += cv * math.cos(va) * 0.05; cy += cv * math.sin(va) * 0.05
                end
                if what == "ramp" then      -- who drives, only shown in Dev mode
                    local function label() table.clear(draws); for _, f in huds do f(0.016) end; for _, d in draws do if d.text ~= nil and string.find(d.text, "DRIVES") then return d.text end end return nil end
                    devSay('"0"'); assert(label() == nil, "a label without Dev mode"); devSay('"1"'); assert(label() == "MOD DRIVES", "the label"); devSay('"0"'); assert(label() == nil, "the label stays"); assert(not isRough(), "rough without Dev mode"); devSay('"2"'); assert(isRough() and label() == "YEET MODE: MOD DRIVES", "rough in Dev mode"); devSay('"1"'); assert(not isRough(), "rough though it is off"); devSay('"3"'); assert(isRough() and label() == nil, "Yeet mode without Dev mode: on, and no label"); devSay(if ROUGH then '"2"' else '"0"')
                end
                if what == "cutin" then print(string.format("  a car cutting in: %.1f m between the bumpers at the least", near2)); assert(near2 > 0.5, "cutting in") end
                if what == "facing" then print(string.format("  somebody towards us: %.1f m between us at the least", near2)); assert(near2 > 3, "a head-on") end
                if what == "plane" then print(string.format("  a plane over the road from 180 m: %d moments in it, past it %s", into, tostring(past))); assert(into == 0 and past, "the plane") end
                answers["ENTITY::GET_ENTITY_MODEL"], answers["MISC::GET_MODEL_DIMENSIONS"] = wasModel, wasSize
                print(string.format("  drift, %s: %d pulls, slides %.0f degrees at most, %.1f m/s at the end, %d moments driven by us since, %d on the controls, %.1f m beside", what, pulls, most, cv, after, ours_, wide))
                assert(if what == "ramp" then pulls == 0 and ours_ > 200 and wide < 1.8 elseif what == "plane" or what == "facing" or what == "cutin" then ours_ > 200 elseif what == "free" then pulls == 1 and most > 12 and cv > 20 and not hand else pulls == 0 and ours_ > 200 and wide < 3, "drift, " .. what)
                answers["PATH::IS_POINT_ON_ROAD"][2], answers["ENTITY::GET_ENTITY_COORDS"][2], answers["MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD"], answers["SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE"], answers["SHAPETEST::GET_SHAPE_TEST_RESULT"] = onRoad, wasSpot, ground, probe, result
                answers["PAD::SET_CONTROL_VALUE_NEXT_FRAME"], answers["ENTITY::GET_ENTITY_VELOCITY"], answers["ENTITY::HAS_ENTITY_COLLIDED_WITH_ANYTHING"] = wasPad, wasVel, wasHit; others = {}
            end
            for _, how_ in (if ROUGH then { "at a stop", "facing the wrong way" } else {}) do      -- the route goes back the way we came, on a road of two lanes with a kerb on both sides
                local kept = {}; for _, k in { "PAD::SET_CONTROL_VALUE_NEXT_FRAME", "ENTITY::GET_ENTITY_VELOCITY", "ENTITY::HAS_ENTITY_COLLIDED_WITH_ANYTHING", "ENTITY::GET_ENTITY_COORDS", "ENTITY::GET_ENTITY_FORWARD_VECTOR", "ENTITY::GET_ENTITY_SPEED", "PATH::IS_POINT_ON_ROAD", "MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD", "SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE", "SHAPETEST::GET_SHAPE_TEST_RESULT", "ITEMSETS::GET_ITEMSET_SIZE", "ENTITY::_GET_ENTITIES_NEAR_POINT", "MISC::_GET_PED_FROM_INDEXED_ITEM" } do kept[k] = answers[k] end
                local function deck(y) return 4 end
                local gas_, wheel_, brake_, hand_, a_, v_, x_, y_, seen_ = 0, 0, 0, false, math.pi / 2, 24, 0, 40, 2
                local real, flat = true, 0
                answers["PAD::SET_CONTROL_VALUE_NEXT_FRAME"] = { "i32,u32,f32->b", function(g, n, value) if n == vise.joaat("INPUT_VEH_MOVE_LR") then wheel_ = -value elseif n == vise.joaat("INPUT_VEH_CAR_ACCELERATE") then gas_ = value elseif n == vise.joaat("INPUT_VEH_CAR_BRAKE") then brake_ = value else hand_ = true end return true end }
                answers["ENTITY::HAS_ENTITY_COLLIDED_WITH_ANYTHING"] = { "h->b", false }
                answers["ENTITY::GET_ENTITY_COORDS"] = { "h,b->v3", function(h) if type(h) == "table" then return h.x, h.y, deck(h.y) + 0.4 end return x_, y_, deck(y_) + 0.4 end }
                answers["ENTITY::GET_ENTITY_FORWARD_VECTOR"] = { "h->v3", function(h) if type(h) == "table" then return 0, if h.vy < 0 then -1 else 1, 0 end return math.cos(a_), math.sin(a_), 0 end }
                answers["ENTITY::GET_ENTITY_SPEED"] = { "h->f32", function(h) if type(h) == "table" then return math.abs(h.vy) end return math.abs(v_) end }; answers["ENTITY::GET_ENTITY_VELOCITY"] = { "h->v3", function(h) if type(h) == "table" then return 0, h.vy, 0 end return math.cos(a_) * v_, math.sin(a_) * v_, 0 end }
                answers["PATH::IS_POINT_ON_ROAD"] = { "v3->b", function(px, py, pz) return px > -6 and px < 2 and math.abs(pz - deck(py)) < 2.5 end }
                answers["MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD"] = { "v3,buf,buf->b", function(px, py, pz, out) local d = deck(py); buffer.writef32(out, 0, if px > -6.2 and px < 2.4 and pz >= d then d elseif pz >= d + 0.15 then d + 0.15 else -2) return true end }
                answers["SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE"] = { "v3,v3,i32,h,i32->i32", function(x1, y1, z1, x2, y2, z2) local d = deck(y1); real = (math.abs(x1 - x2) < 0.01 and math.abs(y1 - y2) < 0.01 and z1 > d and z2 < d) or math.max(x1, x2) > 4.5 or math.min(x1, x2) < -8.4 return 7 end }
                answers["SHAPETEST::GET_SHAPE_TEST_RESULT"] = { "i32,buf,buf,buf,buf,b->i32", function(id, hit) buffer.writei32(hit, 0, if real then 1 else 0) return 2 end }
                answers["ENTITY::_GET_ENTITIES_NEAR_POINT"] = { "v3,f32,i32,i32->i32", function(x, y, z, far, set, k) seen_ = k return 2 end }; answers["ITEMSETS::GET_ITEMSET_SIZE"] = { "i32->i32", function() return if seen_ == 1 then 0 else #others end }
                if how_ ~= "at a stop" then v_ = 0 else v_ = 11 end
                others = {}; auto = true; way_('""'); line_('""'); drive(how)
                local far, right, wrong, done, away_ = 0, 0, 0, nil :: number?, 0
                for step = 1, 500 do
                    if step % 6 == 1 then
                        drive(how)
                        if how_ == "at a stop" and math.sin(a_) > -0.2 and y_ < 75 then line_(string.format('"0,%.1f,4;0,70,4;-3.8,70,4;-3.8,-200,4"', math.min(y_, 68))) else line_(string.format('"-3.8,%.1f,4;-3.8,-200,4"', y_ + 2)) end
                    end
                    gas_, brake_, wheel_, hand_ = 0, 0, 0, false
                    onTick(0.05)
                    local pull = if v_ < 0.3 and brake_ > 0 then -brake_ * 4 else gas_ * 7 - (if v_ > 0 then brake_ * 9 else 0)
                    if v_ < 0 and gas_ > 0 then pull = gas_ * 9 end
                    if hand_ then pull = -math.sign(v_) * 9 end
                    local next_ = v_ + pull * 0.05
                    if hand_ and next_ * v_ < 0 then next_ = 0 end
                    v_ = next_
                    a_ += v_ * math.tan(math.rad(wheel_ * 34 / (1 + math.abs(v_) / 40))) / 2.8 * 0.05
                    x_ += math.cos(a_) * v_ * 0.05; y_ += math.sin(a_) * v_ * 0.05
                    for _, e in { -2.2, 2.2 } do local ex = x_ + math.cos(a_) * e; right = math.max(right, ex - 2.4); wrong = math.max(wrong, -6.2 - ex) end
                    if done == nil and math.sin(a_) < -0.9 then done = step * 0.05 end
                    if y_ < 20 then break end
                end
                print(string.format("  turning round, %s: round after %.1f s, at most %.1f m over the kerb right, %.1f left, %.0f m/s, %.1f beside, at %.0f", how_, done or -1, right, wrong, v_, x_ + 3.8, y_))
                assert(done ~= nil and done < 14 and right < 0.6 and wrong < 0.6 and y_ < 21, "turns round")
                others = {}; way_('""'); line_('""'); drive('"0"'); for i = 1, 80 do onTick(0.1) end; auto = true; for _, k in { "PAD::SET_CONTROL_VALUE_NEXT_FRAME", "ENTITY::GET_ENTITY_VELOCITY", "ENTITY::HAS_ENTITY_COLLIDED_WITH_ANYTHING", "ENTITY::GET_ENTITY_COORDS", "ENTITY::GET_ENTITY_FORWARD_VECTOR", "ENTITY::GET_ENTITY_SPEED", "PATH::IS_POINT_ON_ROAD", "MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD", "SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE", "SHAPETEST::GET_SHAPE_TEST_RESULT", "ITEMSETS::GET_ITEMSET_SIZE", "ENTITY::_GET_ENTITIES_NEAR_POINT", "MISC::_GET_PED_FROM_INDEXED_ITEM" } do answers[k] = kept[k] end
            end
            for round = 1, (if ROUGH then 10 else 0) do local hard = round == 10; local two = if round > 4 and round < 10 then ({ 330, 380, 430, 480, 540 })[round - 4] else nil; local gaps, bare = not hard and (two ~= nil or round % 2 == 0), round > 2      -- (bare: the plugin does not call it a highway) a bridge with one lane each way and a wall on both sides, higher in the middle than the line knows: behind a slow one, others coming
                local kept = {}; for _, k in { "PAD::SET_CONTROL_VALUE_NEXT_FRAME", "ENTITY::GET_ENTITY_VELOCITY", "ENTITY::HAS_ENTITY_COLLIDED_WITH_ANYTHING", "ENTITY::GET_ENTITY_COORDS", "ENTITY::GET_ENTITY_FORWARD_VECTOR", "ENTITY::GET_ENTITY_SPEED", "PATH::IS_POINT_ON_ROAD", "MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD", "SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE", "SHAPETEST::GET_SHAPE_TEST_RESULT", "ITEMSETS::GET_ITEMSET_SIZE", "ENTITY::_GET_ENTITIES_NEAR_POINT", "MISC::_GET_PED_FROM_INDEXED_ITEM" } do kept[k] = answers[k] end
                local function deck(y) return 4 + 14 * math.sin(math.pi * math.clamp(y / 900, 0, 1)) end
                local gas_, wheel_, brake_, hand_, a_, v_, x_, y_, seen_ = 0, 0, 0, false, math.pi / 2, 24, 0, 40, 2
                local real, flat = true, 0
                answers["PAD::SET_CONTROL_VALUE_NEXT_FRAME"] = { "i32,u32,f32->b", function(g, n, value) if n == vise.joaat("INPUT_VEH_MOVE_LR") then wheel_ = -value elseif n == vise.joaat("INPUT_VEH_CAR_ACCELERATE") then gas_ = value elseif n == vise.joaat("INPUT_VEH_CAR_BRAKE") then brake_ = value else hand_ = true end return true end }
                answers["ENTITY::HAS_ENTITY_COLLIDED_WITH_ANYTHING"] = { "h->b", false }
                answers["ENTITY::GET_ENTITY_COORDS"] = { "h,b->v3", function(h) if type(h) == "table" then return h.x, h.y, deck(h.y) + 0.4 end return x_, y_, deck(y_) + 0.4 end }
                answers["ENTITY::GET_ENTITY_FORWARD_VECTOR"] = { "h->v3", function(h) if type(h) == "table" then return 0, if h.vy < 0 then -1 else 1, 0 end return math.cos(a_), math.sin(a_), 0 end }
                answers["ENTITY::GET_ENTITY_SPEED"] = { "h->f32", function(h) if type(h) == "table" then return math.abs(h.vy) end return math.abs(v_) end }; answers["ENTITY::GET_ENTITY_VELOCITY"] = { "h->v3", function(h) if type(h) == "table" then return 0, h.vy, 0 end return math.cos(a_) * v_, math.sin(a_) * v_, 0 end }
                answers["PATH::IS_POINT_ON_ROAD"] = { "v3->b", function(px, py, pz) return px > -5.8 and px < 2 and math.abs(pz - deck(py)) < 2.5 end }
                answers["MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD"] = { "v3,buf,buf->b", function(px, py, pz, out) local d = deck(py); buffer.writef32(out, 0, if px > -7.4 and px < (if hard then 4.3 else 3.6) and pz >= d then d else -2) return true end }
                answers["SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE"] = { "v3,v3,i32,h,i32->i32", function(x1, y1, z1, x2, y2, z2) local d = deck(y1); real = (math.abs(x1 - x2) < 0.01 and math.abs(y1 - y2) < 0.01 and z1 > d and z2 < d) or math.max(x1, x2) > (if hard then 4.3 else 3.6) or math.min(x1, x2) < -7.4 return 7 end }
                answers["SHAPETEST::GET_SHAPE_TEST_RESULT"] = { "i32,buf,buf,buf,buf,b->i32", function(id, hit) buffer.writei32(hit, 0, if real then 1 else 0) return 2 end }
                answers["ENTITY::_GET_ENTITIES_NEAR_POINT"] = { "v3,f32,i32,i32->i32", function(x, y, z, far, set, k) seen_ = k return 2 end }; answers["ITEMSETS::GET_ITEMSET_SIZE"] = { "i32->i32", function() return if seen_ == 1 then 0 else #others end }
                others = { { x = 0, y = 75, vy = if gaps or hard then 14 else 21 } }; if two then table.insert(others, { x = 0, y = 75 + 45, vy = 14 }) end for i = 0, (if gaps then 1 else 11) do table.insert(others, { x = -4, y = (if two then two elseif gaps then 520 else 170) + i * (if gaps then 560 else 85), vy = -18 }) end
                auto = true; way_('""'); line_('""'); drive(how)
                local least, most, swings, was, last, meet, holes = 0, 0, 0, 0, 0, 99, #logs
                for step = 1, 700 do
                    if step % 6 == 1 then
                        local say_, lane = {}, if x_ < -2.4 then -4 else 0; for s = y_, math.min(980, y_ + 300), 20 do table.insert(say_, string.format("%.1f,%.1f", lane, s)) end; drive(how); way_(if bare then '""' else '"' .. table.concat(say_, ";") .. '"')
                        if bare and not gaps and y_ > 300 and y_ < 600 then lane = -4 end      -- the line jumps to the other lane for a while
                        line_(string.format('"%.1f,40.0,4.0;%.1f,900.0,4.0;%.1f,1200.0,4.0"', lane, lane, lane))
                    end
                    for _, c in others do c.y += c.vy * 0.05; if c.vy < 0 and c.y < y_ - 60 then c.y += 1020 end end
                    gas_, brake_, wheel_, hand_ = 0, 0, 0, false
                    onTick(0.05)
                    a_ += v_ * math.tan(math.rad(wheel_ * 34 / (1 + v_ / 40))) / 2.8 * 0.05
                    v_ = math.max(0, v_ + (gas_ * 7 - brake_ * 9 - (if hand_ then 9 else 0.5)) * 0.05); x_ += math.cos(a_) * v_ * 0.05; y_ += math.sin(a_) * v_ * 0.05
                    least, most = math.min(least, x_), math.max(most, x_)
                    if math.abs(x_ - was) > 1.2 then swings += 1; was = x_ end
                    for _, c in others do if math.abs(c.x - x_) < 1.9 then meet = math.min(meet, math.abs(c.y - y_) - 4.8) end end
                    if y_ > 860 then break end
                end
                local open = 0; for i = holes + 1, #logs do if string.find(logs[i], "no road at", 1, true) then open += 1 end end
                local past = y_ > others[1].y
                print(string.format("  arched bridge, one lane each way" .. (if gaps then ", gaps" else "") .. (if bare then ", bare" else "") .. (if past then ", overtook" else "") .. (if hard then ", shoulder" else "") .. (if two then ", two of them" .. (if y_ > others[2].y then ", both" else "") else "") .. ": from %.1f to %.1f m beside, %d swings, %.1f m from others, %.0f m/s, %.0f m on, %d times no road", least, most, swings, meet, v_, y_, open))
                local between = false; for i = holes + 1, #logs do if string.find(logs[i], "in between two", 1, true) then between = true; slots_ = (slots_ or 0) + 1 end end; if two then print(if between then "    in between them" else "    not in between") assert(swings <= 9 and least > -5.2 and most < 1.2 and (meet > 0.5 or not STUCK) and open == 0, "two of them on the bridge") elseif hard then print("    over the shoulder: " .. tostring(past)); assert(most < 3.3 and least > -5.2 and (meet > 0.5 or not STUCK), "over the shoulder of the bridge"); assert(past or not STUCK, "past them over the shoulder") elseif gaps then assert(past and y_ > (if STUCK then 855 else 780) and swings <= 6 and least > -5.2 and most < 1.2 and (meet > 1 or not STUCK) and open == 0, "overtakes on the bridge") else assert(y_ > (if STUCK then 750 else 730) and swings <= 1 and least > -1.2 and most < 1.2 and (meet > 1 or y_ > 855) and open == 0, "steady over the bridge") end
                others = {}; way_('""'); line_('""'); drive('"0"'); for i = 1, 80 do onTick(0.1) end; auto = true; for _, k in { "PAD::SET_CONTROL_VALUE_NEXT_FRAME", "ENTITY::GET_ENTITY_VELOCITY", "ENTITY::HAS_ENTITY_COLLIDED_WITH_ANYTHING", "ENTITY::GET_ENTITY_COORDS", "ENTITY::GET_ENTITY_FORWARD_VECTOR", "ENTITY::GET_ENTITY_SPEED", "PATH::IS_POINT_ON_ROAD", "MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD", "SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE", "SHAPETEST::GET_SHAPE_TEST_RESULT", "ITEMSETS::GET_ITEMSET_SIZE", "ENTITY::_GET_ENTITIES_NEAR_POINT", "MISC::_GET_PED_FROM_INDEXED_ITEM" } do answers[k] = kept[k] end
            end
            for _, what in { "start", "start slow", "start askew", "start heli" } do      -- from a standstill, the game's driver not begun yet: off in one go
                local kept = {}; for _, k in { "PAD::SET_CONTROL_VALUE_NEXT_FRAME", "ENTITY::GET_ENTITY_VELOCITY", "VEHICLE::SET_VEHICLE_FORWARD_SPEED", "ENTITY::HAS_ENTITY_COLLIDED_WITH_ANYTHING", "ENTITY::GET_ENTITY_COORDS", "ENTITY::GET_ENTITY_FORWARD_VECTOR", "ENTITY::GET_ENTITY_SPEED" } do kept[k] = answers[k] end
                local gas_, wheel_, brake_, hand_, pushes_, a_, v_, x_, y_ = 0, 0, 0, false, 0, if what == "start askew" then 0 else math.pi / 2, 0, 1, 0
                answers["PAD::SET_CONTROL_VALUE_NEXT_FRAME"] = { "i32,u32,f32->b", function(g, n, value) if n == vise.joaat("INPUT_VEH_MOVE_LR") then wheel_ = -value elseif n == vise.joaat("INPUT_VEH_CAR_ACCELERATE") then gas_ = value elseif n == vise.joaat("INPUT_VEH_CAR_BRAKE") then brake_ = value else hand_ = true end return true end }
                answers["VEHICLE::SET_VEHICLE_FORWARD_SPEED"] = { "h,f32,b->", function(_, s_) pushes_ += 1; v_ = s_ end }; answers["ENTITY::HAS_ENTITY_COLLIDED_WITH_ANYTHING"] = { "h->b", false }
                answers["ENTITY::GET_ENTITY_COORDS"] = { "h,b->v3", function() return x_, y_, 0 end }; answers["ENTITY::GET_ENTITY_FORWARD_VECTOR"] = { "h->v3", function() return math.cos(a_), math.sin(a_), 0 end }
                answers["ENTITY::GET_ENTITY_SPEED"] = { "h->f32", function() return math.abs(v_) end }; answers["ENTITY::GET_ENTITY_VELOCITY"] = { "h->v3", function() return math.cos(a_) * v_, math.sin(a_) * v_, 0 end }
                answers["VEHICLE::GET_PED_IN_VEHICLE_SEAT"] = { "h,i32,b->h", function(_, seat) assert(seat == -1) return "ped" end }
                for _, k in { "BOAT", "HELI", "PLANE", "TRAIN" } do answers["VEHICLE::IS_THIS_MODEL_A_" .. k] = { "u64->b", what == "start heli" and k == "HELI" } end
                others = {}; drive('"0"'); auto = false; way_('""'); line_('""'); drive(how); assert(overridden, "asked for")
                local stops_, moved_, begun_, rolls_ = 0, false, nil, 0
                for step = 1, 200 do      -- 10 s
                    if step % 10 == 1 then drive(how); if what ~= "start slow" or step > 20 then line_(string.format('"%.1f,%.1f,0.0;0.0,300.0,0.0;0.0,900.0,0.0"', 0, math.max(0, y_))) end end
                    gas_, brake_, wheel_, hand_ = 0, 0, 0, false
                    onTick(0.05)
                    a_ += v_ * math.tan(math.rad(wheel_ * 34 / (1 + v_ / 40))) / 2.8 * 0.05
                    v_ = math.max(0, v_ + (gas_ * 7 - brake_ * 9 - (if hand_ then 9 else 2.5)) * 0.05); x_ += math.cos(a_) * v_ * 0.05; y_ += math.sin(a_) * v_ * 0.05      -- off the gas it stands still again soon
                    if v_ > 2 then moved_ = true elseif moved_ and v_ < 0.3 then stops_ += 1; moved_ = false end
                    if begun_ == nil and v_ > 2 and gas_ > 0 then begun_ = step * 0.05 end
                    rolls_ = if v_ > 2 then rolls_ + 0.05 else 0
                    if what == "start askew" and rolls_ > 2 then auto = true break end      -- the game's driver begins once the car has rolled for a while
                end
                print(string.format("  %s: rolls after %s s, %d stops, %d pushes, %.1f m/s, %.0f m on, game's driver %s", what, tostring(begun_), stops_, pushes_, v_, y_, tostring(auto)))
                if what == "start heli" then assert(y_ < 60, "a helicopter is not ours to drive") else assert(begun_ ~= nil and stops_ == 0 and begun_ < 3.5, "off in one go, " .. what) end
                if what == "start" or what == "start slow" then assert(y_ > 40 and v_ > 8 and pushes_ <= (if what == "start" then 0 else 1), "drives off by itself") end
                if what == "start askew" then assert(auto, "it rolls long enough for the game's driver") end
                drive('"0"'); for i = 1, 80 do onTick(0.1) end; auto = true; for k, v in kept do answers[k] = v end
            end
            for _, what in { "left", "right", "crosses", "foot", "queue", "queue right", "queue held", "straight", "pass", "oncoming", "over", "close", "back", "bridge", "opening", "kerb", "row", "stopped", "boxed", "swerve", "bend", "bend comes", "far", "held", "aside" } do -- a turn at a crossing, in the city: we take the wheel for it and give it back
                if (what == "held" or what == "aside") and not STUCK then continue end
                local wasPad, wasVel, wasSpot, wasHit = answers["PAD::SET_CONTROL_VALUE_NEXT_FRAME"], answers["ENTITY::GET_ENTITY_VELOCITY"], answers["ENTITY::GET_ENTITY_COORDS"][2], answers["ENTITY::HAS_ENTITY_COLLIDED_WITH_ANYTHING"]
                local wasIn, wasFoot, wasSize, wasNear = answers["PED::IS_PED_IN_ANY_VEHICLE"], answers["MISC::_GET_PED_FROM_INDEXED_ITEM"], answers["ITEMSETS::GET_ITEMSET_SIZE"][2], answers["ENTITY::_GET_ENTITIES_NEAR_POINT"][2]
                local side = if what == "right" or what == "queue right" then 1 else -1      -- a corner of 8 to 10 m, as a street has
                local R = if side == 1 then 8 else 12
                local line = { { 0, 0 }, { 0, 60 } }
                for a = 15, 75, 15 do table.insert(line, { side * R * (1 - math.cos(math.rad(a))), 60 + R * math.sin(math.rad(a)) }) end
                table.insert(line, { side * R, 60 + R }); table.insert(line, { side * 400, 60 + R })
                local plain_ = what == "straight" or what == "pass" or what == "oncoming" or what == "over" or what == "close" or what == "back" or what == "bridge" or what == "opening" or what == "kerb" or what == "row" or what == "stopped" or what == "boxed" or what == "swerve" or what == "far" or what == "aside"      -- no turn: straight on, past a slow one, or not
                if plain_ then line = { { 0, 0 }, { 0, 300 }, { 0, 900 } } end
                local swaps_, out_, thin_ = 0, false, 99
                local arc_, went_ = string.sub(what, 1, 4) == "bend", 150      -- a long bend to the left, 150 m wide; past a slow one in it, or not when somebody comes round it
                if arc_ then line = {}; for a = 0, 105, 3 do table.insert(line, { -150 + 150 * math.cos(math.rad(a)), 150 * math.sin(math.rad(a)) }) end end
                local onRoad = answers["PATH::IS_POINT_ON_ROAD"][2]; answers["PATH::IS_POINT_ON_ROAD"][2] = function(px_, py_) if arc_ then local r_ = math.sqrt((px_ + 150) ^ 2 + py_ ^ 2) return r_ > 144 and r_ < 152 end return not plain_ or (px_ > (if what == "opening" or what == "kerb" then -2 elseif what == "aside" then -3.6 else -6) and px_ < 2) end
                local hole_, wasGround, wasProbe, wasResult, held_ = what == "bridge", answers["MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD"], answers["SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE"], answers["SHAPETEST::GET_SHAPE_TEST_RESULT"], 0
                if plain_ and not hole_ then answers["MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD"] = { "v3,buf,buf->b", function(px_, py_, pz_, out) buffer.writef32(out, 0, if what ~= "opening" and what ~= "swerve" and (px_ > 2 or px_ < (if what == "kerb" then -2 elseif what == "aside" then -3.6 else -6)) then 0.15 else 0) return true end } end      -- a kerb beside the road
                if hole_ then      -- an open bridge from 150 to 180 m: it waits in front of it, and goes on once it is closed
                    local over_ = false
                    answers["MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD"] = { "v3,buf,buf->b", function(px_, py_, pz_, out) buffer.writef32(out, 0, if hole_ and py_ > 150 and py_ < 180 then -9 else 0) return true end }
                    answers["SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE"] = { "v3,v3,i32,h,i32->i32", function(x1, y1, z1, x2, y2, z2) over_ = z1 - z2 > 5 and not (hole_ and y1 > 150 and y1 < 180) return 7 end }
                    answers["SHAPETEST::GET_SHAPE_TEST_RESULT"] = { "i32,buf,buf,buf,buf,b->i32", function(id, hit) buffer.writei32(hit, 0, if over_ then 1 else 0) return 2 end }
                end
                local walkers = if what == "foot" then { { x = 0, y = 52, walks = true } } else {}
                others = if arc_ then { { x = 0, y = 0, vx = 0, vy = 6, at = 62, r = 150, go = 6 }, (if what == "bend comes" then { x = 0, y = 0, vx = 0, vy = -14, at = 190, r = 146.4, go = -14 } else nil) } elseif what == "swerve" then { { x = -3.4, y = 200, vx = 0, vy = -11 } } elseif what == "boxed" then { { x = 0, y = 70, vx = 0, vy = 0 }, { x = -3.6, y = 70, vx = 0, vy = 0 }, { x = 0, y = 77, vx = 0, vy = 0 }, { x = -3.6, y = 77, vx = 0, vy = 0 } } elseif what == "stopped" then { { x = 0, y = 70, vx = 0, vy = 0 }, { x = 0, y = 77, vx = 0, vy = 0 }, { x = 0, y = 84, vx = 0, vy = 0 }, { x = 0, y = 91, vx = 0, vy = 0 }, { x = 0, y = 98, vx = 0, vy = 0 }, { x = 0, y = 105, vx = 0, vy = 0 } } elseif what == "row" then { { x = 0, y = 70, vx = 0, vy = 3 }, { x = 0, y = 79, vx = 0, vy = 3 }, { x = 0, y = 88, vx = 0, vy = 3 }, { x = 0, y = 97, vx = 0, vy = 3 }, { x = 0, y = 106, vx = 0, vy = 3 }, { x = 0, y = 115, vx = 0, vy = 3 } } elseif what == "opening" or what == "kerb" then { { x = 0, y = 70, vx = 0, vy = 3 }, { x = 0, y = 82, vx = 0, vy = 3 } } elseif what == "crosses" then { { x = 60, y = 60 + R, vx = -13, vy = 0 } } elseif what == "aside" then { { x = 1.2, y = 90, vx = 0, vy = 0 } } elseif what == "held" then { { x = -2.8, y = 67.7, vx = 0, vy = 0 } } elseif what == "far" then { { x = 0, y = 190, vx = 0, vy = 5 } } elseif what == "pass" then { { x = 0, y = 90, vx = 0, vy = 6 } } elseif what == "oncoming" then { { x = 0, y = 90, vx = 0, vy = 6 }, { x = -3.6, y = 260, vx = 0, vy = -14 } } elseif what == "over" then { { x = 90, y = 100, vx = -14, vy = 0 } } elseif what == "close" then { { x = 0, y = 47.5, vx = 0, vy = 0 } } else {}
                local seen_, jumps_ = 2, 0
                answers["VEHICLE::GET_CLOSEST_VEHICLE"][2] = function(x, y, _, r) for _, c in others do if (c.x - x) ^ 2 + (c.y - y) ^ 2 < r * r then return c end end return nil end
                answers["ENTITY::SET_ENTITY_COORDS_NO_OFFSET"][2] = function(_, x, y) jumps_ += 1; cx, cy, cv = x, y, 12 end
                answers["ENTITY::SET_ENTITY_HEADING"][2] = function(_, a) ca = a + math.pi / 2 end
                answers["ENTITY::_GET_ENTITIES_NEAR_POINT"][2] = function(x, y, z, far, set, k) seen_ = k; return 2 end
                answers["ITEMSETS::GET_ITEMSET_SIZE"][2] = function() return if seen_ == 1 then #walkers else #others end
                answers["MISC::_GET_PED_FROM_INDEXED_ITEM"] = { "i32->h", function(i) return walkers[i] end }
                answers["PED::IS_PED_IN_ANY_VEHICLE"] = { "h,b,b,b->b", function(h) return type(h) ~= "table" end }
                local va, gas, wheel, hand, brake_, padded = math.pi / 2, 0, 0, false, 0, 0
                answers["PAD::SET_CONTROL_VALUE_NEXT_FRAME"] = { "i32,u32,f32->b", function(g, n, value) padded += 1; assert(n ~= vise.joaat("INPUT_VEH_HORN"), "no horn: that sets off the nitrous"); if n == vise.joaat("INPUT_VEH_MOVE_LR") then wheel = -value elseif n == vise.joaat("INPUT_VEH_CAR_ACCELERATE") then gas = value elseif n == vise.joaat("INPUT_VEH_CAR_BRAKE") then brake_ = value else hand = true end return true end }
                answers["ENTITY::GET_ENTITY_COORDS"][2] = function(h) if type(h) == "table" then return h.x, h.y, 0 end return cx, cy, 0 end
                answers["ENTITY::GET_ENTITY_FORWARD_VECTOR"][2] = function(h) if type(h) == "table" then local l = math.sqrt((h.vx or 0) ^ 2 + (h.vy or 0) ^ 2); if l < 0.1 then return 0, 1, 0 end return h.vx / l, h.vy / l, 0 end return math.cos(ca), math.sin(ca), 0 end
                local wasSpeed = answers["ENTITY::GET_ENTITY_SPEED"][2]
                answers["ENTITY::GET_ENTITY_SPEED"][2] = function(h) if type(h) == "table" then return math.sqrt((h.vx or 0) ^ 2 + (h.vy or 0) ^ 2) end return cv end
                answers["ENTITY::GET_ENTITY_VELOCITY"] = { "h->v3", function() return math.cos(ca) * cv, math.sin(ca) * cv, 0 end }; answers["ENTITY::GET_ENTITY_SPEED"][2] = function(h) if type(h) == "table" then return math.sqrt((h.vx or 0) ^ 2 + (h.vy or 0) ^ 2) end return math.abs(cv) end
                answers["ENTITY::HAS_ENTITY_COLLIDED_WITH_ANYTHING"] = { "h->b", false }
                cx, cy, ca, cv, tx, ty, tv, sent, cleared = 0, if what == "close" then 40 else 0, math.pi / 2, if what == "close" then 0 else 14, 0, 300, 14, 0, 0
                way_('""'); line_('""'); for i = 1, 40 do if i % 5 == 1 then drive(how) end onTick(0.1) end
                local function off_() local best = 1e9; for i = 1, #line - 1 do local p, q = line[i], line[i + 1]; local ux, uy = q[1] - p[1], q[2] - p[2]; local f = math.clamp(((cx - p[1]) * ux + (cy - p[2]) * uy) / (ux * ux + uy * uy), 0, 1); best = math.min(best, math.sqrt((cx - p[1] - ux * f) ^ 2 + (cy - p[2] - uy * f) ^ 2)) end return best end
                local aired_, whom_ = 0, {}; answers["ENTITY::SET_ENTITY_NO_COLLISION_ENTITY"] = { "h,h,b->", function(h, a, f) if h == "mine" then h, a = a, h end assert(a == "mine" and f == false and ROUGH, "air"); aired_ += 1; h.air = true; whom_[h] = true end }
                local wide, ours_, near_, slow, back_, left_, let_, right_ = 0, 0, 99, 99, 0, 0, 0, 0
                for step = 1, 500 do
                    if step % 10 == 1 then
                        local at_, best = 1, 1e9
                        for i = 1, #line - 1 do local p, q = line[i], line[i + 1]; local ux, uy = q[1] - p[1], q[2] - p[2]; local f = math.clamp(((cx - p[1]) * ux + (cy - p[2]) * uy) / (ux * ux + uy * uy), 0, 1); local d = (cx - p[1] - ux * f) ^ 2 + (cy - p[2] - uy * f) ^ 2; if d < best - 0.01 then best, at_ = d, i end end
                        local say_ = {}; for i = at_, #line do table.insert(say_, string.format("%.1f,%.1f,0.0", line[i][1], line[i][2])) end; drive(how); line_('"' .. table.concat(say_, ";") .. '"')
                    end
                    if what == "back" and step == 60 then cv = -4 end
                    if what == "bridge" then if step < 260 then held_ = math.max(held_, cy) else hole_ = false end end
                    for _, c in others do if arc_ then c.at += c.go * 0.05; local a = c.at / 150; c.vx, c.vy = -math.sin(a) * c.go, math.cos(a) * c.go; c.x, c.y = -150 + c.r * math.cos(a), c.r * math.sin(a) continue end if what == "swerve" then c.vx = if c.y - cy < math.max(45, 1.2 * (11 + (swerveV or 0))) and c.x < -0.8 then 3 else 0; swerveV = if swerveY then (cy - swerveY) / 0.05 else 0; swerveY = cy end c.x += c.vx * 0.05; c.y += c.vy * 0.05; if string.sub(what, 1, 5) == "queue" and step > 160 then c.vy = 6 end end
                    if string.sub(what, 1, 5) == "queue" and ours_ == 1 and #others == 0 then others = { { x = 0, y = cy + 32, vx = 0, vy = 0 } }; if what == "queue held" then table.insert(others, { x = -3.6, y = cy + 33, vx = 0, vy = 0 }) end end
                    if what == "foot" and step > (if ROUGH then 60 else 100) then walkers[1].x += 1.5 * 0.05 end
                    padded, gas, brake_, hand = 0, 0, 0, false
                    onTick(0.05)
                    if padded > 0 then
                        ours_ += 1; back_ = 0
                        ca += cv * math.tan(math.rad(wheel * 34 / (1 + cv / 40))) / 2.8 * 0.05
                        if brake_ > 0 and cv < 0.3 then cv = math.max(-3, cv - brake_ * 4 * 0.05) else local n_ = cv + (gas * 7 - brake_ * 9 - (if hand then 9 else 0.5) * math.sign(cv)) * 0.05; cv = if brake_ > 0 or hand then math.max(if cv < 0 then cv + 0.2 else 0, n_) else n_ end
                        if out_ and cx > -0.5 then out_ = false elseif not out_ and cx < -1 then out_ = true; swaps_ += 1 end; went_ = math.min(went_, math.sqrt((cx + 150) ^ 2 + cy ^ 2)); left_ = math.min(left_, cx); right_ = math.max(right_, cx)
                        wide = math.max(wide, off_()); slow = math.min(slow, cv)
                        for _, c in others do
                            -- along and beside that car, as it drives itself
                            local l_ = math.sqrt(c.vx ^ 2 + c.vy ^ 2); local ux, uy = if l_ > 0.1 then c.vx / l_ else 0, if l_ > 0.1 then c.vy / l_ else 1
                            local along_, beside_ = math.abs((cx - c.x) * ux + (cy - c.y) * uy), math.abs((cx - c.x) * uy - (cy - c.y) * ux)
                            if c.air and along_ < 4 then thin_ = math.min(thin_, beside_) end
                            if c.air then c.air = false else near_ = math.min(near_, if what == "held" then math.sqrt((cx - c.x) ^ 2 + (cy - c.y) ^ 2) elseif what == "over" then math.max(math.abs(c.x - cx), math.abs(c.y - cy)) - 3.4 elseif beside_ < 1.9 then math.max(0, along_ - 4.8) elseif along_ < 4.8 then beside_ else 99) end      -- air: no collision with it this frame
                        end
                        for _, c in walkers do if c.air then c.air = false continue end near_ = math.min(near_, math.sqrt((c.x - cx) ^ 2 + (c.y - cy) ^ 2)) end
                    else back_ += 1; if ours_ > 0 then let_ += 1 end end
                    if math.abs(cx) > 110 or cy > 420 then break end
                    cx += cv * math.cos(ca) * 0.05; cy += cv * math.sin(ca) * 0.05
                end
                print(string.format("  street, %s: %d on the controls, %d not, %.1f m beside, %.1f m/s at the slowest, %.1f m from others, %.1f m to the left, at %.0f, %.0f, %.1f m/s", what, ours_, let_, wide, slow, near_, -left_, cx, cy, cv))
                assert(ours_ > 40 and let_ < 2 + jumps_ * 8 and near_ > (if what == "swerve" or (ROUGH and what == "queue held") then 2.1 elseif what == "foot" then (if ROUGH then 1.3 else 2.5) elseif what == "over" then 0.9 elseif what == "close" then 1.5 elseif plain_ or arc_ then 2.4 elseif what == "aside" then 2 elseif what == "held" then 3.2 elseif what == "crosses" then 1.2 else 2.9), "street, " .. what)
                if arc_ then print(string.format("    %s: %.1f m to the inside", what, 150 - went_)); assert(if not ROUGH then went_ > 149 elseif STUCK and what == "bend" then went_ < 147.2 and went_ > 145 else true, "street, past it in the bend, only in Yeet mode") elseif not ROUGH and (what == "row" or what == "opening") then assert(near_ > 3, "street, no opening without Yeet mode") elseif what == "swerve" then assert(cy > 290, "street, round one that comes at us") elseif what == "boxed" then assert(if STUCK then jumps_ == 0 and aired_ > 0 elseif ROUGH then jumps_ == 0 and aired_ > 20 and cy > 290 else jumps_ == 0 and cy < 70, "street, boxed in: through them in Yeet mode only") elseif what == "stopped" then assert(cy > 290 and (not ROUGH or slow > 1), "street, past those that stand still, without standing still itself") elseif what == "row" then assert(cy > 290 and left_ < -2.2 and left_ > -5, "street, past the whole row") elseif what == "opening" then assert(right_ > 2.4 and right_ < 4.2 and cy > 290, "street, through the opening") elseif what == "kerb" then assert(right_ < 0.6 and left_ > -0.6, "street, not over the kerb") elseif plain_ then assert(cy > 290 or what == "close" or (what == "bridge" and cy > 185), "street, on"); assert(if ROUGH and not STUCK and what == "close" then aired_ > 0 and cy > 290 elseif what == "far" or what == "aside" then true elseif what == "pass" or what == "oncoming" or what == "close" then left_ < -3 and left_ > -5 else left_ > -0.5, "street, past it") elseif what == "queue" or what == "queue right" then assert(wide < 4.3 and wide > 3 and slow > 2 and math.abs(cx) > 60, "street, past the queue and round the corner") else assert(wide < (if what == "crosses" or (ROUGH and what == "queue held") then 4.3 elseif what == "held" then 9 elseif ROUGH then 3.5 else 1.6) and math.abs(cx) > 60 and (what ~= "queue held" or (if ROUGH then slow > 2 else slow < 1)), "street, the turn") end
                do local n_ = 0; for _ in whom_ do n_ += 1 end; print(string.format("    %s: %d of them were air", what, n_)) end
                if what == "boxed" and STUCK then print(string.format("    boxed: at least %.1f m from the middle of those it went through, %.1f m/s", thin_, slow)); assert(thin_ > 1.35 and cy > 290, "street, stuck: round them all the same") end
                if what == "aside" then assert(aired_ == 0 and cy > 290 and slow > 1, "street, just past one that stands half aside") end
                if what == "held" and STUCK then assert(aired_ == 0 and math.abs(cx) > 100, "street, round one that stands in the turn") end
                if what == "far" and STUCK then print(string.format("    far: moved over %d times, %.1f m/s at the slowest", swaps_, slow)); assert(swaps_ == 1 and left_ < -2.4, "street, one far ahead: over once, and past") end
                if what == "crosses" or what == "foot" then assert((aired_ > 0) == (ROUGH and not STUCK) or (what == "crosses" and aired_ == 0 and near_ > 5), "street, not sure: through it in Yeet mode only, " .. what) end      -- crosses: quick enough to be past before it comes is better still
                if STUCK and what ~= "boxed" then assert(aired_ == 0, "street, solid as long as it is not stuck, " .. what) end
                assert(jumps_ == 0 or what == "boxed" or what == "bridge" or what == "queue held", "street, a jump without need")
                if what == "close" then assert(cy > 100, "street, out from behind it") end
                if what == "bridge" then
                    print(string.format("  street, bridge: waits at %.0f m of 150, then on to %.0f", held_, cy))
                    assert(if ROUGH then jumps_ == 1 and held_ > 160 else held_ > 110 and held_ < 135 and slow < 0.5, "street, waits for the bridge, or jumps over it")
                    answers["MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD"], answers["SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE"], answers["SHAPETEST::GET_SHAPE_TEST_RESULT"] = wasGround, wasProbe, wasResult
                end
                answers["MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD"] = wasGround
                answers["PATH::IS_POINT_ON_ROAD"][2] = onRoad
                for i = 1, 30 do if i % 5 == 1 then drive(how) end onTick(0.1) end
                answers["PAD::SET_CONTROL_VALUE_NEXT_FRAME"], answers["ENTITY::GET_ENTITY_VELOCITY"], answers["ENTITY::GET_ENTITY_COORDS"][2], answers["ENTITY::HAS_ENTITY_COLLIDED_WITH_ANYTHING"] = wasPad, wasVel, wasSpot, wasHit
                answers["PED::IS_PED_IN_ANY_VEHICLE"], answers["MISC::_GET_PED_FROM_INDEXED_ITEM"], answers["ITEMSETS::GET_ITEMSET_SIZE"][2], answers["ENTITY::_GET_ENTITIES_NEAR_POINT"][2], answers["ENTITY::GET_ENTITY_SPEED"][2] = wasIn, wasFoot, wasSize, wasNear, wasSpeed; others = {}; line_('""')
            end
            for _, open_ in { true, false } do -- two slow ones side by side: past them over the hard shoulder on the right, and back in before the barrier on it. Without a shoulder it stays behind
                local ground, probe, result, onRoad = answers["MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD"], answers["SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE"], answers["SHAPETEST::GET_SHAPE_TEST_RESULT"], answers["PATH::IS_POINT_ON_ROAD"][2]
                local blocked = false
                answers["MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD"] = { "v3,buf,buf->b", function(x, y, z, out) buffer.writef32(out, 0, if x > 5.5 then 2 else 0); return true end }
                answers["SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE"] = { "v3,v3,i32,h,i32->i32", function(x1, y1, z1, x2, y2) blocked = (not open_ and math.max(x1, x2) > 2.2) or (math.max(x1, x2) > 2.2 and y1 < 1100 and y2 > 900); return 9 end }
                answers["SHAPETEST::GET_SHAPE_TEST_RESULT"] = { "i32,buf,buf,buf,buf,b->i32", function(id, hit) buffer.writei32(hit, 0, if blocked then 1 else 0); return 2 end }
                answers["PATH::IS_POINT_ON_ROAD"][2] = function(x) return x > -6.2 and x < 2.2 end
                local wasSpot = answers["ENTITY::GET_ENTITY_COORDS"][2]
                answers["ENTITY::GET_ENTITY_COORDS"][2] = function(h) if type(h) == "table" then return -h.o, h.s, 0 end return cx, cy, 0 end
                answers["ENTITY::GET_ENTITY_FORWARD_VECTOR"][2] = function(h) if type(h) == "table" then return 0, 1, 0 end return math.cos(ca), math.sin(ca), 0 end
                cx, cy, ca, cv, tx, ty, tv, sent, cleared = 0, 0, math.pi / 2, 20, 0, 100, 20, 0, 0
                others = { { s = 110, o = 0, v = 10 }, { s = 112, o = 4, v = 10 } }; way_('""'); for i = 1, 25 do if i % 5 == 1 then drive(how) end onTick(0.1) end; cleared = 0
                local far, bumps, wall_, turned_ = 0, 0, 0, 0
                for step = 1, 600 do
                    if step % 5 == 1 then local say_, l = {}, if cx < -2.4 then -4 else 0; for s = cy, cy + 300, 20 do table.insert(say_, string.format("%.1f,%.1f", l, s)) end; drive(how); way_('"' .. table.concat(say_, ";") .. '"') end
                    onTick(0.1)
                    for _, c in others do c.s += c.v * 0.1; if math.abs(c.s - cy) < 4.6 and math.abs(-c.o - cx) < 1.9 then bumps += 1 end end
                    if cx > 2.2 and cy > 900 and cy < 1100 then wall_ += 1 end
                    if sent > 0 then local a = (math.atan2(ty - cy, tx - cx) - ca + math.pi) % (2 * math.pi) - math.pi; local w = math.clamp(a * 1.5, -0.5, 0.5); ca += w * 0.1; turned_ = math.max(turned_, math.abs(w)); cv = math.clamp(tv, cv - 0.8, cv + 0.6) end
                    cx += cv * math.cos(ca) * 0.1; cy += cv * math.sin(ca) * 0.1; far = math.max(far, cx)
                end
                print(string.format("  shoulder %s: at most %.1f m to the right, %.0f m on, the slow ones at %.0f, %d bumps, %d in the barrier, at x %.1f, steering at most %.2f", if open_ then "free" else "blocked", far, cy, others[1].s, bumps, wall_, cx, turned_))
                assert(bumps == 0 and wall_ == 0 and turned_ < 0.35, "the shoulder"); assert(if open_ then far > 3 and far < 4.6 and cy > others[1].s + 50 and cx < 1.5 else far < 1.5 and cy < others[1].s, "the shoulder, passed or not")
                answers["MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD"], answers["SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE"], answers["SHAPETEST::GET_SHAPE_TEST_RESULT"], answers["PATH::IS_POINT_ON_ROAD"][2], answers["ENTITY::GET_ENTITY_COORDS"][2] = ground, probe, result, onRoad, wasSpot; others = {}
            end
            answers["ENTITY::GET_ENTITY_COORDS"][2], answers["ENTITY::GET_ENTITY_FORWARD_VECTOR"][2], answers["TASK::TASK_VEHICLE_DRIVE_STRAIGHT_TO_POINT"][2], answers["ENTITY::GET_ENTITY_SPEED"][2] = wasAt, wasWay, wasGo, wasSpeed
            do local old, pushes = answers["VEHICLE::SET_VEHICLE_FORWARD_SPEED"][2], 0; answers["VEHICLE::SET_VEHICLE_FORWARD_SPEED"][2] = function(c, s) if s == 4 then pushes += 1 end return if type(old) == "function" then old(c, s) else old end
                way_('""'); v = 0; others = {}; drive('"2 0"'); for i = 1, 90 do if i % 5 == 1 then drive('"2 0"') end onTick(0.1) end; assert(pushes >= 1, "a push when it stands still with nobody in front"); print("  pushes: " .. pushes)
                for _, full in { false, true } do -- the start: standing still it does not begin, so a push there too; not into somebody
                    drive('"0"'); auto = false; pushes = 0; v = 0; others = if full then { { s = 7, o = 0, v = 0 } } else {}
                    local at_, way_2, go_ = answers["ENTITY::GET_ENTITY_COORDS"][2], answers["ENTITY::GET_ENTITY_FORWARD_VECTOR"][2], answers["ENTITY::GET_ENTITY_SPEED"][2]
                    answers["ENTITY::GET_ENTITY_COORDS"][2] = function(h) if type(h) == "table" then return h.o, h.s, 0 end return 0, 0, 0 end; answers["ENTITY::GET_ENTITY_FORWARD_VECTOR"][2] = function() return 0, 1, 0 end; answers["ENTITY::GET_ENTITY_SPEED"][2] = function() return 0 end
                    for i = 1, 400 do if i % 5 == 1 then drive('"2 0"') end onTick(0.1) end
                    print("  start, " .. (if full then "somebody in front: " else "free: ") .. pushes .. " pushes, still asked for: " .. tostring(overridden))
                    if full then assert(pushes == 0 and overridden, "no push into somebody") else assert(pushes >= 1, "a push at the start") end
                    answers["ENTITY::GET_ENTITY_COORDS"][2], answers["ENTITY::GET_ENTITY_FORWARD_VECTOR"][2], answers["ENTITY::GET_ENTITY_SPEED"][2] = at_, way_2, go_
                end
                auto = true; others = {}
                answers["VEHICLE::SET_VEHICLE_FORWARD_SPEED"][2] = old end
            way_('""'); others = {}; v = 0; road = "left"; auto = true; drive('"0"'); drives(3, false); auto = true
        end
        local halts, frees, key = {} :: any, 0, false      -- at the end it comes to a standstill, unless the player drives
        answers["VEHICLE::BRING_VEHICLE_TO_HALT"] = { "h,f32,i32,b,b->", function(c, far, s) assert(c == "mine" and s == 1); table.insert(halts, far) end }
        answers["VEHICLE::STOP_BRINGING_VEHICLE_TO_HALT"] = { "h->", function(c) assert(c == "mine"); frees += 1 end }
        v = 14; how = '"2 200"'; drives(1, true); frees = 0; drive('"0"'); assert(#halts == 1 and halts[1] == 14); drives(7, false); assert(#halts == 1 and frees == 0)
        auto = true; drives(1, true); drive('"0"'); assert(#halts == 2); keys["input_veh_car_brake"] = true; drives(0.2, false); assert(frees == 1); keys = {}
        do local was_ = frees; auto = true; drives(1, true); drive('"0"'); assert(#halts == 3); keys["input_veh_car_accelerate"] = true; drives(0.4, false); assert(frees == was_, "our own gas is not the player"); keys = {}; drives(1, false); assert(frees == was_)
            keys["input_veh_car_accelerate"] = true; drives(0.2, false); assert(frees == was_ + 1, "the player's gas is"); keys = {}; table.remove(halts) end
        auto = true; drives(1, true); v = 0; drive('"0"'); assert(#halts == 2)      -- stands already
        auto = true; drives(1, true); v = 14; keys["input_veh_exit"] = true; drives(2, true); assert(#halts == 2); keys = {}; v = 0
        auto = true; how = '"2 200"'; drives(1, true); others = {}
        answers["VEHICLE::SET_VEHICLE_FORWARD_SPEED"][2] = function(c, s) backs += 1; assert(c == "mine" and s == -4) end
    end
    answers["ENTITY::GET_ENTITY_COORDS"], answers["ENTITY::GET_ENTITY_SPEED"] = oldAt, oldSpeed
    how = '"1"'; drive(how); drives(1, true); assert(quick == 0 and #style == 0)
    how = '"2 200"'; drives(1, true); drive('"0"'); drives(1, false); assert(#style == 0 and not overridden)
    auto = true; drives(1, true); drive('"0"'); how = '"1"'; auto = true; drives(1, true); assert(quick == 0); drive('"0"'); auto = false
    -- the minimap on foot
    local maps = {} :: any; answers["MAP::_SET_SHOW_MINIMAP_OVERRIDE"] = { "b->", function(v) table.insert(maps, v) end }
    mapAsk('"0"'); assert(#maps == 0); for _ = 1, 6 do mapAsk('"1"'); drives(0.5, true) end; assert(#maps == 1 and maps[1] == true); mapAsk('"0"'); assert(#maps == 2 and maps[2] == false)
    mapAsk('"1"'); drives(3, true); assert(#maps == 4 and maps[4] == false)                       -- nobody asks any more
end
do local function shows(text, wanted) stops('{"mode":1,"s":"-1201,677,1;0,0","since":-1.00}'); trip(text); listed(0.1); assert(has(wanted), wanted); inside() end      -- the time of arrival
    local clock, half = answers["CLOCK::GET_CLOCK_HOURS"], answers["MISC::_SHOULD_USE_24_HOUR_CLOCK"]
    clock[2] = 23; shows('"104.3 km, about 60 min"', "104.3 km, 60 min, arrive 05:40"); half[2] = false; shows('"104.3 km, about 60 min"', "104.3 km, 60 min, arrive 5:40 am"); clock[2] = 5; shows('"9.0 km, about 14 min"', "9.0 km, 14 min, arrive 12:40 pm"); half[2] = true
    shows('"900 m, under a min"', "900 m, under a min"); answers["CLOCK::GET_MILLISECONDS_PER_GAME_MINUTE"][2] = 0; shows('"9.0 km, about 14 min"', "9.0 km, about 14 min"); answers["CLOCK::GET_MILLISECONDS_PER_GAME_MINUTE"][2] = 2000; clock[2] = 9 end
if not ROUGH then assert(driven > 0); for _, l in logs do assert(string.find(l, "%-?%d+, %-?%d+") == nil, "a place in the log without Dev mode: " .. l) end end      -- the promise in the guide
LAWTEST(); print("popup script: all checks passed")
