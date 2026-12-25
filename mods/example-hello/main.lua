-- The example from MODDING.md. It only watches and draws, so it is safe in every mode: alone, in co-op, in a race.
-- Das Beispiel aus MODDING.md. Es schaut nur zu und zeichnet, ist also ueberall erlaubt: allein, im Koop, im Race.

-- 1. Set up. main.lua runs from top to bottom when the hub opens and again when a game starts.
-- 1. Vorbereiten. main.lua laeuft von oben nach unten durch, im Hub und noch einmal beim Start eines Spiels.
local function rgb(r, g, b) return r + g * 32 + b * 1024 end        -- each 0 to 31 / je 0 bis 31
local DARK, WHITE, GOLD = rgb(2, 3, 5), rgb(31, 31, 31), rgb(31, 25, 7)

local starts                                                        -- how often it was started / wie oft gestartet wurde
local hello = 240                                                   -- frames left, 60 a second / Bilder, 60 je Sekunde
local label, shown = "", 0

local function box(x, y, text, colour)
  oracles.draw_rect(x - 3, y - 1, #text * 8 + 6, 18, DARK)
  oracles.draw_text(x, y, text, colour)
end

-- 2. Whenever Link enters another room. / 2. Immer, wenn Link einen anderen Raum betritt.
oracles.on_room_change(function(room)
  local r = oracles.room()
  if not r then return end
  label = string.format("ROOM %d %02X", r.group, room)
  shown = 90
end)

-- 3. Once per picture: draw all that is to be seen, every time. / 3. Je Bild einmal: jedes Mal alles neu zeichnen.
oracles.on_frame(function()
  local camera = oracles.camera()
  if not camera or not camera.room_x then return end                -- a menu or a scene / ein Menue oder eine Szene
  if not starts then                                                -- kept in store.ini / bleibt in store.ini
    starts = (oracles.load("starts") or 0) + 1
    oracles.store("starts", starts)
  end
  local width = oracles.screen()                                    -- 160, 230 or 256 / 160, 230 oder 256
  if hello > 0 then
    hello = hello - 1
    local text = "HELLO LINK " .. starts
    box((width - #text * 8) // 2, 30, text, GOLD)
  end
  if shown > 0 then
    shown = shown - 1
    box(width - #label * 8 - 6, 122, label, WHITE)
  end
end)

oracles.log("example-hello ready")
