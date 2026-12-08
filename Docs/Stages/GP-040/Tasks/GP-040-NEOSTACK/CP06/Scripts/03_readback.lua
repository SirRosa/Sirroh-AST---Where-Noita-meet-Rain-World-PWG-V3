-- Fresh NeoStack call, not by itself cold-load or motion evidence.
local folder="/Game/_CP06"
local rig=assert(open_asset(folder.."/IKR_Solve"))
local rtg=assert(open_asset(folder.."/RTG_Test"))
assert(asset_exists(folder.."/AS_Walk_Tgt"))
local anim=assert(open_asset(folder.."/AS_Walk_Tgt"))
return {solvers=rig:list("solvers"),goals=rig:list("goals"),goal=rig:get_goal("ProbeHand"),solver_bones=rig:get_solver_bones(0),animation=anim:info(),tracks=anim:list("bone_tracks"),retargeter=rtg:info()}
