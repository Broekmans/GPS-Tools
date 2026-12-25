-- Runs scripts/gps_tools_ui.luau with stand-ins for VISE. To run: put the script in place of the SCRIPT line and run the result with luau.
local draws, huds, handler, stops, logs = {}, {}, nil :: any, nil :: any, {}
local told, onTick, broken = {}, nil :: any, false
local answers = { ["PLAYER::PLAYER_PED_ID"] = { "->h", "ped" }, ["ENTITY::GET_ENTITY_COORDS"] = { "h,b->v3", -1201.077, 356.5358, 0.9 },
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
local drive, driven, overridden, auto, stopped, keys, unload = nil :: any, 0, false, false, 0, {} :: any, nil :: any
local trip, naming, named = nil :: any, nil :: any, nil :: any
local road, hudDraw, lineDraws, camera = nil :: any, nil :: any, {}, { 0, 0, 5 }
local os, debug, task, coroutine, io, loadstring, game, workspace, shared, script = nil      -- VISE has none of these, so the script may not use them
answers["0x42128CC45D5AE796"] = { "u64,u32->b", true }
local vise = { gameui = { texture_set = function(k) assert(k == "0x6D1CC0F2D54799BB"); return setThere end }, events = { on = function(n, f) if n == "gps_tools:popup" then handler = f elseif n == "gps_tools:road" then road = f elseif n == "gps_tools:trip" then trip = f elseif n == "gps_tools:drive" then drive = f elseif n == "gps_tools:name" then naming = f else assert(n == "gps_tools:stops"); stops = f end; return 1 end, off = function() end, emit = function(n, p) if n == "gps_tools:named" then named = p; return elseif n == "gps_tools:driven" then driven += 1; return end; assert(n == "gps_tools:player"); table.insert(told, p) end },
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
        local a = answers[n]; assert(a and a[1] == sig, n); return table.unpack(a, 2) end },
    on_tick = function(f) onTick = f end, joaat = function(n) return n end, on_unload = function(f) unload = f end, log = function(s) table.insert(logs, s) end }
do
--SCRIPT--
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
onTick(0.02); assert(#told == 1 and told[1] == "-1201.08 356.54 1 2", told[1])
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
local function drives(seconds, heard) local was = driven; for _ = 1, seconds * 10 do if heard and driven == was then drive('"1"') end; onTick(0.1) end end      -- the plugin stops asking once it is told
local function says(t) draws = {}; huds[2](0.3); assert(has(t), t); huds[2](9) end
drive('"0"'); drives(1); assert(driven == 0 and stopped == 0 and not overridden)                 -- nothing was on: nothing is touched
drive('"1"'); assert(overridden); auto = true; drives(1, true); says("On. Steer or hold the brake to take over"); onTick(60); drives(30, true); assert(overridden and driven == 0)      -- the map was open for a minute
auto = false; drives(2, true); auto = true; drives(2, true); assert(overridden)                  -- a new route: it waits a moment
drive('"0"'); assert(not overridden and stopped == 1 and driven == 1); says("Off")
for i, k in { "input_veh_brake", "input_veh_car_brake", "input_veh_handbrake", "input_veh_car_handbrake", "input_veh_exit", "input_veh_move_left_only", "input_veh_move_right_only" } do
    drive('"1"'); auto = true; keys[k] = true; drives(0.5, true); assert(overridden, k); drives(1.5, true); keys[k] = nil; drive('"0"'); assert(not overridden and driven == 1 + i, k); says("Off, you drive")
end
drive('"1"'); auto = true; drives(2, true); for _ = 1, 5 do keys["input_veh_brake"] = true; drives(0.4, true); keys["input_veh_brake"] = nil; drives(0.2, true) end; assert(overridden); drive('"0"')      -- taps on the brake: the game's own slower
driven, stopped = 0, 0; drive('"1"'); auto = true; drives(3); assert(not overridden and driven == 1 and stopped == 1)      -- the plugin is gone
drive('"1"'); drives(5, true); assert(overridden); for _ = 1, 15 do if overridden then drives(0.1, true) end end; assert(not overridden and driven == 2); says("Not possible with this vehicle or here")
drive('"1"'); auto = true; drives(1, true); answers["PED::IS_PED_IN_ANY_VEHICLE"][2] = false; onTick(0.1); assert(not overridden and driven == 3); says("Off, you left the car")
drive('"1"'); assert(not overridden and driven == 4 and stopped == 3); says("Get in a car first, then choose it on the map again")
answers["PED::IS_PED_IN_ANY_VEHICLE"][2] = true; drive('"1"'); assert(overridden); unload(); assert(not overridden and stopped == 4)      -- nothing stays on
print("popup script: all checks passed")
