from pathlib import Path
import hashlib,json
root=Path(r'D:/PWG/Plugins/AST_PWGv3/Source/AST_PWGv3')
o=Path(r'D:/0 Sirro/Reports/GP-040-A/CP484');o.mkdir(exist_ok=False)
rel='Private/Physics2D/GP020D32/Runtime32.inl'
raw=(root/rel).read_bytes();s=raw.decode().replace('\r\n','\n')
def repl(a,b):
 global s
 assert s.count(a)==1,(a,s.count(a));s=s.replace(a,b)
repl('''            const bool VaultRun=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040VaultRun"));
            if(int(Vault11)+int(Vault6)+int(VaultRun)>1)return false;''','''            const bool VaultRun=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040VaultRun"));
            const bool VerticalFixture=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040VerticalRunFixture"));
            if(int(Vault11)+int(Vault6)+int(VaultRun)+int(VerticalFixture)>1)return false;
            if(VerticalFixture&&(Wide||Shallow||
                !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040VerticalRun"))||
                !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040GroundMotor"))||
                !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040GroundWitness"))||
                !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchMotor"))||
                !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchPresentation"))))return false;''')
repl('''            if(VaultRun){
                // Same CP193 canonical suspended obstacle and long floor.''','''            if(VerticalFixture){
                // Explicit harness-only translation of CP482 native Far
                // Success fixture (actual canonical contour, no target
                // or action injection). Independent live ingress must
                // still choose the original wall/ledge and prove it.
                if(Hop||Bottom!=2*J1Scale||Thickness!=J1Scale||Half!=12*J1Scale)return false;
                const int Mid=AP?310:-310,WallLeft=Mid-100,WallRight=Mid+100;
                const int Upper=260,Base=Free?160:Upper,Inset=Free?20:0;
                for(auto& [Key,Old]:Chunks){
                    if(!Old)return false;
                    std::vector<F::MaterialId> Cells(size_t(C.side)*C.side);
                    const int Cell=C.cellCmNumerator;
                    for(uint16_t Z=0;Z<C.side;++Z)for(uint16_t X=0;X<C.side;++X){
                        const int Wx=int(Key.x)*1280+int(X)*Cell,Wz=int(Key.z)*1280+int(Z)*Cell;
                        const bool Wall=Wx>=WallLeft&&Wx<WallRight&&Wz>=30&&Wz<Base;
                        const bool Lip=Free&&Wx>=WallLeft+Inset&&Wx<WallRight-Inset&&Wz>=Upper-30&&Wz<Upper;
                        Cells[size_t(Z)*C.side+X]=Wz<30?(Key.x<0?7:42):((Wall||Lip)?7:0);
                    }
                    auto New=F::Chunk::create(Old->stamp(),C.side,std::move(Cells),*Registry);
                    if(!New)return false;Old=std::move(New);
                }
                UE_LOG(LogGP020C,Display,TEXT("GP040_VERTICAL_RUN_FIXTURE left=%d right=%d upper=%d base=%d free=%d"),WallLeft,WallRight,Upper,Base,int32(Free));
            }else if(VaultRun){
                // Same CP193 canonical suspended obstacle and long floor.''')
a=o/'preimage'/rel;b=o/'staged'/rel
a.parent.mkdir(parents=True,exist_ok=True);b.parent.mkdir(parents=True,exist_ok=True)
a.write_bytes(raw);b.write_bytes((s.replace('\n','\r\n') if b'\r\n' in raw else s).encode())
(o/'staged-pins.json').write_text(json.dumps({rel:{'preimage':hashlib.sha256(raw).hexdigest(),'staged':hashlib.sha256(b.read_bytes()).hexdigest()}},indent=2))
print('CP484 explicit live Vertical fixture staged only, no runtime admission changed')
