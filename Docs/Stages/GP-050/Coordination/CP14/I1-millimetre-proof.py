from pathlib import Path
import runpy,itertools,json,hashlib
O=Path(__file__).parent
g=runpy.run_path(str(O/'I1-aperture-proof.py'));cells=g['strip_cells'];check=g['check_geometry']
# Group equivalent exact raster masks so all millimeter combinations can
# be proved without ~1M repeated scans while other tests are active.
def unique_masks(xs,zs):
    masks={}
    for x,z in itertools.product(xs,zs):
        v=frozenset(cells(x,z));masks.setdefault(v,{'xmm':x,'zmm':z})
    return masks
xa,xb,za=range(-430,-409),range(-20,81),range(270,291)
a,b=unique_masks(xa,za),unique_masks(xb,za)
lo=1000;hi=-1000;safe_lo=-1000;safe_hi=1000
for ca,cb in itertools.product(a,b):
    v=check(a[ca],b[cb],len(ca),len(cb-ca))
    l,r=v['apertureCm'];lo=min(lo,r-l);hi=max(hi,r-l)
    l,r=v['safeCenterCm'];safe_lo=max(safe_lo,l);safe_hi=min(safe_hi,r)
assert safe_lo<=-26<=-12<=safe_hi
print(json.dumps({'status':'PASS_SCOPED_GEOMETRY','allMmTargetPairs':len(xa)*len(xb)*len(za)**2,'uniqueMaskPairs':len(a)*len(b),'apertureWidthCm':[lo,hi],'commonSafeCenterCm':[safe_lo,safe_hi],'sourceObserverSHA256':hashlib.sha256((O/'I1-aperture-proof.py').read_bytes()).hexdigest(),'runtimeNotRun':True}))
