local maxjumps = 2
local numjumps = 0
local jumpforce = 600
local speed = 400
local wasground = false
local wantleft = false
local wantright = false

local function reset()
    wantleft = false
    wantright = false
    wasground = la.playeronground()
    if wasground then
        numjumps = 0
    end
end

local function left()
    wantleft = true
    if la.playeronground() then
        la.setplayervelx(-speed)
    end
end

local function right()
    wantright = true
    if la.playeronground() then
        la.setplayervelx(speed)
    end
end

local function jump(zerox)
    if numjumps >= maxjumps then
        return
    end

    la.setplayervely(-jumpforce)
    if zerox then
        if numjumps ~= 0 then
            la.setplayervelx(0)
        end
    else
        local dir = 0
        if wantright then dir = 1 end
        if wantleft then dir = -1 end
        la.setplayervelx(dir * speed)
    end
    numjumps = numjumps + 1
end

local SPACE <const> = 0x20
local LEFT <const> = 0x25
local RIGHT <const> = 0x27
local DOWN <const> = 0x28

return function()
    reset()
    if la.keydown(RIGHT) then right() end
    if la.keydown(LEFT) then left() end
    if la.keyhit(SPACE) then jump(la.keydown(DOWN)) end
end
