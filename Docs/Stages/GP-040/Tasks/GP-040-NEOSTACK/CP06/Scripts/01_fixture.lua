-- Documented vendor asset operations; new /Game/_CP06 only.
local folder = "/Game/_CP06"
local engine = "/Engine/Tutorial/SubEditors/TutorialAssets/Character/"
local paths = {folder.."/SK_Src",folder.."/SK_Tgt",folder.."/IKR_Src",folder.."/IKR_Tgt",folder.."/IKR_Solve",folder.."/RTG_Test",folder.."/AS_Walk_Tgt"}
for _,path in ipairs(paths) do assert(not asset_exists(path),"existing fixture; no overwrite") end
local sk = assert(open_asset(engine.."TutorialTPP_Skeleton"))
local bones = assert(sk:list("bones"))
local present = {}
for _,b in ipairs(bones) do present[b.name]=true end
for _,b in ipairs({"upperarm_l","lowerarm_l","hand_l","pelvis"}) do
  assert(present[b],"required bone absent: "..b)
end
local function mesh(name)
  local r=assert(duplicate_asset(engine.."TutorialTPP",name,folder))
  assert(r.success and r.path,"duplicate failed")
  local a=assert(open_asset(r.path))
  assert(a:save(),"mesh save failed")
  return r.path:gsub("%..*$","")
end
local src,tgt=mesh("SK_Src"),mesh("SK_Tgt")
assert(src~=tgt)
local s=assert(create_asset(folder.."/IKR_Src","IKRigDefinition"))
local t=assert(create_asset(folder.."/IKR_Tgt","IKRigDefinition"))
assert(s:set_mesh(src)); assert(t:set_mesh(tgt))
assert(s:auto_retarget()); assert(t:auto_retarget())
assert(s:save()); assert(t:save())
local solver=assert(create_asset(folder.."/IKR_Solve","IKRigDefinition"))
assert(solver:set_mesh(tgt))
local types=assert(solver:list("solver_types"))
-- Limb is a documented supported alias; exact solver readback is verified by native oracle.
local idx=assert(solver:add("solver",{type="Limb",root_bone="upperarm_l",end_bone="hand_l",enabled=true}))
local goal=assert(solver:add("goal",{name="ProbeHand",bone="hand_l"}))
assert(goal=="ProbeHand")
assert(solver:connect_goal(goal,idx))
assert(solver:save())
return {source=src,target=tgt,source_chains=s:list("chains"),target_chains=t:list("chains"),solver_types=types,solver_index=idx,solver_bones=solver:get_solver_bones(idx),goal=solver:get_goal(goal),solve_ref=solver:get_ref_pose("hand_l")}
