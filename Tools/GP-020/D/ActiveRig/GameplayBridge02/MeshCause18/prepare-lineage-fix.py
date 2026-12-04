from pathlib import Path
import hashlib,json,difflib,subprocess,tempfile,shutil,re
r=Path(r'D:\PWGT\RIG-CP30-MESH-CAUSE-18')
rel='Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020P3/RigPrepareUE.h'
def sha(b):return hashlib.sha256(b).hexdigest()
def blob(b):return hashlib.sha1(b'blob '+str(len(b)).encode()+b'\0'+b).hexdigest()
terminal=(r/'transaction.json').read_bytes()
assert sha(terminal)=='e5bc8730423b0d9b3568f02f36b94ff93209f845555e1f4025c5fa015c1a1b87'
tx=json.loads(terminal)
assert tx['state']=='RESTORED_SLOT_RELEASED' and tx['source']==98 and tx['trees']==12 and tx['protected']==20 and tx['saves']==2 and tx['processes']==0
result=(r/'runtime-result.json').read_bytes()
assert sha(result)=='27c63a151e2080ed480d6b1771a659b04b7f9b1a1cbe166bfe64fbf3cf2d6058'
rt=json.loads(result)
assert rt['F9']==1 and rt['exit']==0 and rt['processDrain']['status']=='CLEAR'
rawlog=(r/'disposable-run/GP-010-B/roles/standalone/1/UE.log').read_bytes()
assert sha(rawlog)=='f175d370ad23a41baf1af30fc6236455d36eeac8432ba9540620e1beccc8c2c7'
lines=rawlog.decode('utf-8-sig').splitlines()
keys=('D2_INITIAL_FIXTURE status=0','D2_WRITER_OBSERVATION accepted=1','GP020D32_DOMAIN_ORIGIN','GP020D32_COMMON frame=1 ','GP020_RIG_MESH17 native_frame=','GP020_RIG_PREP02 native_frame=','GP020_RIG_POLICY15 app_frame=','GP020_RIG_PREP02_CAP ')
rows=[dict(line=i+1,text=l) for i,l in enumerate(lines) if any(k in l for k in keys)]
mesh=[x for x in rows if 'GP020_RIG_MESH17 native_frame=' in x['text']]
assert len(mesh)==1 and rt['mesh'] in mesh[0]['text']
assert rt['mesh'].endswith('gap=MESH_ORIGINAL_TEMPLATE_LINEAGE') and 'generation=2 capsule=14' in rt['mesh']
rag='/AST_StateManager/Blueprints/Pawn/SandboxCharacter_MoverPlayer_Ragdoll.SandboxCharacter_MoverPlayer_Ragdoll_C'
baseclass='/AST_StateManager/Blueprints/Pawn/SandboxCharacter_MoverBase.SandboxCharacter_MoverBase_C'
templ=':SkeletalMesh_GEN_VARIABLE'
chain=re.search(r' lineage=(.*?) rows=',rt['mesh'])[1].split('>')
assert chain[1:3]==[rag+templ,baseclass+templ]
original=re.search(r'rows=\{([^|]+)\|',rt['mesh'])[1]
assert original.endswith('registered=1;begun=1;physics_valid=1')
assert 'asset=/Game/Characters/UEFN_Mannequin/Meshes/SKM_UEFN_Mannequin.SKM_UEFN_Mannequin;' in original
assert 'physics_asset=/Game/Characters/UEFN_Mannequin/Rigs/PA_UEFN_Mannequin.PA_UEFN_Mannequin;' in original
raw=(r/'Stage'/rel).read_bytes()
assert sha(raw)=='cb20d16493fe7640750f7f956f09f16e920c4537384844e30cad6dfc825a12ca'
assert blob(raw)=='e97b66d6ee6b84162d9264248a3ecccc0d97e59f'
s=raw.decode()
old='''            if(!bTemplate)return Fail(TEXT("MESH_ORIGINAL_TEMPLATE_LINEAGE"));
            Original=M;'''
new='''            if(!bTemplate){
                // CP31 actual MESH17: the possessed original component is
                // instanced from the inherited Ragdoll template, whose own
                // archetype is the MoverBase template. UE resolves SCS/ICH
                // templates through generated superclasses. Do not equate
                // a matching asset or arbitrary parent template with lineage.
                const UObject* Ragdoll=M->GetArchetype();
                const UObject* Base=IsValid(Ragdoll)?Ragdoll->GetArchetype():nullptr;
                const auto* RagdollClass=IsValid(Ragdoll)?Cast<UClass>(Ragdoll->GetOuter()):nullptr;
                const auto* BaseClass=IsValid(Base)?Cast<UClass>(Base->GetOuter()):nullptr;
                bTemplate=IsValid(Ragdoll)&&IsValid(Base)&&Ragdoll!=M&&Base!=Ragdoll&&
                    Ragdoll->GetClass()==M->GetClass()&&Base->GetClass()==M->GetClass()&&
                    Path(Ragdoll)==TEXT("'''+rag+templ+'''")&&
                    Path(Base)==TEXT("'''+baseclass+templ+'''")&&
                    IsValid(RagdollClass)&&IsValid(BaseClass)&&
                    Path(RagdollClass)==TEXT("'''+rag+'''")&&
                    Path(BaseClass)==TEXT("'''+baseclass+'''")&&
                    Pawn.GetClass()!=RagdollClass&&Pawn.GetClass()->IsChildOf(RagdollClass)&&
                    RagdollClass!=BaseClass&&RagdollClass->IsChildOf(BaseClass);
            }
            if(!bTemplate)return Fail(TEXT("MESH_ORIGINAL_TEMPLATE_LINEAGE"));
            Original=M;'''
assert s.count(old)==1
after=s.replace(old,new,1).encode()
assert after.decode().replace(new,old,1)==s
out=r/'RigPrepareUE-lineage-fixed.h';out.open('xb').write(after)
patch=(f'diff --git a/{rel} b/{rel}\nindex {blob(raw)}..{blob(after)} 100644\n'+''.join(difflib.unified_diff(s.splitlines(keepends=True),after.decode().splitlines(keepends=True),fromfile='a/'+rel,tofile='b/'+rel))).encode()
target=r/'CP30-inherited-mesh-lineage.patch';target.open('xb').write(patch)
git=shutil.which('git');assert git
with tempfile.TemporaryDirectory(prefix='check-',dir=r) as td:
 f=Path(td)/rel;f.parent.mkdir(parents=True);f.write_bytes(raw)
 for args in (['--check'],[],['--reverse','--check']):
  subprocess.run([git,'-c','core.autocrlf=false','apply',*args,str(target)],cwd=td,check=True,timeout=20)
 assert f.read_bytes()==after
 subprocess.run([git,'-c','core.autocrlf=false','apply','--reverse',str(target)],cwd=td,check=True,timeout=20)
 assert f.read_bytes()==raw
engine=Path(r'D:\0 Sirro\UE 5.8.1\UE_5.8\Engine\Source\Runtime')
pins={}
for n,expected,terms in [
 ('CoreUObject/Private/UObject/UObjectArchetype.cpp','48581c1348e28d7313ae80d0456ca72aa58ba51f00cf7b361e26784eeb30b00d',('RF_InheritableComponentTemplate','Result = ArchetypeToSearch->GetClass()->FindArchetype(Class, Name);')),
 ('Engine/Private/BlueprintGeneratedClass.cpp','85cbf2226cb71710eb62c99bae8090565f009b1751a7a5eac877db138b5b4ada',('UBlueprintGeneratedClass::FindArchetype','GetOverridenComponentTemplate(ComponentKey)','Class = (Archetype ? nullptr : Cast<UBlueprintGeneratedClass>(Class->GetSuperClass()));')),
 ('Engine/Private/SCS_Node.cpp',None,('UActorComponent* USCS_Node::GetActualComponentTemplate','ActualBPGC = Cast<UBlueprintGeneratedClass>(ActualBPGC->GetSuperClass());','Actor->CreateComponentFromTemplate(ActualComponentTemplate, InternalVariableName);'))]:
 b=(engine/n).read_bytes()
 if expected:assert sha(b)==expected
 src=b.decode('utf-8-sig').splitlines();hits={}
 for term in terms:
  hits[term]=[i+1 for i,l in enumerate(src) if term in l];assert hits[term],term
 pins[n]={'sha256':sha(b),'lines':hits}
proof={'status':'SOURCE_APPLY_REVERSE_PASS','compile':'NOT_RUN','runtime':'NOT_RUN','beforeSHA256':sha(raw),'beforeBlob':blob(raw),'afterSHA256':sha(after),'afterBlob':blob(after),'patchSHA256':sha(patch),'patchBlob':blob(patch),'patchBytes':len(patch),'postimageBytes':len(after),'target':rel,'runtimeWitness':{'logSHA256':sha(rawlog),'transactionSHA256':sha(terminal),'runtimeSHA256':sha(result),'selected':rows,'firstFalse':'MESH_ORIGINAL_TEMPLATE_LINEAGE','observedInheritedChain':chain[:3]},'engineSources':pins,'scope':'only exact witnessed inherited lineage alternative; all other source byte-identical; no runtime claim'}
(r/'lineage-fix-proof.json').open('x',encoding='utf-8').write(json.dumps(proof,indent=2))
print(json.dumps({k:v for k,v in proof.items() if k not in ('runtimeWitness','engineSources')}),flush=True)
