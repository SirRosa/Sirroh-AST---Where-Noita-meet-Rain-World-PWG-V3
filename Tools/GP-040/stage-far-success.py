from pathlib import Path
import hashlib,json
root=Path(r'D:/PWG/Plugins/AST_PWGv3/Source/AST_PWGv3')
o=Path(r'D:/0 Sirro/Reports/GP-040-A/CP479');o.mkdir(exist_ok=False)
rel='Private/Traversal/NativeAstAirSelection.cpp'
raw=(root/rel).read_bytes();s=raw.decode()
anchor='bool FGP040VerticalFreeSuccessOwner::RunTest(const FString&){return RunVerticalStartOwner(*this,false,1);}'
addition='''
// Reuse the actual Far owner, authored CheckLedge crossing and existing
// canonical Near-success fixture semantics. No new motor or asset.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040VerticalFarSuccessOwner,"PWGv3.GP040.VerticalFarSuccessOwner",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040VerticalFarSuccessOwner::RunTest(const FString&){
    const bool Braced=RunVerticalStartOwner(*this,true,0);
    const bool Free=RunVerticalStartOwner(*this,true,1);
    return Braced&&Free;
}'''
assert s.count(anchor)==1
if '\r\n' in s:addition=addition.replace('\n','\r\n')
new=s.replace(anchor,anchor+addition).encode()
a=o/'preimage'/rel;b=o/'staged'/rel
a.parent.mkdir(parents=True,exist_ok=True);b.parent.mkdir(parents=True,exist_ok=True)
a.write_bytes(raw);b.write_bytes(new)
(o/'staged-pins.json').write_text(json.dumps({rel:{'preimage':hashlib.sha256(raw).hexdigest(),'staged':hashlib.sha256(new).hexdigest()}},indent=2))
print('CP479 staged independent Far->success real native test; 8 cases; NOT_RUN')
