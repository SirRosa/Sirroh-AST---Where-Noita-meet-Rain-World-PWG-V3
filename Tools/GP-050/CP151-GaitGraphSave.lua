-- After CP151-GaitGraph.lua returns COMPILED_NOT_SAVED, validate by edges
-- (new node GUIDs can differ between executions) and save ONLY this AnimBP.
local p='/Game/Blueprints/SandboxCharacter_Mover_ABP'
local a=assert(open_asset(p))
local g=assert(read_graph(p,'Update_States',{include_hidden=true}))
assert(#g.nodes==66)
local nodes={}
for _,n in ipairs(g.nodes) do nodes[n.handle]=n end
local function input(node,pin)
 local found=nil
 for _,c in ipairs(g.connections) do
  if c.to_node==node and c.to_pin==pin then assert(not found,'multiple input edges');found=c end
 end
 return assert(found,'missing input '..pin)
end
local andid='8B7EB28644839A39088D6C9845992005'
local any=input(andid,'B').from_node
assert(nodes[any].name=='OR Boolean')
assert(input(any,'A').from_node=='482510744D37263A1E7F458C7B9481BA')
local less=input(any,'B').from_node
assert(nodes[less].name=='float < float')
local speed=input(less,'A').from_node
assert(nodes[speed].name=='Get Speed2D')
local valid=false
for _,pin in ipairs(nodes[less].pins_in) do
 if pin.raw_name=='B' then assert(pin.type=='real' and tonumber(pin.default)==300 and not pin.connected);valid=true end
end
assert(valid)
assert(input(andid,'A').from_node=='979B21E44A7728A6842CDA83BA5F02BC')
assert(input('D7865DA04AE526DC9DD71980D82A51A0','Index').from_node==andid)
assert(input('A11B67804F96C85E82B1ADBE4737DE08','New State').from_node=='D7865DA04AE526DC9DD71980D82A51A0')
local c=a:compile()
assert(c.success and c.error_count==0)
assert(a:save())
assert(a:info().package_dirty==false)
return {status='COMPILED_AND_SAVED',compile=c}
