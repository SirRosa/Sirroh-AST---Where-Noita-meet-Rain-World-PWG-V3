-- Official vendor end-to-end retarget workflow, fresh Lua session.
local folder="/Game/_CP06"
local src,tgt=folder.."/SK_Src",folder.."/SK_Tgt"
assert(src~=tgt and asset_exists(src) and asset_exists(tgt))
assert(not asset_exists(folder.."/RTG_Test") and not asset_exists(folder.."/AS_Walk_Tgt"))
local rtg=assert(create_asset(folder.."/RTG_Test","IKRetargeter"))
assert(rtg:configure("source_ikrig",folder.."/IKR_Src"))
assert(rtg:configure("target_ikrig",folder.."/IKR_Tgt"))
assert(rtg:configure("preview_mesh",{mesh=src,["for"]="source"}))
assert(rtg:configure("preview_mesh",{mesh=tgt,["for"]="target"}))
assert(rtg:add("default_ops"))
assert(rtg:auto_map("fuzzy"))
local maps=assert(rtg:list("chain_mappings"))
local ops=assert(rtg:list("ops"))
assert(rtg:save())
local result=assert(rtg:run_batch_retarget({
  source="/Engine/Tutorial/SubEditors/TutorialAssets/Character/Tutorial_Walk_Fwd",
  output=folder.."/AS_Walk_Tgt",overwrite=false
}))
assert(result.count==1 and result.assets[1].saved,"not one saved animation")
assert(result.assets[1].bone_track_count>0,"no output bone tracks")
return {result=result,ops=ops,chain_mappings=maps}
