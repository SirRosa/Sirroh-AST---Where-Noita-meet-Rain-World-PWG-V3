from pathlib import Path
import runpy,itertools,hashlib
O=Path(__file__).parent
# Existing ordinary F6 uses x+45cm, foot+12cm, without the grip aim flag.
# Host spawn x=-85, on the intact strip; first target x=-40 z42.
# Verify exact distinct masks across all integer-mm target perturbations.
def cells(x,z):return {i for i in range(-14,14) if (100*i+50-x)**2+(250-z)**2<=250**2}
a={frozenset(cells(x,z)) for x,z in itertools.product(range(-410,-389),range(410,431))}
b={frozenset(cells(x,z)) for x,z in itertools.product(range(-20,81),range(270,291))}
width=[];lo=-1000;hi=1000
for x,y in itertools.product(a,b):
 u=x|y;assert u==set(range(min(u),max(u)+1))
 assert (max(x)+1-min(x))*10<60
 assert min(x)*10>=-60 and max(x)*10>=-30
 L,R=min(u)*10,(max(u)+1)*10
 width.append(R-L);lo=max(lo,L+31);hi=min(hi,R-31)
assert lo<=-26<=-12<=hi,(lo,hi)
print('I1B GEOMETRY PASS',935361,'mm pairs',len(a)*len(b),'mask pairs','width',min(width),max(width),'safe',lo,hi)
# Distinct future runner and helper; old evidence remains immutable.
s=(O/'I1-passage-gated-128.py').read_text(encoding='utf-8-sig')
def rep(a,b):
 global s
 assert s.count(a)==1,(a[:120],s.count(a));s=s.replace(a,b)
rep("+'-I1-PASSAGE';out=","+'-I1-PASSAGE-B';out=")
rep(" spawn=-42"," spawn=-85")
rep(" verdict['first_mutation']=commit_one(h,1,2)"," verdict['first_mutation']=commit_one(h,1,2,vk=0x75)")
rep(" verdict['host_clear']=move_to(h,-105,8)"," verdict['host_clear']=move_to(h,-105,8)")
rep("P(__file__).parent/'I1-aperture-proof.py'","P(__file__).parent/'I1B-aperture-proof.py'")
g=(O/'I1-aperture-proof.py').read_text(encoding='utf-8-sig')
g=g.replace('200<=zmm<=350','200<=zmm<=440')
g=g.replace('need(initial[1]-initial[0]<60','need(initial[1]-initial[0]<60')
g= g[:g.index("if __name__=='__main__':")]
helper=O/'I1B-aperture-proof.py';compile(g,str(helper),'exec');helper.write_text(g,encoding='utf-8')
p=O/'I1-passage-B-gated-128.py';compile(s,str(p),'exec');p.write_text(s,encoding='utf-8')
print('I1B runner',hashlib.sha256(p.read_bytes()).hexdigest(),'helper',hashlib.sha256(helper.read_bytes()).hexdigest())
