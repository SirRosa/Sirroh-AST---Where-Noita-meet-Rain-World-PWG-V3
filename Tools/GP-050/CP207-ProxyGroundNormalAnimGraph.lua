-- Integrate only the already adapted sandbox AnimBP; base pawn untouched.
-- Requires compiled native class and an exact backup of this asset.
local p='/Game/Blueprints/SandboxCharacter_Mover_ABP'
local gn='Update_PropertiesFromCharacter'
local a=assert(open_asset(p))
assert(a:info().package_dirty==false,'asset already dirty')
local before=assert(read_graph(p,gn,{include_hidden=true}))
assert(#before.nodes==6,'unexpected graph')
local prior='9B1693E546E0C28DC335BD9BCEC4F40B'
local next='318C95F347A01962175E8DAF134F15EA'
local nodes={}
for _,n in ipairs(before.nodes) do nodes[n.handle]=n end
assert(nodes[prior].name=='Set CharacterProperties')
assert(nodes[next].name=='Get_PropertiesForRagdoll (Message)')
local function input(g,node,pin)
 local hit=nil
 for _,c in ipairs(g.connections) do
  if c.to_node==node and c.to_pin==pin then assert(not hit);hit=c end
 end
 return assert(hit,'missing input '..pin)
end
assert(input(before,next,'execute').from_node==prior)
local function exact(q,names)
 local matches={}
 for _,v in ipairs(find_nodes(q,p,gn,40)) do
  for _,n in ipairs(names) do if v.name==n then matches[#matches+1]=v;break end end
 end
 assert(#matches==1,'missing or ambiguous exact action '..q)
 return matches[1]
end
local helper=exact('Update Proxy Ground Normal',{'Update Proxy Ground Normal'})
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
 local update=add(helper,nodes[prior].x+250,nodes[prior].y-130)
 local own=add(self,nodes[prior].x+20,nodes[prior].y-220)
 local g=assert(read_graph(p,gn,{include_hidden=true}))
 local by={}
 for _,n in ipairs(g.nodes) do by[n.handle]=n end
 local valid=false
 for _,pin in ipairs(by[update].pins_in) do
  if pin.raw_name=='Anim' and pin.type=='object' then valid=true end
 end
 assert(valid,'wrong helper schema')
 local out=by[own].pins_out
 assert(#out==1 and out[1].type=='object','wrong self schema')
 link(own,out[1].raw_name,update,'Anim')
 assert(disconnect_from(prior,'then',next,'execute'))
 rewired=true
 link(prior,'then',update,'execute')
 link(update,'then',next,'execute')
 local after=assert(read_graph(p,gn,{include_hidden=true}))
 assert(#after.nodes==8 and #after.connections==#before.connections+2)
 assert(input(after,update,'execute').from_node==prior)
 assert(input(after,next,'execute').from_node==update)
 assert(input(after,update,'Anim').from_node==own)
 for _,old in ipairs(before.connections) do
  if not (old.from_node==prior and old.to_node==next and old.to_pin=='execute') then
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
 if rewired then disconnect(next,'execute') end
 for i=#created,1,-1 do delete_node(created[i]) end
 if rewired then connect(prior,'then',next,'execute') end
 error('CP207 candidate rolled back in memory: '..tostring(res))
end
return res
