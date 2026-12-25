-- ProcessLocalScriptFunction for Lay of the Land (UE 5.8).
-- UE4SS v4.0.0 looks for this function by taking the third call inside
-- ProcessInternal. In this game the third call is a small helper instead,
-- so UE4SS hooks the wrong function and the game crashes at the main menu.
-- This pattern matches the real function directly.

function Register()
    return "48 89 5C 24 20 55 56 57 41 54 41 57 48 83 EC 70 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 44 24 60 48 8B 42 20 4C 8D 7A 18 48 8B 6A 10 4C 8D 25 ?? ?? ?? ??"
end

function OnMatchFound(MatchAddress)
    return MatchAddress
end
