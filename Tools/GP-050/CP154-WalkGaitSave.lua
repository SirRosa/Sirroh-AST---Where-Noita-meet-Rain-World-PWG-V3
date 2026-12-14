-- Verify exact topology and types before saving only the sandbox AnimBP.
local p='/Game/Blueprints/SandboxCharacter_Mover_ABP'
local a=assert(open_asset(p))
local g=assert(read_graph(p,'Update_States',{include_hidden=true}))
assert(#g.nodes==68)
local nodes={}
for _,n in ipairs(g.nodes) do nodes[n.handle]=n end
local function input(node,pin)
 local hit=nil
 for _,c in ipairs(g.connections) do
  if c.to_node==node and c.to_pin==pin then assert(not hit);hit=c end
 end
 return assert(hit,'missing input '..pin)
end
local sel=input('A11B67804F96C85E82B1ADBE4737DE08','New State').from_node
assert(nodes[sel].name=='Select')
assert(input(sel,'False').from_node=='D7865DA04AE526DC9DD71980D82A51A0')
local less=input(sel,'Index').from_node
assert(nodes[less].name=='float < float')
assert(nodes[input(less,'A').from_node].name=='Get Speed2D')
assert(tonumber(get_pin(less,'B'))==120)
local typed=false
for _,pin in ipairs(nodes[sel].pins_in) do
 if pin.raw_name=='Option 1' then
  assert(pin.sub_type=='E_Gait' and pin.type=='byte' and not pin.connected and pin.default=='NewEnumerator0')
  typed=true
 end
end
assert(typed)
local c=a:compile()
assert(c.success and c.error_count==0)
assert(a:save())
assert(a:info().package_dirty==false)
return {status='COMPILED_AND_SAVED',compile=c}
