-- Reusable segment: load the post-intro checkpoint, then move right.
-- 0x0200 is the horizontal position/camera; the movement check is the real
-- assertion. 0x0048 is a state flag observed at 0 after the intro.
print("s_menu", wram_summary())
savestate.load("C:/Project/thg-build/route-cps10/01_start.sav")
wait_frames(10)

press({A = true}, 4, 30)
local ok, waited = wait_until(function() return read_u16(0x0048) == 0 end, 300, 4)
print("state_ready", ok, waited)
check("state_ready", ok)

local x0 = read_u16(0x0200)
press({Right = true}, 120, 30)
local x1 = read_u16(0x0200)
print("x_before_after", x0, x1)
check("moved_right", x1 > x0)
save_state("C:/Project/thg-build/route-cps10/menu_move.sav")
print("s_done")