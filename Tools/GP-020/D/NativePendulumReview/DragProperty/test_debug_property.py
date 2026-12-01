import unittest
from debug_property import *
W="/Game/__PWGv3_Tester01_B001/UEDPIE_0_L_NativeReference.L_NativeReference"
N="GameplayDebuggerCategoryReplicator_0"
P=W+":PersistentLevel."+N
def row(field=TARGET,value="False",path=P,cl=SHORT,n=0):
    return f"[2026.12.01-13.34.12:616][  2]{n}) {cl} {path}.{field} = {value}"
class ExactRead(unittest.TestCase):
    def test_exact_command(self):
        self.assertEqual(command(W,N,P,TARGET),"GETALL "+CLASS+" bIsEnabled OUTER="+W+" NAME="+N)
    def test_exact_native_bool(self):
        self.assertIs(parse(row(),W,N,P,TARGET),False)
        self.assertIs(parse(row(value="True",cl=CLASS),W,N,P,TARGET),True)
    def test_control_true(self):
        self.assertIs(parse(row(CONTROL,"True"),W,N,P,CONTROL),True)
    def test_wrong_field_rejected(self):
        with self.assertRaises(ValueError):parse(row(CONTROL),W,N,P,TARGET)
        with self.assertRaises(ValueError):command(W,N,P,"DebugActor")
    def test_injection_and_wrong_world(self):
        for w in [W+"|set foo",W+"\nGETALL",EDITOR,W.replace("__PWGv3_Tester01_B001","Production")]:
            with self.assertRaises(ValueError):command(w,N,w+":PersistentLevel."+N,TARGET)
        with self.assertRaises(ValueError):command(W,N+"|GETALL",P,TARGET)
    def test_extra_or_wrong_object(self):
        for s in [row(path=P+"_1"),row(cl=SHORT+"_Derived"),row(n=1),row()+"\n"+row(),row()+"\n1) Other Other.X = True"]:
            with self.assertRaises(ValueError):parse(s,W,N,P,TARGET)
    def test_only_exact_typed_bool(self):
        for v in ["false","0","None","", "False extra","True False","(False)"]:
            with self.assertRaises(ValueError):parse(row(value=v),W,N,P,TARGET)
    def test_error_or_listing_denied(self):
        for s in ["Failed to find outer "+W,row()+"\nCommand not recognized: GETALL", "0) "+SHORT+" "+P]:
            with self.assertRaises(ValueError):parse(s,W,N,P,TARGET)
    def test_bounded_markers(self):
        b,e="PRE_BEGIN","PRE_END"
        data=(b+"\n"+row()+"\n[2026.12.01-13.34.12:616][  2]LogPython: "+e).encode()
        self.assertIs(parse(parse_marked(data,b,e),W,N,P,TARGET),False)
        for d in [b"PRE_BEGIN",b"PRE_END PRE_BEGIN",b"PRE_BEGIN PRE_BEGIN PRE_END",b"x"*(MAX_WINDOW+1),b"PRE_BEGIN \xff PRE_END"]:
            with self.assertRaises((ValueError,UnicodeDecodeError)):parse_marked(d,b,e)
    def test_control_before_target_no_default(self):
        calls=[]
        def read(p):calls.append(p);return p==CONTROL
        self.assertIs(control_then_target(read,True,lambda:True),False)
        self.assertEqual(calls,[CONTROL,TARGET])
        calls.clear()
        with self.assertRaises(ValueError):control_then_target(read,False,lambda:False)
        self.assertEqual(calls,[])
    def test_target_unknown_control_wrong_and_drift(self):
        for callback,after in [(lambda p:False,lambda:True),(lambda p:True if p==CONTROL else None,lambda:True),(lambda p:True,lambda:False)]:
            with self.assertRaises(ValueError):control_then_target(callback,True,after)
if __name__=="__main__":
    unittest.main(verbosity=2)
