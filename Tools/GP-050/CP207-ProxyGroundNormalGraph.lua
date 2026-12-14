-- SUPERSEDED: do not modify the original Sandbox pawn; use CP207-ProxyGroundNormalAnimGraph.lua.
if true then error('Superseded: base pawn must remain unchanged') end
-- Execute only after the new native module has compiled and the exact
-- SandboxCharacter_Mover asset preimage has been backed up. No runtime.
-- Candidate is not saved until separately reviewed.
local p='/Game/Blueprints/SandboxCharacter_Mover'
local gn='Get_PropertiesForAnimation'
local a=assert(open_asset(p))
assert(a:info().package_dirty==false,'asset already dirty')
local before=assert(read_graph(p,gn,{include_hidden=true}))
assert(#before.nodes==23,'unexpected original graph')
local source='2F52BB8F4DABE01E76817EA29EE19A6D'
local target='AFBB4538433A7BD914FDBF9CF1843CC6'
local pin='GroundNormal_58_F7B6873B4C61B0EC85BAA2B8F1340DDA'
local nodes={}
for _,n in ipairs(before.nodes) do nodes[n.handle]=n end
assert(nodes[source].name=='Get FloorNormal')
assert(nodes[target].name=='Make S Character Properties for Animation')
local function input(g,node,name)
 local hit=nil
 for _,c in ipairs(g.connections) do
  if c.to_node==node and c.to_pin==name then assert(not hit,'duplicate input');hit=c end
 end
 return assert(hit,'missing input '..name)
end
assert(input(before,target,'Ground Normal').from_node==source)
local function exact(q,names)
 local matches={}
 for _,v in ipairs(find_nodes(q,p,gn,40)) do
  for _,name in ipairs(names) do if v.name==name then matches[#matches+1]=v;break end end
 end
 assert(#matches==1,'missing or ambiguous exact action '..q)
 return matches[1]
end
-- Names are validated against the live action registry, never guessed at
-- execution if unavailable. No mutation before both actions resolve.
local resolver=exact('Resolve Proxy Ground Normal',{'Resolve Proxy Ground Normal'})
local self=exact('self',{'Get a reference to self','Self'})
local created={}
local rewired=false
local function add(action,x,y)
 local n=assert(add_node(p,gn,action,x,y))
 created[#created+1]=n.handle;return n.handle
end
local function link(f,fp,t,tp)
 local ok,detail=connect(f,fp,t,tp)
 assert(ok and detail and detail.method=='direct','failed direct connection')
end
local ok,res=pcall(function()
 local resolve=add(resolver,288,960)
 local own=add(self,96,1056)
 local g=assert(read_graph(p,gn,{include_hidden=true}))
 local by={}
 for _,n in ipairs(g.nodes) do by[n.handle]=n end
 local function raw_pin(n,raw,dir)
  for _,v in ipairs(by[n][dir]) do if v.raw_name==raw then return v end end
  error('missing raw pin '..raw)
 end
 assert(raw_pin(resolve,'Pawn','pins_in').type=='object')
 assert(raw_pin(resolve,'OriginalNormal','pins_in').sub_type=='Vector')
 assert(raw_pin(resolve,'ReturnValue','pins_out').sub_type=='Vector')
 local out=by[own].pins_out
 assert(#out==1 and out[1].type=='object','self action mismatch')
 link(own,out[1].raw_name,resolve,'Pawn')
 link(source,'FloorNormal',resolve,'OriginalNormal')
 assert(disconnect_from(source,'FloorNormal',target,pin))
 rewired=true
 link(resolve,'ReturnValue',target,pin)
 local after=assert(read_graph(p,gn,{include_hidden=true}))
 assert(#after.nodes==25 and #after.connections==#before.connections+2)
 assert(input(after,target,'Ground Normal').from_node==resolve)
 assert(input(after,resolve,'Original Normal').from_node==source)
 assert(input(after,resolve,'Pawn').from_node==own)
 -- Every other original edge must survive, by raw stable node IDs and
 -- pin names; this prevents hidden unrelated AST graph mutations.
 for _,old in ipairs(before.connections) do
  if not (old.from_node==source and old.to_node==target and old.to_pin=='Ground Normal') then
   local found=false
   for _,new in ipairs(after.connections) do
    if old.from_node==new.from_node and old.from_pin==new.from_pin and old.to_node==new.to_node and old.to_pin==new.to_pin then found=true;break end
   end
   assert(found,'original edge removed')
  end
 end
 local c=a:compile()
 assert(c.success and c.error_count==0)
 return {status='COMPILED_NOT_SAVED',compile=c,created=created,graph=after.graph_name}
end)
if not ok then
 if rewired then disconnect(target,pin) end
 for i=#created,1,-1 do delete_node(created[i]) end
 if rewired then connect(source,'FloorNormal',target,pin) end
 error('CP207 candidate rolled back in memory: '..tostring(res))
end
return res
