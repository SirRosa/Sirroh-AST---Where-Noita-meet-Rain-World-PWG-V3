-- GP050 CP151: sandbox-only authored gait selection.
-- Keep original E_Gait sprint test and circling demotion. No motor writes.
local p='/Game/Blueprints/SandboxCharacter_Mover_ABP'
local gn='Update_States'
local a=assert(open_asset(p))
assert(a:info().package_dirty==false,'asset already dirty')
local before=assert(read_graph(p,gn,{include_hidden=true}))
local ids={circle='482510744D37263A1E7F458C7B9481BA',both='8B7EB28644839A39088D6C9845992005',eq='979B21E44A7728A6842CDA83BA5F02BC',sel='D7865DA04AE526DC9DD71980D82A51A0',state='A11B67804F96C85E82B1ADBE4737DE08'}
local function edge(g,f,fp,t,tp)
 for _,c in ipairs(g.connections) do if c.from_node==f and c.from_pin==fp and c.to_node==t and c.to_pin==tp then return true end end
 return false
end
assert(edge(before,ids.circle,'Trj Is Circling',ids.both,'B'))
assert(edge(before,ids.eq,'Return Value',ids.both,'A'))
assert(edge(before,ids.both,'Return Value',ids.sel,'Index'))
assert(edge(before,ids.sel,'Return Value',ids.state,'New State'))
assert(get_pin(ids.eq,'B')=='NewEnumerator2')
assert(get_pin(ids.sel,'Option 1')=='NewEnumerator1')
local function findexact(q,name)
 for _,v in ipairs(find_nodes(q,p,gn,20)) do if v.name==name then return v end end
 error('missing exact action '..name)
end
local created={}
local function add(q,name,x,y)
 local n=assert(add_node(p,gn,findexact(q,name),x,y))
 table.insert(created,n.handle)
 return n.handle
end
local function link(f,fp,t,tp)
 local ok,detail=connect(f,fp,t,tp)
 assert(ok and detail and detail.method=='direct','non-direct or failed connection')
end
local rewired=false
local ok,res=pcall(function()
 local speed=add('Get Speed2D','Get Speed2D',640,832)
 local less=add('Less','Less ( < )',864,832)
 local any=add('OR Boolean','OR Boolean',1056,832)
 link(speed,'Speed2D',less,'A')
 assert(set_pin(less,'B',300.0))
 assert(tonumber(get_pin(less,'B'))==300)
 link(ids.circle,'Trj_IsCircling',any,'A')
 link(less,'ReturnValue',any,'B')
 assert(disconnect_from(ids.circle,'Trj_IsCircling',ids.both,'B'))
 rewired=true
 link(any,'ReturnValue',ids.both,'B')
 local after=assert(read_graph(p,gn,{include_hidden=true}))
 assert(#after.nodes==#before.nodes+3,'unexpected node delta')
 assert(edge(after,ids.eq,'Return Value',ids.both,'A'))
 assert(edge(after,ids.both,'Return Value',ids.sel,'Index'))
 assert(edge(after,ids.sel,'Return Value',ids.state,'New State'))
 assert(edge(after,any,'Return Value',ids.both,'B'))
 assert(not edge(after,ids.circle,'Trj Is Circling',ids.both,'B'))
 local result=a:compile()
 assert(result.success,'compile failed')
 return {status='COMPILED_NOT_SAVED',compile=result,created=created,threshold=300,graph=after.graph_name}
end)
if not ok then
 if rewired then disconnect(ids.both,'B') end
 for i=#created,1,-1 do delete_node(created[i]) end
 if rewired then connect(ids.circle,'Trj_IsCircling',ids.both,'B') end
 error('CP151 rolled back graph candidate: '..tostring(res))
end
return res
