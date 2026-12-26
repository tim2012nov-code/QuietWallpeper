-- ищет вшитые чёрные полосы (с любых сторон) и обрезает их
local mp = require "mp"
local timers = {}
local saved_hw = nil

local function stop()
  for _, t in ipairs(timers) do t:kill() end
  timers = {}
  if saved_hw then
    mp.commandv("vf", "remove", "@cd")
    mp.set_property("hwdec", saved_hw)
    saved_hw = nil
  end
end

local function check()
  local m = mp.get_property_native("vf-metadata/cd") or {}
  local w, h = tonumber(m["lavfi.cropdetect.w"]), tonumber(m["lavfi.cropdetect.h"])
  local x, y = tonumber(m["lavfi.cropdetect.x"]), tonumber(m["lavfi.cropdetect.y"])
  local W, H = mp.get_property_number("width"), mp.get_property_number("height")
  if not (w and h and x and y and W and H) then return end
  if w < W * 0.3 or h < H * 0.3 then return end -- мелкий объект на чёрном, не трогаем
  local function even(pos, size, full)
    return math.abs(pos - (full - size - pos)) <= math.max(8, full * 0.02)
  end
  -- каждую ось проверяем отдельно: режем только симметричные полосы
  if W - w <= 8 or not even(x, w, W) then w, x = W, 0 end
  if H - h <= 8 or not even(y, h, H) then h, y = H, 0 end
  if w == W and h == H then
    mp.set_property("video-crop", "")
  else
    mp.set_property("video-crop", string.format("%dx%d+%d+%d", w, h, x, y))
    mp.msg.info("crop " .. w .. "x" .. h .. "+" .. x .. "+" .. y)
  end
end

mp.register_event("file-loaded", function()
  stop()
  mp.set_property("video-crop", "")
  saved_hw = mp.get_property("hwdec")
  mp.set_property("hwdec", "no")
  mp.commandv("vf", "add", "@cd:lavfi=[cropdetect=limit=0.1:round=2:skip=0:reset=0]")
  -- reset=0: область только растёт, поздние проверки исправляют тёмное начало
  for _, s in ipairs({2, 6, 15}) do
    table.insert(timers, mp.add_timeout(s, check))
  end
  table.insert(timers, mp.add_timeout(16, stop))
end)

mp.register_event("end-file", stop)
