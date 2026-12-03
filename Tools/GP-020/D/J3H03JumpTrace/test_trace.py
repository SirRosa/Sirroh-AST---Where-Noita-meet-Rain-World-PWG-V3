"""CP115 changed-risk regression. Old classifier used only for reproductions.
No native generator, runtime, old full campaign or archive replay.
"""
import importlib.util
import os
from pathlib import Path
import re
import runpy
import sys
import unittest
from review import assess,paired_commits,parse

def line(kind,**row):
    return "H03J_"+kind+" "+" ".join(f"{k}={v}" for k,v in row.items())+"\n"
def commit(role,f,n,z=116,vz=0):
    return f"GP020D32_COMMIT player_id=257 role={role} native_frame={n} base_ms=0 resim=0 x=0 y=0 z={z} vx=0 vz={vz} seed_epoch=1 seed_frame={f} seed_bodies=0 resolve_us=0 cold=0\n"
def pair(f=104,a=2,b=11,points=2,impulse=1):
    return f"GP020D32_PAIR epoch=1 frame={f} a={a} b={b} points={points} impulse_ns={impulse} min_sep_cm=0 peak_b_cmps=0\n"
def body(f,x):
    return f"J3H_HOST_SOLVER epoch=1 frame={f} rod_x=0 rod_z=0 rod_a=0 bob_x={x} bob_z=0 bob_a=0\n"
def fixture(*,rise=40,hits=2,motion=1,edge=1,auth_edge=1,jump=480,applied=1,missing=0,duplicate=0,action=3,key=1,press="forwarded",release="forwarded"):
    h=commit(3,100,1100)+body(100,0);c=commit(2,100,1100)
    ident=dict(player=257,generation=3,epoch=1,capsule=2)
    # CLIENT and AUTH both describe command at common 103/native 1103.
    # USED and CLIENT prior consume at 104/native 1104.
    for f in range(101,111):
        n=1000+f;active=f==104;local=f==103
        aedge=int(active and auth_edge);cedge=int(local and edge)
        aj=jump if active and auth_edge else 0
        cj=jump if local and edge else 0
        uj=aj if not (active and missing) else 0
        jprior=jump if active and edge else 0
        z=116+(rise if f>=104 else 0)
        vz=200 if f==104 and rise else 0
        h+=line("AUTH",**ident,common=f-1,native=n-1,target_native=n,resim=0,cmd=1,edge=aedge,held=aedge,
                intent_z=aj,support=5,jump=aj,accepted=int(not (active and duplicate)),duplicate=int(active and duplicate))
        h+=line("USED",**ident,common=f,native=n,source_native=-1 if active and missing else n,missing=int(active and missing),
                jump=uj,witness=1,held=int(uj>0),applied=int(active and applied and uj>0),z=z,vz=vz)
        h+=commit(3,f,n,z,vz)
        if local and key:
            c+=line("KEY",player=257,generation=3,engine=f,event=0,gate="received")
            c+=line("KEY",player=257,generation=3,engine=f,event=0,gate=press)
        if f==104 and key:
            c+=line("KEY",player=257,generation=3,engine=f,event=1,gate="received")
            c+=line("KEY",player=257,generation=3,engine=f,event=1,gate=release)
        c+=line("ACTION",player=257,generation=3,engine=f,space=int(local and key),mapping=1,instance=1,
                event=action if local else 0,value=int(local and action!=0),bp_edge=-1,paused=0)
        c+=line("CLIENT",**ident,common=f,native=n,engine=f,resim=0,cmd=1,edge=cedge,held=cedge,
                intent_z=cj,support=5,prior_jump=jprior,next_jump=cj,z=z,vz=vz)
        c+=commit(2,f,n,z,vz)
    for i in range(hits):h+=pair(104+i)
    h+=body(110,motion)
    return h,c
def run(h=None,c=None,*,rise=40,hits=2,motion=1,capture=True,**kw):
    if h is None:h,c=fixture(rise=rise,hits=hits,motion=motion,**kw)
    return assess(h,c,player=257,generation=3,epoch=1,capsule=2,first=100,last=110,posted=True,
                  matched_frames=list(range(101,111)),rise_cm=rise,contact_pairs=hits,body_motion_cm=motion,
                  capture_verified=capture)
def modify(raw,kind,frame,**updates):
    def edit(s):
        if not s.startswith("H03J_"+kind+" ") or not re.search(r"\bcommon="+str(frame)+r"\b",s):return s
        for k,v in updates.items():
            s,n=re.subn(r"\b"+k+r"=\S+",k+"="+str(v),s)
            if n!=1:raise AssertionError(k)
        return s
    return "\n".join(edit(s) for s in raw.split("\n"))
class ChangedRisk(unittest.TestCase):
    def test_exact_native_and_scoped_contact(self):self.assertEqual(run(),"CONTACT_OBSERVED")
    def test_client_shift_rejected(self):
        h,c=fixture();c=modify(c,"CLIENT",103,native=1102)
        self.assertEqual(run(h,c),"TRACE_INCONSISTENT")
    def test_late_key_after_action_and_edge(self):
        h,c=fixture()
        keys=[s for s in c.splitlines() if s.startswith("H03J_KEY ")]
        c="\n".join(s for s in c.splitlines() if not s.startswith("H03J_KEY "))+"\n"
        c+="\n".join(s.replace("engine=103","engine=109").replace("engine=104","engine=110") for s in keys)+"\n"
        self.assertEqual(run(h,c),"ACTION_KEY_CORRELATION_UNRESOLVED")
    def test_unrelated_later_authority_jump(self):
        h,c=fixture()
        h=modify(h,"AUTH",103,jump=0,intent_z=0)
        h=modify(h,"USED",104,jump=0,applied=0,held=0)
        h=modify(h,"AUTH",106,jump=480,intent_z=480)
        h=modify(h,"USED",107,jump=480,applied=1,held=1)
        self.assertEqual(run(h,c),"UNRELATED_JUMP_EVIDENCE")
    def test_overflow_nonfinite(self):
        h,c=fixture()
        self.assertEqual(run(h.replace("jump=480","jump=1.0e309"),c),"TRACE_INVALID")
    def test_negative_pair_count(self):
        h,c=fixture();self.assertEqual(run(h,c,hits=-1),"TRACE_INVALID")
    def test_boolean_and_fractional_pair_count(self):
        h,c=fixture()
        for v in (True,2.0):self.assertEqual(run(h,c,hits=v),"TRACE_INVALID")
    def test_contact_claim_without_pair(self):
        h,c=fixture(hits=0);self.assertEqual(run(h,c),"CONTACT_EVIDENCE_INCONSISTENT")
    def test_contact_before_used(self):
        h,c=fixture();h=h.replace("GP020D32_PAIR epoch=1 frame=104","GP020D32_PAIR epoch=1 frame=102")
        self.assertEqual(run(h,c),"UNRELATED_CONTACT_EVIDENCE")
    def test_wrong_capsule_pair(self):
        h,c=fixture();h=h.replace(" a=2 b=11 "," a=1 b=11 ")
        self.assertEqual(run(h,c),"CONTACT_EVIDENCE_INCONSISTENT")
    def test_contact_no_body_motion(self):self.assertEqual(run(motion=0),"CONTACT_NO_PAYLOAD_RESPONSE")
    def test_fabricated_rise(self):
        h,c=fixture(rise=0);self.assertEqual(run(h,c),"POSE_EVIDENCE_INCONSISTENT")
    def test_fabricated_body_motion(self):
        h,c=fixture(motion=0);self.assertEqual(run(h,c),"BODY_EVIDENCE_INCONSISTENT")
    def test_no_contact(self):self.assertEqual(run(hits=0,motion=0),"RISE_NO_CONTACT")
    def test_no_rise(self):self.assertEqual(run(rise=0,hits=0,motion=0),"ADMITTED_NO_RISE_APPLIED")
    def test_no_impulse_witness(self):self.assertEqual(run(rise=0,hits=0,motion=0,applied=0),"ADMITTED_NO_RISE_NOT_APPLIED")
    def test_missing_use(self):self.assertEqual(run(rise=0,hits=0,motion=0,missing=1),"SUBMITTED_NO_CONSUMPTION")
    def test_duplicate_not_admitted(self):self.assertEqual(run(duplicate=1),"AUTHORITY_EDGE_NO_JUMP_SUBMIT")
    def test_capture_scope_required(self):self.assertEqual(run(capture=False),"CAPTURE_SCOPE_UNCONFIRMED")
    def test_down_and_up_distinct(self):
        self.assertEqual(run(press="not_interactive"),"CONTROLLER_PRESS_DENIED")
        self.assertEqual(run(release="panel"),"CONTROLLER_RELEASE_DENIED")
    def test_no_key_with_other_evidence(self):self.assertEqual(run(key=0),"UNRELATED_JUMP_EVIDENCE")
    def test_no_key_no_other_evidence(self):self.assertEqual(run(key=0,action=0,edge=0,auth_edge=0,jump=0,rise=0,hits=0,motion=0),"POSTED_NO_CONTROLLER_RECEIPT")
    def test_action_without_edge(self):self.assertEqual(run(edge=0,auth_edge=0,jump=0,rise=0,hits=0,motion=0),"ACTION_NO_MOVER_EDGE")
    def test_ongoing_not_evaluation(self):self.assertEqual(run(action=4,edge=0,auth_edge=0,jump=0,rise=0,hits=0,motion=0),"FORWARDED_NO_ACTION_OBSERVED")
    def test_client_edge_without_authority(self):self.assertEqual(run(auth_edge=0,rise=0,hits=0,motion=0),"CLIENT_EDGE_NO_AUTHORITY_EDGE")
    def test_unmatched_authority_edge(self):
        h,c=fixture();h=modify(h,"AUTH",103,edge=0);h=modify(h,"AUTH",105,edge=1)
        self.assertEqual(run(h,c),"EDGE_CORRELATION_UNRESOLVED")
    def test_prior_next_disagree(self):
        h,c=fixture();c=modify(c,"CLIENT",104,prior_jump=0)
        self.assertEqual(run(h,c),"TRACE_INCONSISTENT")
    def test_wrong_epoch_capsule_generation_resim(self):
        h,c=fixture()
        for change in (dict(epoch=2),dict(capsule=3),dict(generation=4),dict(resim=1)):
            self.assertEqual(run(h,modify(c,"CLIENT",103,**change)),"TRACE_COVERAGE_INCOMPLETE")
    def test_duplicate_forward(self):
        h,c=fixture();self.assertEqual(run(h+h,c),"TRACE_INVALID")
    def test_invalid_numeric_fields(self):
        h,c=fixture()
        for change in (dict(edge="1.0"),dict(intent_z="NaN"),dict(next_jump="inf"),dict(support="-1"),dict(next_jump=701)):
            self.assertIn(run(h,modify(c,"CLIENT",103,**change)),("TRACE_INVALID","TRACE_INCONSISTENT"))
    def test_same_common_wrong_commit_native(self):
        h,c=fixture();c=c.replace("role=2 native_frame=1103","role=2 native_frame=1102")
        self.assertEqual(run(h,c),"POSE_COVERAGE_INCOMPLETE")
    def test_actual_b045_mapping_extracted_read_only(self):
        # Compact projection of all 100 independently read actual raw role3/2
        # COMMIT rows; no H03 markers existed. Not fabricated diagnostic rows.
        h="".join(commit(3,f,n,115.993179,0) for f,n in B045_HOST)
        c="".join(commit(2,f,n,115.993179,0) for f,n in B045_CLIENT)
        hp,cp,offset=paired_commits(h,c,player=257,epoch=1,first=1845,last=1944)
        self.assertEqual((len(hp),len(cp),offset),(100,100,6446))
        self.assertTrue(all(hp[f]["native_frame"]==cp[f]["native_frame"] for f in hp))
        self.assertEqual(assess(h,c,player=257,generation=1,epoch=1,capsule=2,first=1844,last=1944,
            posted=True,matched_frames=list(range(1845,1945)),rise_cm=0,contact_pairs=0,body_motion_cm=0,capture_verified=False),"TRACE_COVERAGE_INCOMPLETE")
    def test_old_classifier_exact_reproductions(self):
        old=Path(os.environ["CP111_ORIGINAL"])
        spec=importlib.util.spec_from_file_location("cp111_original_review",old/"review.py")
        mod=importlib.util.module_from_spec(spec);spec.loader.exec_module(mod)
        old_fixture=runpy.run_path(str(old/"test_trace.py"))["fixture"]
        h,c=old_fixture()
        def original(a,b,hits=2):
            return mod.assess(a,b,player=257,generation=3,epoch=1,capsule=2,first=100,last=110,posted=True,
                matched_frames=list(range(101,111)),rise_cm=40,contact_pairs=hits,body_motion_cm=1)
        self.assertEqual(original(h,c),"CONTACT_OBSERVED")
        # H-3 exact repro: only CLIENT native mapping adjusted.
        shifted=re.sub(r"(H03J_CLIENT [^\n]*? native=)(\d+)",lambda m:m[1]+str(int(m[2])+1),c)
        self.assertEqual(original(h,shifted),"TRACE_INCONSISTENT")
        # Exact four reported false positives on the original broken mapping.
        late="\n".join(s.replace("engine=103","engine=109").replace("engine=104","engine=110") if s.startswith("H03J_KEY ") else s for s in c.split("\n"))
        self.assertEqual(original(h,late),"CONTACT_OBSERVED")
        unrelated=modify(h,"AUTH",102,jump=0)
        unrelated=modify(unrelated,"USED",103,jump=0,applied=0)
        unrelated=modify(unrelated,"AUTH",105,jump=480)
        unrelated=modify(unrelated,"USED",106,jump=480,applied=1)
        self.assertEqual(original(unrelated,c),"CONTACT_OBSERVED")
        self.assertEqual(original(h.replace("jump=480","jump=1.0e309"),c),"CONTACT_OBSERVED")
        self.assertEqual(original(h,c,-1),"CONTACT_OBSERVED")
        print("CP115_OLD_REPRO same-native rejection + four false-positive CONTACT_OBSERVED reproduced")

# B045 projections, extracted by D10 from the exact archived windows and
# independently rehashed logs. Both lists are materialized from observations,
# not generated by shifting one role or by the classifier.

B045_HOST=(
    (1845,8291),(1846,8292),(1847,8293),(1848,8294),(1849,8295),(1850,8296),(1851,8297),(1852,8298),(1853,8299),(1854,8300),(1855,8301),(1856,8302),(1857,8303),(1858,8304),(1859,8305),(1860,8306),(1861,8307),(1862,8308),(1863,8309),(1864,8310),(1865,8311),(1866,8312),(1867,8313),(1868,8314),(1869,8315),(1870,8316),(1871,8317),(1872,8318),(1873,8319),(1874,8320),(1875,8321),(1876,8322),(1877,8323),(1878,8324),(1879,8325),(1880,8326),(1881,8327),(1882,8328),(1883,8329),(1884,8330),(1885,8331),(1886,8332),(1887,8333),(1888,8334),(1889,8335),(1890,8336),(1891,8337),(1892,8338),(1893,8339),(1894,8340),(1895,8341),(1896,8342),(1897,8343),(1898,8344),(1899,8345),(1900,8346),(1901,8347),(1902,8348),(1903,8349),(1904,8350),(1905,8351),(1906,8352),(1907,8353),(1908,8354),(1909,8355),(1910,8356),(1911,8357),(1912,8358),(1913,8359),(1914,8360),(1915,8361),(1916,8362),(1917,8363),(1918,8364),(1919,8365),(1920,8366),(1921,8367),(1922,8368),(1923,8369),(1924,8370),(1925,8371),(1926,8372),(1927,8373),(1928,8374),(1929,8375),(1930,8376),(1931,8377),(1932,8378),(1933,8379),(1934,8380),(1935,8381),(1936,8382),(1937,8383),(1938,8384),(1939,8385),(1940,8386),(1941,8387),(1942,8388),(1943,8389),(1944,8390),
)
B045_CLIENT=(
    (1845,8291),(1846,8292),(1847,8293),(1848,8294),(1849,8295),(1850,8296),(1851,8297),(1852,8298),(1853,8299),(1854,8300),(1855,8301),(1856,8302),(1857,8303),(1858,8304),(1859,8305),(1860,8306),(1861,8307),(1862,8308),(1863,8309),(1864,8310),(1865,8311),(1866,8312),(1867,8313),(1868,8314),(1869,8315),(1870,8316),(1871,8317),(1872,8318),(1873,8319),(1874,8320),(1875,8321),(1876,8322),(1877,8323),(1878,8324),(1879,8325),(1880,8326),(1881,8327),(1882,8328),(1883,8329),(1884,8330),(1885,8331),(1886,8332),(1887,8333),(1888,8334),(1889,8335),(1890,8336),(1891,8337),(1892,8338),(1893,8339),(1894,8340),(1895,8341),(1896,8342),(1897,8343),(1898,8344),(1899,8345),(1900,8346),(1901,8347),(1902,8348),(1903,8349),(1904,8350),(1905,8351),(1906,8352),(1907,8353),(1908,8354),(1909,8355),(1910,8356),(1911,8357),(1912,8358),(1913,8359),(1914,8360),(1915,8361),(1916,8362),(1917,8363),(1918,8364),(1919,8365),(1920,8366),(1921,8367),(1922,8368),(1923,8369),(1924,8370),(1925,8371),(1926,8372),(1927,8373),(1928,8374),(1929,8375),(1930,8376),(1931,8377),(1932,8378),(1933,8379),(1934,8380),(1935,8381),(1936,8382),(1937,8383),(1938,8384),(1939,8385),(1940,8386),(1941,8387),(1942,8388),(1943,8389),(1944,8390),
)
if __name__=="__main__":unittest.main()
