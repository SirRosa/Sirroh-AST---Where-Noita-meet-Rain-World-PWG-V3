-- Candidate NeoStack edit; no live use until A holds slot, native UHT/build
-- and exact asset preimages are protected. Never save or compile automatically.
local APPLY = false
local ik="/AST_ParkourSystem/Character/Animation/AnimationGraphs/ABP_ParkourIK"
local layer="/AST_ParkourSystem/Character/Animation/AnimationGraphs/ABP_ParkourSystemLayer"
local ik_event="976113DA439F685DF2E438861404A12C"
local ik_old="925DDF1A4E53DE8FBF5257B662289EC4"
local rig="A803053240A6B74349DCF2B78B744A50"
local layer_event="0A4642854E2C5283A4D4F7BD840D0793"
local weight="PWGv3NativeIKWeight"
local function norm(x) return string.lower((x or ""):gsub("[^%w]","")) end
local function read(p,g) return assert(read_graph(p,g,{include_hidden=true})) end
local function node(g,id)
  for _,n in ipairs(g.nodes) do if norm(n.handle)==norm(id) then return n end end
  error("missing exact node "..id)
end
local function edge(g,a,ap,b,bp)
  for _,e in ipairs(g.connections) do
    if norm(e.from_node)==norm(a) and norm(e.from_pin)==norm(ap)
      and norm(e.to_node)==norm(b) and norm(e.to_pin)==norm(bp) then return true end
  end
  return false
end
local function pin(n,direction,aliases)
  local pins=direction=="in" and n.pins_in or n.pins_out
  for _,p in pairs(pins or {}) do
    if type(p)=="table" then
      local name=p.raw_name or p.name
      if aliases[norm(name)] or aliases[norm(p.name)] then return name,p end
    elseif type(p)=="string" and aliases[norm(p)] then return p,{} end
  end
  error("missing expected pin on "..(n.name or "?"))
end
local function spawn(p,g,q,accepted)
  local result
  for _,n in ipairs(assert(find_nodes(q,p,g,30))) do
    if accepted[norm(n.name)] then assert(not result,"ambiguous "..q);result=n end
  end
  return assert(result,"missing "..q)
end
local function c(a,ap,b,bp) assert(connect(a,ap,b,bp),"connect "..a..":"..ap.." -> "..b..":"..bp) end
local g=read(ik,"EventGraph")
local e=node(g,ik_event).handle
local old=node(g,ik_old).handle
assert(edge(g,e,"then",old,"exec"),"IK event preimage mismatch")
local ag=read(ik,"AnimGraph")
local r=node(ag,rig)
local alpha,meta=pin(r,"in",{alpha=true})
local mode=assert(get_node_property(r.handle,"Node.AlphaInputType"))
assert(mode=="Bool","unexpected original alpha mode "..mode)
local en,em=pin(r,"in",{enabled=true,balphaboolenabled=true})
assert(not em.is_hidden and not em.connected and string.lower(tostring(em.default))=="true","legacy Enabled not constant true")
assert(meta.is_hidden and not meta.connected and tonumber(meta.default)==1,"unexpected original alpha")

for _,x in ipairs(ag.connections) do
  assert(not(norm(x.to_node)==norm(rig) and norm(x.to_pin)==norm(alpha)),"Alpha already linked")
end
local lg=read(layer,"EventGraph")
local le=node(lg,layer_event).handle
for _,x in ipairs(lg.connections) do
  assert(not(norm(x.from_node)==norm(layer_event) and norm(x.from_pin)=="then"),"Layer update now connected")
end
local ikself=spawn(ik,"EventGraph","Self",{self=true,getareferencetoself=true})
local ikcall=spawn(ik,"EventGraph","Update Native Ast IK",{updatenativeastik=true})
local ikbranch=spawn(ik,"EventGraph","Branch",{branch=true})
local lself=spawn(layer,"EventGraph","Self",{self=true,getareferencetoself=true})
local lcall=spawn(layer,"EventGraph","Update Native Ast Layer",{updatenativeastlayer=true})
if not APPLY then return {status="PREFLIGHT_ONLY",assets={ik,layer}} end
-- Must start from a clean backed-up pair. Abort leaves unsaved assets only.
assert(set_node_property(r.handle,"Node.AlphaInputType","Float"),"change verified constant-true rig to float alpha")
assert(get_node_property(r.handle,"Node.AlphaInputType")=="Float","alpha mode readback")
local ar=read(ik,"AnimGraph");r=node(ar,rig);alpha,meta=pin(r,"in",{alpha=true})
assert(not meta.is_hidden and not meta.connected and tonumber(meta.default)==1,"float alpha not exposed")
assert(add_variable(ik,weight,"float",{default=1.0}),"add private presentation weight")
local self=assert(add_node(ik,"EventGraph",ikself))
local call=assert(add_node(ik,"EventGraph",ikcall))
local br=assert(add_node(ik,"EventGraph",ikbranch))
c(self.handle,pin(self,"out",{self=true,returnvalue=true}),call.handle,pin(call,"in",{anim=true}))
c(call.handle,pin(call,"out",{returnvalue=true}),br.handle,pin(br,"in",{condition=true}))
c(call.handle,pin(call,"out",{["then"]=true}),br.handle,pin(br,"in",{execute=true}))
assert(disconnect_from(e,"then",old,"exec"),"disconnect IK legacy edge")
c(e,"then",call.handle,pin(call,"in",{execute=true}))
c(br.handle,pin(br,"out",{["else"]=true,["false"]=true}),old,"exec")
-- True: native function has already populated the exact original properties.
-- False: old BPC target copy and the original alpha=1 behavior remain.
local getter
for _,candidate in ipairs(assert(find_nodes("Get "..weight,ik,"AnimGraph",30))) do
  if candidate.name=="Get "..weight then assert(not getter,"ambiguous exact getter");getter=candidate end
end
assert(getter,"missing exact authored property getter")
local w=assert(add_node(ik,"AnimGraph",getter))
c(w.handle,pin(w,"out",{pwgv3nativeikweight=true,returnvalue=true}),r.handle,alpha)
local a=assert(add_node(layer,"EventGraph",lself))
local b=assert(add_node(layer,"EventGraph",lcall))
c(a.handle,pin(a,"out",{self=true,returnvalue=true}),b.handle,pin(b,"in",{anim=true}))
c(le,"then",b.handle,pin(b,"in",{execute=true}))
assert(edge(read(ik,"AnimGraph"),w.handle,pin(w,"out",{pwgv3nativeikweight=true,returnvalue=true}),r.handle,alpha),"Alpha missing")
assert(edge(read(layer,"EventGraph"),le,"then",b.handle,pin(b,"in",{execute=true})),"layer update missing")
return {status="EDITED_UNSAVED_COMPILE_REQUIRED",assets={ik,layer}}
