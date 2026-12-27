-- Full smoke route: title -> Start -> intro -> readiness check -> move right.
-- The 600/300-frame waits are bootstrap fallbacks. 0x0048 is a state flag
-- observed at 0 after the intro (a readiness condition, not a proven menu
-- toggle); 0x0200 is the horizontal position/camera and is the real movement
-- assertion.
print("s_start", wram_summary())
wait_frames(600)
print("s_title", wram_summary())
save_state("C:/Project/thg-build/route-cps10/title.sav")

press({Start = true}, 4, 300)
print("s_started", wram_summary())
save_state("C:/Project/thg-build/route-cps10/started.sav")

for i = 1, 8 do
  press({A = true}, 4, 60)
  print("s_A" .. i, wram_summary())
end
print("s_menu", wram_summary())
save_state("C:/Project/thg-build/route-cps10/01_start.sav")

press({A = true}, 4, 30)
local ok, waited = wait_until(function() return read_u16(0x0048) == 0 end, 300, 4)
print("intro_ready", ok, waited)
check("intro_ready", ok)

local x0 = read_u16(0x0200)
press({Right = true}, 120, 30)
local x1 = read_u16(0x0200)
print("x_before_after", x0, x1)
check("moved_right", x1 > x0)
save_state("C:/Project/thg-build/route-cps10/menu_move.sav")
print("s_done")