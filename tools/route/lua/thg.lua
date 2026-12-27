-- Shared helpers for Treasure Hunter G route segments.
-- The Lua bridge exposes WRAM as mainmemory (0..0x1ffff) and one simulated
-- frame per emu.frameadvance() inside a run coroutine.

local function wram_hash()
  local h = 2166136261
  -- Sample, don't read every byte: the bridge caps each call at 100k Lua
  -- instructions, and a full 128 KiB loop blows it.
  local ranges = { {0, 0x8000}, {0xE000, 0x10000} }
  local stride = 16
  for _, r in ipairs(ranges) do
    for off = r[1], r[2] - 1, stride do
      local b = mainmemory.readbyterange(off, 1)
      h = (h * 31 + b[0]) % 2147483647
    end
  end
  return h
end

local NONE = {
  A = false, B = false, X = false, Y = false,
  L = false, R = false, Start = false, Select = false,
  Up = false, Down = false, Left = false, Right = false,
}

function wait_frames(n)
  for i = 1, n do emu.frameadvance() end
end

function release()
  joypad.set(NONE, 1)
end

function press(buttons, hold_frames, release_frames)
  hold_frames = hold_frames or 4
  release_frames = release_frames or 30
  for i = 1, hold_frames do joypad.set(buttons, 1); emu.frameadvance() end
  for i = 1, release_frames do joypad.set(NONE, 1); emu.frameadvance() end
end

function wram_summary()
  return string.format("frame=%d hash=%d", emu.framecount(), wram_hash())
end

function save_state(path)
  savestate.save(path)
  emu.frameadvance()
end

function read_u8(addr)
  local b = mainmemory.readbyterange(addr, 1)
  return b[0]
end

function read_u16(addr)
  local b = mainmemory.readbyterange(addr, 2)
  return b[0] + b[1] * 256
end

function wait_until(pred, timeout, interval)
  timeout = timeout or 300
  interval = interval or 4
  local waited = 0
  while waited < timeout do
    if pred() then return true, waited end
    for i = 1, interval do emu.frameadvance() end
    waited = waited + interval
  end
  return false, waited
end

function check(name, cond)
  if not cond then error("CHECK FAILED: " .. name) end
  print("check ok: " .. name)
end