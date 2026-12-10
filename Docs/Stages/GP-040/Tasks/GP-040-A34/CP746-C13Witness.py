"""Strict passive C13 evidence classifier. No game/process/device actions."""
import re
def fields(line):return dict(re.findall(r'(\w+)=([^\s]+)',line))
def match(row,**expected):return all(row.get(k)==str(v) for k,v in expected.items())
def active_grip(row,player,epoch,sequence,tx,expires):
 return match(row,player=player,generation=epoch,sequence=sequence,tx=tx,body=4,
              active=1,phase=1,held=1,grip=1,expires=expires,accepted=1,replay=0)
def visual(row,player,epoch,sequence,tx,role):
 return match(row,player_id=player,pawn_epoch=epoch,sequence=sequence,tx=tx,
              body=4,ik_valid=1,phase=1,role=role)
def post_cutover(lines,player,epoch,sequence,aligned,expires,pawn):
 """Require unique alignment followed by exact held drive + committed AP
 tick, and a fresh same-pawn, same-transaction attached visual."""
 align=[i for i,l in enumerate(lines) if 'J3_CUTOVER_NP_ALIGNED ' in l and match(fields(l),tx=2,frame=aligned)]
 if len(align)!=1 or aligned>=expires:return [],[]
 pairs=[];visuals=[]
 for i in range(align[0]+1,len(lines)):
  l=lines[i];r=fields(l)
  if 'GP040_NATIVE_AP_PREPARE ' in l and active_grip(r,player,epoch,sequence,2,expires):
   t=int(r['tick'])
   if not aligned<=t<expires:continue
   for nxt in lines[i+1:i+51]:
    if 'GP040_NATIVE_AP_PREPARE ' in nxt and match(fields(nxt),player=player):break
    if 'GP020D32_COMMIT ' not in nxt:continue
    v=fields(nxt)
    if match(v,player_id=player,role=2,resim=0,seed_epoch=1,seed_frame=t):
     pairs.append(dict(prepare=r,commit=v));break
  if 'GP040_CATCH_VISUAL ' in l and visual(r,player,epoch,sequence,2,2) and r.get('pawn')==pawn and aligned<=int(r['tick'])<expires:
   visuals.append(r)
 return pairs,visuals
