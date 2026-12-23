-- The game passes a fresh snapshot. No engine objects or global saves are required.
local Badge = {}
Badge.__index = Badge

function Badge:extend()
    local child = {}
    child.__index = child
    return setmetatable(child, { __index = self })
end

function Badge:new(title, goal)
    return setmetatable({ title = title, goal = goal }, self)
end

function Badge:describe(state)
    local count, hint = self:progress(state)
    return {
        title = self.title,
        hint = hint,
        count = math.min(count, self.goal),
        goal = self.goal,
        earned = count >= self.goal
    }
end

local Routes = Badge:extend()
function Routes:apply(s, e)
    if e.site == 0 or e.site == 1 then
        s.routes = s.routes | (1 << e.site)
    end
end

function Routes:progress(s)
    local count = (s.routes & 1) + ((s.routes >> 1) & 1)
    if s.routes == 1 then return count, "再到 B 点完成安放" end
    if s.routes == 2 then return count, "再到 A 点完成安放" end
    return count, "在 A、B 各完成一次安放"
end

local Streak = Badge:extend()
function Streak:apply(s, e)
    s.streak = e.won and s.streak + 1 or 0
    s.best = math.max(s.best, s.streak)
end

function Streak:progress(s)
    return s.best, "同一场内连赢两回合"
end

local Trophy = Badge:extend()
function Trophy:apply(s, e)
    if e.finished then
        s.played = s.played + 1
        if e.won then s.wins = s.wins + 1 end
    end
end

function Trophy:progress(s)
    return s.wins, "赢下一场比赛"
end

local Season = {}
Season.__index = Season
function Season:new()
    local goals = {
        Routes:new("双区足迹", 2),
        Streak:new("乘胜追击", 2),
        Trophy:new("首场胜利", 1)
    }
    return setmetatable({ goals = goals }, self)
end

function Season:evaluate(state, event)
    local cards, unlocked = {}, {}
    for i, goal in ipairs(self.goals) do
        local before = goal:describe(state)
        if event.kind == "round" then
            goal:apply(state, event)
        end
        cards[i] = goal:describe(state)
        if cards[i].earned and not before.earned then
            unlocked[#unlocked + 1] = goal.title
        end
    end
    return { state = state, cards = cards, unlock = table.concat(unlocked, "  ·  ") }
end

-- The closure keeps the rule objects alive between events. Progress belongs to the caller.
local season = Season:new()
return function(state, event)
    return season:evaluate(state, event)
end
