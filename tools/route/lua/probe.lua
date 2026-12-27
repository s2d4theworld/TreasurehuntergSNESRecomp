-- First input probe: let the title settle, press Start, then A, and report the
-- WRAM hash before/after so we can tell whether input reaches the game.
print("probe_start", wram_summary())
wait_frames(300)
print("idle300", wram_summary())
press({Start = true}, 4, 60)
print("after_start", wram_summary())
press({A = true}, 4, 60)
print("after_A", wram_summary())
print("probe_done")