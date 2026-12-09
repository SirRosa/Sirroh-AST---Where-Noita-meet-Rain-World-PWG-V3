from C13Witness import *
from pathlib import Path
player,epoch,seq,aligned,expires,pawn=257,2,7,140,300,'ClientPawn'
a='J3_CUTOVER_NP_ALIGNED tx=2 frame=140'
p='GP040_NATIVE_AP_PREPARE player=257 tick=150 accepted=1 replay=0 sequence=7 generation=2 tx=2 body=4 active=1 phase=1 held=1 grip=1 expires=300'
c='GP020D32_COMMIT player_id=257 role=2 resim=0 seed_epoch=1 seed_frame=150'
v='GP040_CATCH_VISUAL pawn=ClientPawn role=2 tick=151 sequence=7 phase=1 player_id=257 pawn_epoch=2 tx=2 body=4 ik_valid=1'
def run(lines):
 x,y=post_cutover(lines,player,epoch,seq,aligned,expires,pawn)
 return bool(x and y)
assert run([a,p,c,v])
negative=0
for old,new in [('generation=2','generation=3'),('sequence=7','sequence=8'),('tx=2','tx=1'),('body=4','body=3'),('active=1','active=0'),('phase=1','phase=0'),('held=1','held=0'),('grip=1','grip=0'),('replay=0','replay=1'),('expires=300','expires=600'),('tick=150','tick=300'),('player=257','player=256')]:
 assert not run([a,p.replace(old,new),c,v]),(old,new);negative+=1
for old,new in [('role=2','role=1'),('seed_frame=150','seed_frame=149'),('resim=0','resim=1'),('player_id=257','player_id=256')]:
 assert not run([a,p,c.replace(old,new),v]);negative+=1
for old,new in [('pawn=ClientPawn','pawn=HostPawn'),('ik_valid=1','ik_valid=0'),('sequence=7','sequence=8'),('tx=2','tx=1'),('pawn_epoch=2','pawn_epoch=3'),('player_id=257','player_id=256')]:
 assert not run([a,p,c,v.replace(old,new)]);negative+=1
for x in [[p,c,v,a],[a,p,v],[a,p,c],[a,a,p,c,v],[a,p,p.replace('sequence=7','sequence=9'),c,v]]:
 assert not run(x);negative+=1
# Missing identity fields must never qualify, even on an otherwise valid tick.
assert not run([a,p.replace(' grip=1',''),c,v]);negative+=1
assert not run([a,p,c,v.replace(' ik_valid=1','')]);negative+=1
print('PASS parser positive=1 negative='+str(negative))
# Optional historical evidence only, not a gameplay test.
import sys
if len(sys.argv)==2:
 old=Path(sys.argv[1]).read_text(encoding='utf-8-sig',errors='replace').splitlines()
 legacy=[fields(l) for l in old if 'GP040_NATIVE_AP_PREPARE player=257 ' in l and 'accepted=1 replay=0' in l]
 assert legacy and all(not active_grip(row,257,2,1,1,1500) for row in legacy)
 print('historical forward receipts='+str(len(legacy))+' exact witness REJECTED')
