from pathlib import Path
import hashlib,json,subprocess
r=Path(r'D:/0 Sirro/Reports/GP-040-A');p=Path(r'D:/PWG/Plugins/AST_PWGv3/Source/AST_PWGv3')
def blob(b):return hashlib.sha1(f'blob {len(b)}\0'.encode()+b).hexdigest()
prior=json.loads((r/'CP68-post.json').read_text())
assert all(blob((p/f).read_bytes())==v for f,v in prior.items())
assert json.loads((r/'CP68-FREE-AIR-HANG-UP-R01/runtime-result.json').read_text())['slotReleased']
assert subprocess.check_output(['powershell','-NoProfile','-Command','@(Get-Process UnrealEditor,UnrealEditor-Cmd,UnrealBuildTool,ShaderCompileWorker,MSBuild,cl -ErrorAction SilentlyContinue).Count'],text=True).strip()=='0','slot'
f='Private/Physics2D/GP020D32/Runtime32.inl';b=(p/f).read_bytes();s=b.decode('utf-8');cr='\r\n' in s;s=s.replace('\r\n','\n')
a='''        if(!WithholdGroundAck)PC.ServerJ3TraversalDependencyAck(Ack);
        else UE_LOG'''
c='''        const bool WithholdHangAck=pwg::traversal::NativeAstHangUpAsset(D->asset)&&
            FParse::Param(FCommandLine::Get(),TEXT("PWGv3Harness"))&&
            FParse::Param(FCommandLine::Get(),TEXT("PWGv3Sandbox"))&&
            FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchFixture"))&&
            FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040HangUp"))&&
            FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040HangTestWithholdAck"));
        if(!WithholdGroundAck&&!WithholdHangAck)PC.ServerJ3TraversalDependencyAck(Ack);
        else if(WithholdHangAck)UE_LOG(LogGP020C,Display,TEXT("GP040_HANG_TEST_ACK_WITHHELD player=%llu sequence=%llu start=%llu"),
            (unsigned long long)D->scope.pawn,(unsigned long long)D->sequence,(unsigned long long)D->start);
        else UE_LOG'''
assert s.count(a)==1;s=s.replace(a,c)
out=(s.replace('\n','\r\n') if cr else s).encode('utf-8')
pre=r/'CP69-preimages'/f;pre.parent.mkdir(parents=True,exist_ok=False);pre.write_bytes(b)
(p/f).write_bytes(out);prior[f]=blob(out)
(r/'CP69-post.json').write_text(json.dumps(prior,indent=2))
assert all(blob((p/x).read_bytes())==v for x,v in prior.items())
print(json.dumps({f:prior[f]}))
