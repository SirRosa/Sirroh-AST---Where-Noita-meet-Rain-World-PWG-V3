-- GP-040-B: candidate edit, run only in the allocated UE slot AFTER native build.
-- Exact graph edges from existing AST export. No save, no compile, no other asset.
-- Preimage backup + live readback are mandatory before toggling APPLY.
-- Execute through NeoStack execute_script; the default run only validates edges.
local APPLY = false
local path = "/AST_ParkourSystem/Blueprints/ActorComponent/BPC_ParkourSystem"
local plan = {
  {graph="Check Parkour", from="78EA22FF4B885766227356A32D35A4BF", from_pin="then",
   to="27A82DAD4DB35ABAF55A47817117E4DD", to_pin="execute",
   intent="CheckParkour", clone_return="108AF2D745FC815494AE41B1849D2E2D", result_pin="Parkour Success"},
  {graph="Check Parkour Drop", from="522A3E7541F046558AD07C88585271A7", from_pin="then",
   to="6C81B33A47721EE5EC52C8AFA8E01CAE", to_pin="execute", intent="CheckParkourDrop"},
  {graph="Air Parkour Check", from="537BB65D4341087F1804EC975DB7F0A0", from_pin="then",
   to="7A99BC524F6C8FE35741D2BB975C9A15", to_pin="execute", intent="AirParkourCheck"},
  {graph="Parkour Movement Input", from="FE40318041F8C636EC5EDEAFB674A4FA", from_pin="then",
   to="5448534745C4B55F55429DB0E331A5E8", to_pin="execute",
   clone_return="D28F53E0400D413B435519BEEE9AAE22", result_pin="ReturnValue", neutral_vector=true},
  -- Guard the legacy writer even if an unexpected native path reaches it.
  -- Owns must be FALSE during explicitly retained POI ownership.
  {graph="EventGraph", from="8F38E84141D562C61C6EBD8C163C5782", from_pin="then",
   to="72A4F612421BF56B66004B8D2D56DF4C", to_pin="execute"},
  {graph="EventGraph", from="E97D1C3B4534019D10099CA5A9BD8B60", from_pin="then",
   to="8908EA764E2AD035A530B797F0AB2218", to_pin="execute"},
  {graph="EventGraph", from="059EC57944679BE1DA4CAFB7766DFBBB", from_pin="then",
   to="EDF24B714C5A99E19271E69B21DCA0AF", to_pin="execute"},
}
local function norm(x) return string.lower((x or ""):gsub("[^%w]","")) end
local function handle(g, id)
  for _, n in ipairs(g.nodes) do
    if norm(n.handle)==norm(id) then return n.handle end
  end
  error("missing exact node "..id)
end
local function edge(g, p)
  for _, e in ipairs(g.connections) do
    if norm(e.from_node)==norm(p.from) and norm(e.to_node)==norm(p.to)
      and norm(e.from_pin)==norm(p.from_pin) and norm(e.to_pin)==norm(p.to_pin) then return true end
  end
  return false
end
local function unique_spawner(graph, query, accepted)
  local candidates=assert(find_nodes(query,path,graph,30))
  local result=nil
  for _, n in ipairs(candidates) do
    if accepted[norm(n.name)] then
      assert(not result, "ambiguous "..query.." in "..graph)
      result=n
    end
  end
  return assert(result,"missing "..query.." in "..graph)
end
local function rawpin(n, direction, aliases)
  local pins=direction=="in" and n.pins_in or n.pins_out
  for _, p in pairs(pins or {}) do
    if type(p)=="table" then
      local name=p.raw_name or p.name
      if aliases[norm(name)] or aliases[norm(p.name)] then return name end
    elseif type(p)=="string" and aliases[norm(p)] then return p end
  end
  error("unresolved pin on "..(n.name or "?"))
end
local function c(a,ap,b,bp)
  assert(connect(a,ap,b,bp),"connect "..a..":"..ap.." -> "..b..":"..bp)
end
local function read(name) return assert(read_graph(path,name,{include_hidden=true})) end

-- All preimage edges are checked before any mutation; never guess shifted GUIDs.
local preflight={}
for i,p in ipairs(plan) do
  local g=read(p.graph)
  assert(edge(g,p),"preimage mismatch "..p.graph.." "..p.from)
  local q={from=handle(g,p.from),to=handle(g,p.to)}
  if p.clone_return then q.ret=handle(g,p.clone_return) end
  q.self_node=unique_spawner(p.graph,"Self",{self=true,getareferencetoself=true})
  q.branch=unique_spawner(p.graph,"Branch",{branch=true})
  if p.intent then
    q.route=unique_spawner(p.graph,"Route Native Ast Input",{routenativeastinput=true})
  else
    q.route=unique_spawner(p.graph,"Is Native Ast Owned",{isnativeastowned=true})
  end
  preflight[i]=q
end
if not APPLY then return {status="PREFLIGHT_ONLY",edges=#plan,asset=path} end

-- On any error, STOP; do not save dirty asset. A restores verified preimage.
-- New nodes are created before breaking an existing link.
local receipts={}
for i,p in ipairs(plan) do
  local q=preflight[i]
  -- Refresh live graph handles before editing. Spawners belong to this session.
  local g=read(p.graph)
  assert(edge(g,p),"changed since preflight "..p.graph)
  local self=assert(add_node(path,p.graph,q.self_node))
  local route=assert(add_node(path,p.graph,q.route))
  local br=assert(add_node(path,p.graph,q.branch))
  local sp=rawpin(self,"out",{self=true,returnvalue=true})
  local rp=rawpin(route,"in",{parkour=true})
  local result=rawpin(route,"out",{returnvalue=true})
  local be=rawpin(br,"in",{execute=true})
  local bc=rawpin(br,"in",{condition=true})
  local bf=rawpin(br,"out",{["else"]=true,["false"]=true})
  local bt=rawpin(br,"out",{["then"]=true,["true"]=true})
  c(self.handle,sp,route.handle,rp)
  c(route.handle,result,br.handle,bc)
  local first=br.handle
  local first_pin=be
  if p.intent then
    local intent=rawpin(route,"in",{intent=true})
    assert(set_pin(route.handle,intent,p.intent),"failed enum "..p.intent)
    local re=rawpin(route,"in",{execute=true})
    local rt=rawpin(route,"out",{["then"]=true})
    c(route.handle,rt,br.handle,be)
    first,first_pin=route.handle,re
    if p.clone_return then
      local m=assert(duplicate_nodes({q.ret},400,200))
      local ret=assert(m[q.ret],"no cloned return")
      local success=rawpin(route,"out",{bparkoursuccess=true,parkoursuccess=true})
      c(route.handle,success,ret,p.result_pin)
      c(br.handle,bt,ret,"execute")
    end
    -- For the two void functions the handled branch intentionally terminates.
  elseif p.neutral_vector then
    local m=assert(duplicate_nodes({q.ret},400,200))
    local ret=assert(m[q.ret],"no cloned movement return")
    assert(disconnect(ret,p.result_pin),"disconnect copied movement source")
    assert(set_pin(ret,p.result_pin,{x=0,y=0,z=0}),"neutral movement")
    c(br.handle,bt,ret,"execute")
  end
  assert(disconnect_from(q.from,p.from_pin,q.to,p.to_pin),"disconnect old link")
  c(q.from,p.from_pin,first,first_pin)
  c(br.handle,bf,q.to,p.to_pin)
  local after=read(p.graph)
  assert(not edge(after,p),"old direct link survived")
  assert(edge(after,{from=q.from,from_pin=p.from_pin,to=first,to_pin=first_pin}),"ingress missing")
  assert(edge(after,{from=br.handle,from_pin=bf,to=q.to,to_pin=p.to_pin}) or edge(after,{from=br.handle,from_pin="False",to=q.to,to_pin=p.to_pin}),"legacy branch missing")
  receipts[#receipts+1]={graph=p.graph,route=route.handle,branch=br.handle,old_from=q.from,old_to=q.to}
end
return {status="EDITED_UNSAVED_COMPILE_REQUIRED",asset=path,receipts=receipts}
