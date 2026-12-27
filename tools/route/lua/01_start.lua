-- Smoke route: title -> Start -> opening, saving checkpoints and pressing A.
-- Fixed 600-frame title wait is a bootstrap fallback; replace with a memory
-- check once the title/state variable is known.
print("s_start", wram_summary())
wait_frames(600)
print("s_title", wram_summary())
save_state("C:/Project/thg-build/route-cps2/title.sav")

press({Start = true}, 4, 300)
print("s_started", wram_summary())
save_state("C:/Project/thg-build/route-cps2/started.sav")

for i = 1, 8 do
  press({A = true}, 4, 60)
  print("s_A" .. i, wram_summary())
end
print("s_done")