from pathlib import Path
import hashlib,json
root=Path(r'D:/PWG/Plugins/AST_PWGv3/Source/AST_PWGv3')
o=Path(r'D:/0 Sirro/Reports/GP-040-A/CP452');o.mkdir(exist_ok=False)
names=['Private/WorldField/Traversal/NativeDependencyAdmission32.h','Private/Physics2D/GP020D32/Runtime32.inl']
files={}
for name in names:
 raw=(root/name).read_bytes();files[name]=(raw,raw.decode().replace('\r\n','\n'))
def repl(name,a,b):
 raw,s=files[name];assert s.count(a)==1,(name,a,s.count(a));files[name]=(raw,s.replace(a,b,1))
h,r=names
repl(h,"const tr::ActionState* old,const std::function<bool(Key)>& binding){\n        namespace N=pwg::field::traversal32;",'''const tr::ActionState* old,const std::function<bool(Key)>& binding,const char** failure=nullptr){
        auto stage=[&](const char* s){if(failure)*failure=s;};
        stage("bind_offer");
        namespace N=pwg::field::traversal32;''')
repl(h,"        const auto tick=packet.seed.frame;","        stage(\"receipt_tick\");\n        const auto tick=packet.seed.frame;")
repl(h,"        if(old){\n            auto exact=*old;","        stage(\"exact_action\");\n        if(old){\n            auto exact=*old;")
repl(h,"        const auto& fv=field.field->view();","        stage(\"exact_frame\");\n        const auto& fv=field.field->view();")
repl(h,"        auto moving=inventory?N::movingFrame","        stage(\"inventory\");\n        auto moving=inventory?N::movingFrame")
repl(h,"        const auto& target=*offer.nativeFront;\n        const int side=offer.definition%2?1:-1;","        stage(\"historical_target\");\n        const auto& target=*offer.nativeFront;\n        const int side=offer.definition%2?1:-1;")
repl(h,"        const tr::Vec2 hang{evidence->anchor.x+offset.x,evidence->anchor.z+offset.z};\n        if(!old","        stage(\"hang_clearance\");\n        const tr::Vec2 hang{evidence->anchor.x+offset.x,evidence->anchor.z+offset.z};\n        if(!old")
repl(h,"        if(!out.clear(hang))return {};\n        return out;","        if(!out.clear(hang))return {};\n        stage(\"ready\");\n        return out;")
repl(h,"    std::optional<AcceptedTraversalFrame> accept(const tr::ActionStep& step)const{","""    std::optional<AcceptedTraversalFrame> accept(const tr::ActionStep& step,const char** failure=nullptr)const{
        auto stage=[&](const char* s){if(failure)*failure=s;};
        stage("action_step");""")
repl(h,"        auto exact=step.next;exact.definition=action_.definition;","        stage(\"definition\");\n        auto exact=step.next;exact.definition=action_.definition;")
repl(h,"        const auto& drive=step.drive.command;","        stage(\"drive_anchor\");\n        const auto& drive=step.drive.command;")
repl(h,"        if(!clear(center_+wanted*(1./60.)))return {};","        stage(\"intended_clearance\");\n        if(!clear(center_+wanted*(1./60.)))return {};\n        stage(\"native_binding\");")
repl(h,"        return validAcceptedTraversal(frame,pawn_,view_.tick)?std::optional<AcceptedTraversalFrame>(frame):std::nullopt;","        if(!validAcceptedTraversal(frame,pawn_,view_.tick))return {};\n        stage(\"ready\");return frame;")
repl(r,"    const auto Frame=W::NativeFrontStep::prepare(Offer,{Def.Definition,Def.Required,Def.Grips},Closure,Contract,","    const char* Failure=\"prepare\";\n    const auto Frame=W::NativeFrontStep::prepare(Offer,{Def.Definition,Def.Required,Def.Grips},Closure,Contract,")
repl(r,"        Packet,Roster,Recipient,Pawn,Field,Coverage,Old,Binding);\n    auto* Asset=Def.Candidate.Montage.Get();if(!Frame||!Asset)return {};","""        Packet,Roster,Recipient,Pawn,Field,Coverage,Old,Binding,&Failure);
    auto* Asset=Def.Candidate.Montage.Get();
    const bool Detail=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040FieldPerf"));
    if(!Frame||!Asset){
        if(Detail)UE_LOG(LogGP020C,Display,TEXT("GP040_NATIVE_FRONT_REFUSE player=%llu tick=%llu body=%llu stage=%s clip=%.6f x=%.3f z=%.3f replay=%d"),
            (unsigned long long)Offer.scope.pawn,(unsigned long long)(Packet.seed.frame+1),(unsigned long long)Offer.nativeFront->body.id,
            ANSI_TO_TCHAR(Frame?"missing_asset":Failure),Old?Old->clip.position:-1.,Field.capsuleCenter.x,Field.capsuleCenter.z,int32(Params.TimeStep.bIsResimulating));
        return {};
    }""")
repl(r,"    return Frame->accept(Step);\n}\n// Presentation-only owner,","""    const auto Accepted=Frame->accept(Step,&Failure);
    if(!Accepted&&Detail){
        const auto P=Frame->pose();const auto H=Frame->hang();const auto A=Frame->anchor();
        UE_LOG(LogGP020C,Display,TEXT("GP040_NATIVE_FRONT_REFUSE player=%llu tick=%llu body=%llu stage=%s clip=%.6f status=%d drive=%d x=%.3f z=%.3f hang=(%.3f,%.3f) anchor=(%.3f,%.3f) v=(%.3f,%.3f) replay=%d"),
            (unsigned long long)Offer.scope.pawn,(unsigned long long)(Packet.seed.frame+1),(unsigned long long)Offer.nativeFront->body.id,
            ANSI_TO_TCHAR(Failure),Old?Old->clip.position:-1.,int32(Step.status),int32(Step.drive.status),
            P.p.x,P.p.z,H.x,H.z,A.x,A.z,A.vx,A.vz,int32(Params.TimeStep.bIsResimulating));
    }
    return Accepted;
}
// Presentation-only owner,""")
pins={}
for name,(raw,s) in files.items():
 a=o/'preimage'/name;b=o/'staged'/name
 a.parent.mkdir(parents=True,exist_ok=True);b.parent.mkdir(parents=True,exist_ok=True)
 a.write_bytes(raw);b.write_bytes((s.replace('\n','\r\n') if b'\r\n' in raw else s).encode())
 pins[name]={'preimage':hashlib.sha256(raw).hexdigest(),'staged':hashlib.sha256(b.read_bytes()).hexdigest()}
(o/'staged-pins.json').write_text(json.dumps(pins,indent=2))
print('CP452 diagnostics STAGED ONLY, not compiled/installed',json.dumps(pins))
