-- CP154 candidate: preserve CP151 fast gait decision; select existing Walk
-- on measured slow movement. Apply only after CP153 receipt and exact asset backup.
local p='/Game/Blueprints/SandboxCharacter_Mover_ABP'
local gn='Update_States'
local a=assert(open_asset(p))
assert(a:info().package_dirty==false,'asset already dirty')
local before=assert(read_graph(p,gn,{include_hidden=true}))
assert(#before.nodes==66,'unexpected graph')
local nodes={}
for _,n in ipairs(before.nodes) do nodes[n.handle]=n end
local function input(g,node,pin)
 local hit=nil
 for _,c in ipairs(g.connections) do
  if c.to_node==node and c.to_pin==pin then assert(not hit,'multiple input edges');hit=c end
 end
 return assert(hit,'missing input '..pin)
end
local andid='8B7EB28644839A39088D6C9845992005'
local prior='D7865DA04AE526DC9DD71980D82A51A0'
local state='A11B67804F96C85E82B1ADBE4737DE08'
local any=input(before,andid,'B').from_node
assert(nodes[any].name=='OR Boolean')
local oldless=input(before,any,'B').from_node
local speed=input(before,oldless,'A').from_node
assert(nodes[speed].name=='Get Speed2D')
assert(tonumber(get_pin(oldless,'B'))==300)
assert(input(before,prior,'Index').from_node==andid)
assert(input(before,state,'New State').from_node==prior)
assert(get_pin(prior,'Option 1')=='NewEnumerator1')
local function findexact(q,name)
 for _,v in ipairs(find_nodes(q,p,gn,30)) do if v.name==name then return v end end
 error('missing exact action '..name)
end
local created={}
local function add(q,name,x,y)
 local n=assert(add_node(p,gn,findexact(q,name),x,y))
 table.insert(created,n.handle);return n.handle
end
local function link(f,fp,t,tp)
 local ok,detail=connect(f,fp,t,tp)
 assert(ok and detail and detail.method=='direct','non-direct or failed connection')
end
local rewired=false
local ok,res=pcall(function()
 local less=add('Less','Less ( < )',1300,832)
 local select=add('Select','Select',1550,560)
 link(speed,'Speed2D',less,'A')
 assert(set_pin(less,'B',120.0))
 assert(tonumber(get_pin(less,'B'))==120)
 link(less,'ReturnValue',select,'Index')
 link(prior,'ReturnValue',select,'Option 0')
 assert(set_pin(select,'Option 1','NewEnumerator0'))
 assert(get_pin(select,'Option 1')=='NewEnumerator0')
 assert(disconnect_from(prior,'ReturnValue',state,'New State'))
 rewired=true
 link(select,'ReturnValue',state,'New State')
 local after=assert(read_graph(p,gn,{include_hidden=true}))
 assert(#after.nodes==68)
 assert(input(after,select,'Index').from_node==less)
 assert(input(after,select,'False').from_node==prior)
 assert(input(after,state,'New State').from_node==select)
 local typed=false
 for _,n in ipairs(after.nodes) do
  if n.handle==select then
   for _,pin in ipairs(n.pins_in) do
    if pin.raw_name=='Option 1' then
     assert(pin.sub_type=='E_Gait' and pin.type=='byte' and not pin.connected and pin.default=='NewEnumerator0');typed=true
    end
   end
  end
 end
 assert(typed,'walk enum pin not typed')
 local c=a:compile()
 assert(c.success and c.error_count==0)
 return {status='COMPILED_NOT_SAVED',compile=c,created=created,threshold=120,graph=after.graph_name}
end)
if not ok then
 if rewired then disconnect(state,'New State') end
 for i=#created,1,-1 do delete_node(created[i]) end
 if rewired then connect(prior,'ReturnValue',state,'New State') end
 error('CP154 rolled back graph candidate: '..tostring(res))
end
return res
