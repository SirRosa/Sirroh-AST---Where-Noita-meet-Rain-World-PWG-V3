// Proposed development-only adapter. Included in SandboxGameMode.cpp.
#if WITH_EDITOR && !UE_BUILD_SHIPPING && !UE_BUILD_TEST && PLATFORM_WINDOWS
#include "PWGv3AutoProtocol.h"
namespace PWGv3Auto {
using namespace PWGAutoProtocol;
static bool Requested(){return FParse::Param(FCommandLine::Get(),TEXT("PWGv3AutoNative"));}
static bool Str(const FJsonObject& J,const TCHAR* K,FString& V){return J.HasTypedField<EJson::String>(K)&&J.TryGetStringField(K,V);}
static bool Eq(const FJsonObject& J,const TCHAR* K,const FString& V){FString S;return Str(J,K,S)&&S==V;}
static bool Int(const FJsonObject& J,const TCHAR* K,int64_t& V){
    double D=0;
    if(!J.HasTypedField<EJson::Number>(K)||!J.TryGetNumberField(K,D)||!FMath::IsFinite(D)||D < -9007199254740991.||D > 9007199254740991.||D!=double(int64(D)))return false;
    V=int64_t(D);return true;
}
static bool Number(const FJsonObject& J,const TCHAR* K,int64_t V){int64_t N=0;return Int(J,K,N)&&N==V;}
static bool True(const FJsonObject& J,const TCHAR* K){bool B=false;return J.HasTypedField<EJson::Boolean>(K)&&J.TryGetBoolField(K,B)&&B;}
static bool Hex(const FString& S,int32 N){
    if(S.Len()!=N)return false;
    for(TCHAR C:S)if(!((C>='0'&&C<='9')||(C>='a'&&C<='f')))return false;
    return true;
}
// ProjectSavedDir() ends in a slash in UE 5.8.1. Normalize before GetPath,
// otherwise the leaf remains Saved and Attempt() is zero.
static FString Root(){return FPaths::GetPath(Canonical(FPaths::ProjectSavedDir()));}
static FString Dir(){return Root()/TEXT("auto-control");}
static int64 Attempt(){return FCString::Atoi(*FPaths::GetCleanFilename(Root()));}
static int64 UtcMs(){const auto T=FDateTime::UtcNow();return T.ToUnixTimestamp()*1000+T.GetMillisecond();}
static TSharedPtr<FJsonObject> Read(const FString& Path){
    if(!IsInsideRole(Path,Root())||!NoReparse(Path))return nullptr;
    const auto Size=IFileManager::Get().FileSize(*Path);
    if(Size<=0||Size>8192)return nullptr;
    FString S;TSharedPtr<FJsonObject> J;
    if(!FFileHelper::LoadFileToString(S,*Path)||!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(S),J))return nullptr;
    return J;
}
static bool Proof(){
    // Distinct local attestation; not security against arbitrary same-user code.
    static const bool Approved=[](){
        if(!Requested()||!FParse::Param(FCommandLine::Get(),TEXT("game"))||
           !FParse::Param(FCommandLine::Get(),TEXT("PWGv3Harness"))||
           !FParse::Param(FCommandLine::Get(),TEXT("PWGv3D2WriterPilot"))||
           FParse::Param(FCommandLine::Get(),TEXT("PWGv3DiagnosticA"))||
           FParse::Param(FCommandLine::Get(),TEXT("PWGv3Persistence"))||
           FParse::Param(FCommandLine::Get(),TEXT("PWGv3D2Pilot"))||
           !SafeToken(Arg(TEXT("PWGv3Run=")))||!Hex(Arg(TEXT("PWGv3Nonce=")),32)||
           !Hex(Arg(TEXT("PWGv3Commit=")),40)||!Hex(Arg(TEXT("PWGv3Build=")),64)||
           Attempt()<1||Attempt()>99||!NoReparse(Dir()))return false;
        if(!FParse::Param(FCommandLine::Get(),TEXT("RenderOffScreen"))||
           !FParse::Param(FCommandLine::Get(),TEXT("d3d12"))||
           !FParse::Param(FCommandLine::Get(),TEXT("windowed"))||
           !FParse::Param(FCommandLine::Get(),TEXT("unattended"))||
           !FParse::Param(FCommandLine::Get(),TEXT("nosplash"))||
           FParse::Param(FCommandLine::Get(),TEXT("fullscreen"))||
           FParse::Param(FCommandLine::Get(),TEXT("nullrhi")))return false;
        auto J=Read(Dir()/TEXT("proof.json"));
        return J&&Number(*J,TEXT("version"),1)&&Eq(*J,TEXT("status"),TEXT("PILOT_APPROVED"))&&
           Eq(*J,TEXT("run_id"),Arg(TEXT("PWGv3Run=")))&&Eq(*J,TEXT("role"),Arg(TEXT("PWGv3Role=")))&&
           Eq(*J,TEXT("nonce"),Arg(TEXT("PWGv3Nonce=")))&&Number(*J,TEXT("attempt"),Attempt())&&
           Eq(*J,TEXT("commit"),Arg(TEXT("PWGv3Commit=")))&&Eq(*J,TEXT("build_id"),Arg(TEXT("PWGv3Build=")))&&
           Eq(*J,TEXT("map"),MapPackage)&&Eq(*J,TEXT("input_backend"),TEXT("native_key"))&&
           Eq(*J,TEXT("display"),TEXT("offscreen_rendered"))&&Eq(*J,TEXT("evidence"),TEXT("game_viewport"))&&
           Eq(*J,TEXT("profile"),TEXT("ephemeral"))&&Eq(*J,TEXT("role_root"),Root())&&
           True(*J,TEXT("writer_preprobe_reviewed"))&&True(*J,TEXT("isolated_launch_reviewed"))&&
           True(*J,TEXT("background_launch_reviewed"));
    }();
    return Approved&&NoReparse(Dir())&&IFileManager::Get().DirectoryExists(*Dir());
}
static bool NewBytes(const FString& Path,const TArray<uint8>& Bytes){
    const FString Tmp=Path+TEXT(".tmp");
    if(!IsInsideRole(Path,Root())||!NoReparse(Tmp)||IFileManager::Get().FileExists(*Path)||IFileManager::Get().FileExists(*Tmp))return false;
    if(!FFileHelper::SaveArrayToFile(Bytes,*Tmp))return false;
    return ::MoveFileExW(*Tmp,*Path,MOVEFILE_WRITE_THROUGH)!=0;
}
static bool NewJson(const FString& Path,const TSharedPtr<FJsonObject>& J){
    FString Out;auto Writer=TJsonWriterFactory<>::Create(&Out);
    if(!FJsonSerializer::Serialize(J,Writer))return false;
    FTCHARToUTF8 Utf(*Out);TArray<uint8> B;
    B.Append(reinterpret_cast<const uint8*>(Utf.Get()),Utf.Length());
    return NewBytes(Path,B);
}
static FString Sha(TArray<uint8>& Bytes){
    BCRYPT_ALG_HANDLE Alg=nullptr;uint8 Digest[32]={};
    if(BCryptOpenAlgorithmProvider(&Alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)return FString();
    const auto Status=BCryptHash(Alg,nullptr,0,Bytes.GetData(),ULONG(Bytes.Num()),Digest,sizeof(Digest));
    BCryptCloseAlgorithmProvider(Alg,0);
    return Status<0?FString():BytesToHex(Digest,sizeof(Digest)).ToLower();
}
static std::string Std(const FString& S){return TCHAR_TO_UTF8(*S);}
static FKey ToKey(const std::string& K){
    if(K=="A")return EKeys::A;if(K=="D")return EKeys::D;if(K=="SpaceBar")return EKeys::SpaceBar;
    if(K=="LeftControl")return EKeys::LeftControl;if(K=="LeftShift")return EKeys::LeftShift;return FKey();
}
static bool Decode(const FJsonObject& J,Command& C){
    FString Run,Role,Nonce,Pawn,Phase,Op,K;
    if(!Str(J,TEXT("run_id"),Run)||!Str(J,TEXT("role"),Role)||!Str(J,TEXT("nonce"),Nonce)||
       !Str(J,TEXT("pawn_id"),Pawn)||!Str(J,TEXT("phase"),Phase)||!Str(J,TEXT("op"),Op)||!Str(J,TEXT("key"),K)||
       !Int(J,TEXT("version"),C.version)||!Int(J,TEXT("attempt"),C.id.attempt)||!Int(J,TEXT("pid"),C.id.pid)||
       !Int(J,TEXT("pawn_epoch"),C.id.pawnEpoch)||!Int(J,TEXT("ready_epoch"),C.id.readyEpoch)||
       !Int(J,TEXT("command_seq"),C.seq)||!Int(J,TEXT("issued_utc_ms"),C.issued)||
       !Int(J,TEXT("ttl_ms"),C.ttl)||!Int(J,TEXT("lease_ms"),C.lease))return false;
    C.id.run=Std(Run);C.id.role=Std(Role);C.id.nonce=Std(Nonce);C.id.pawn=Std(Pawn);
    C.phase=Std(Phase);C.op=Std(Op);C.key=Std(K);return true;
}
struct FHeld{FInputDeviceId Device=INPUTDEVICEID_NONE;double Until=0;};
struct FSession{
    TWeakObjectPtr<APWGv3SandboxController> Owner;
    TWeakObjectPtr<UGameViewportClient> View;
    FDelegateHandle DrawHook, CaptureHook;
    TMap<FKey,FHeld> Held;
    int64 LastSeq=0,NextTransport=1,DrawCount=0,DrawFrame=0,LastDispatchSeq=0;
    double NextPoll=0,LastCapture=-100,LastPublishedAt=-100;
    int64 LastPublishedSeq=0;
    FKey ExpectedKey;
    FInputDeviceId ExpectedDevice=INPUTDEVICEID_NONE;
    EInputEvent ExpectedEvent=IE_Released;
    bool bReachedController=false,bViewportHandled=false;
    bool bDispatch=false,bFatal=false;
    FString LastReason;
    Identity Live;
    int64 CaptureTransport=0,CaptureSeq=0,CaptureDraw=0,CaptureStateSeq=0;
    double CaptureUntil=0;
    bool bCaptureReady=false;
    TWeakObjectPtr<APawn> CapturePawn;
    FViewport* CaptureViewport=nullptr; // identity only; dereference only exact callback argument
    Identity CaptureIdentity;
};
static FSession S;
static bool Dispatching(){return S.bDispatch;}
static void Published(int64 Seq){S.LastPublishedSeq=Seq;S.LastPublishedAt=FPlatformTime::Seconds();}
static bool Fresh(int64 Seq){return Seq==S.LastPublishedSeq&&FPlatformTime::Seconds()-S.LastPublishedAt<.5;}
static void NoteControllerEvent(APWGv3SandboxController* PC,const FInputKeyEventArgs& Args){
    if(S.Owner.Get()==PC&&S.bDispatch&&Args.Key==S.ExpectedKey&&Args.Event==S.ExpectedEvent&&Args.InputDevice==S.ExpectedDevice)
        S.bReachedController=true;
}
static bool Event(APWGv3SandboxController* PC,const FKey& K,FInputDeviceId Device,bool Down,bool Cleanup=false){
    if(!PC||!IsInGameThread()||!PC->IsLocalController()||!Device.IsValid())return false;
    auto* V=PC->GetWorld()?PC->GetWorld()->GetGameViewport():nullptr;
    TGuardValue<bool> Scope(S.bDispatch,true);
    auto Args=FInputKeyEventArgs::CreateSimulated(K,Down?IE_Pressed:IE_Released,Down?1.f:0.f,-1,Device,false,V?V->Viewport:nullptr);
    // Emergency release only: bypass viewport and panel, never a press.
    if(Cleanup&&!Down)return PC->APlayerController::InputKey(Args);
    if(!V||!V->Viewport)return false;
    S.ExpectedKey=K;S.ExpectedDevice=Device;S.ExpectedEvent=Args.Event;S.bReachedController=false;
    S.bViewportHandled=V->InputKey(Args);
    // Installed UPlayerInput queues the key even when returning false (unhandled).
    // Only the matching controller entry proves routing; action and motion are separate observations.
    return S.bReachedController;
}
static void ReleaseAll(APWGv3SandboxController* PC,const TCHAR* Why){
    if(S.Held.IsEmpty())return;
    for(const auto& P:S.Held)Event(PC,P.Key,P.Value.Device,false,true);
    UE_LOG(LogPWGv3Sandbox,Display,TEXT("PWG_AUTO_RELEASE reason=%s count=%d"),Why,S.Held.Num());
    S.Held.Reset();S.LastReason=Why;
}
static void Stop(APWGv3SandboxController* PC,const TCHAR* Why,bool Fatal=false){
    if(S.Owner.Get()!=PC)return;
    ReleaseAll(PC,Why);
    if(Fatal)S.bFatal=true;
    if(S.CaptureTransport){S.bFatal=true;S.CaptureTransport=0;}
}
static void End(APWGv3SandboxController* PC){
    if(S.Owner.Get()!=PC)return;
    Stop(PC,TEXT("teardown"),true);
    if(auto* V=S.View.Get())V->OnEndDraw().Remove(S.DrawHook);
    UGameViewportClient::OnViewportRendered().Remove(S.CaptureHook);
    S.CaptureHook.Reset();S.DrawHook.Reset();S.View.Reset();S.Owner.Reset();
}
static TSharedPtr<FJsonObject> Ack(int64 T,int64 Seq,bool Accepted,const TCHAR* Reason,int64 StateSeq){
    auto J=MakeShared<FJsonObject>();
    J->SetNumberField(TEXT("version"),1);J->SetNumberField(TEXT("transport_seq"),T);
    J->SetNumberField(TEXT("command_seq"),Seq);J->SetBoolField(TEXT("accepted"),Accepted);
    J->SetStringField(TEXT("reason"),Reason);J->SetStringField(TEXT("run_id"),Arg(TEXT("PWGv3Run=")));
    J->SetStringField(TEXT("role"),Arg(TEXT("PWGv3Role=")));J->SetStringField(TEXT("nonce"),Arg(TEXT("PWGv3Nonce=")));
    J->SetNumberField(TEXT("attempt"),Attempt());J->SetNumberField(TEXT("pid"),FPlatformProcess::GetCurrentProcessId());
    J->SetStringField(TEXT("pawn_id"),UTF8_TO_TCHAR(S.Live.pawn.c_str()));
    J->SetNumberField(TEXT("pawn_epoch"),S.Live.pawnEpoch);J->SetNumberField(TEXT("ready_epoch"),S.Live.readyEpoch);
    J->SetNumberField(TEXT("state_seq"),StateSeq);J->SetNumberField(TEXT("frame"),double(GFrameCounter));
    J->SetNumberField(TEXT("utc_ms"),UtcMs());J->SetStringField(TEXT("injection_layer"),TEXT("game_viewport_fkey"));return J;
}
static FString Name(const TCHAR* Prefix,int64 N,const TCHAR* Ext){
    return FString::Printf(TEXT("%s-%06lld.%s"),Prefix,static_cast<long long>(N),Ext);
}
static bool PublishAck(APWGv3SandboxController* PC,int64 T,const TSharedPtr<FJsonObject>& J){
    if(NewJson(Dir()/Name(TEXT("ack"),T,TEXT("json")),J))return true;
    Stop(PC,TEXT("ack_io"),true);return false;
}
static bool CaptureCurrent(APWGv3SandboxController* PC,FViewport* VP){
    auto* V=S.View.Get();auto* W=PC?PC->GetWorld():nullptr;
    APawn* P=PC?PC->GetPawn():nullptr;
    const auto* PS=PC?PC->GetPlayerState<APWGv3SandboxPlayerState>():nullptr;
    const auto* GS=W?W->GetGameState<APWGv3SandboxGameState>():nullptr;
    return IsInGameThread()&&PC&&PC==S.Owner.Get()&&PC->IsLocalController()&&V&&W&&W->GetGameViewport()==V&&VP&&VP==V->Viewport&&VP==S.CaptureViewport&&
        P&&P==S.CapturePawn.Get()&&P->GetController()==PC&&P->IsLocallyControlled()&&!P->IsActorBeingDestroyed()&&!PC->IsMoveInputIgnored()&&
        PS&&GS&&GS->bFixtureReady&&!GS->bPersistenceEnabled&&PS->PawnEpoch==S.CaptureIdentity.pawnEpoch&&GS->ReadyEpoch==S.CaptureIdentity.readyEpoch&&
        Std(PS->ConnectionId+TEXT(":")+FString::FromInt(PS->PawnEpoch))==S.CaptureIdentity.pawn&&
        S.Live.pawn==S.CaptureIdentity.pawn&&S.Live.pawnEpoch==S.CaptureIdentity.pawnEpoch&&S.Live.readyEpoch==S.CaptureIdentity.readyEpoch&&
        S.LastSeq==S.CaptureSeq&&S.bCaptureReady&&!S.bFatal&&Proof()&&Fresh(S.LastPublishedSeq)&&
        FSlateApplication::IsInitialized()&&FSlateApplication::Get().IsRenderingOffScreen()&&GDynamicRHI&&FString(GDynamicRHI->GetName()).Equals(TEXT("D3D12"),ESearchCase::IgnoreCase);
}
static void CaptureReject(APWGv3SandboxController* PC,int64 StateSeq,const TCHAR* Why,bool Fatal){
    if(!S.CaptureTransport)return;
    const auto T=S.CaptureTransport,Q=S.CaptureSeq;S.CaptureTransport=0;
    auto J=Ack(T,Q,false,Fatal?TEXT("readback_deadline_overrun"):TEXT("capture_unavailable"),StateSeq);
    J->SetStringField(TEXT("capture_diagnostic"),Why);
    if(Fatal)Stop(PC,Why,true);
    S.LastCapture=FPlatformTime::Seconds();PublishAck(PC,T,J);
}
static void CaptureRendered(FViewport* VP){
    // UE 5.8.1 FViewport::Draw: after Canvas.Flush_GameThread, before EnqueueEndRenderFrame.
    // Static delegate may fire for unrelated viewports: never inspect their texture.
    if(!S.CaptureTransport||!IsInGameThread()||VP!=S.CaptureViewport)return;
    auto* PC=S.Owner.Get();if(!PC)return;
    const double Now=FPlatformTime::Seconds();
    if(Now>=S.CaptureUntil){CaptureReject(PC,S.LastPublishedSeq,TEXT("capture_deadline_before_readback"),true);return;}
    if(!CaptureCurrent(PC,VP)||S.DrawCount<=S.CaptureDraw){CaptureReject(PC,S.LastPublishedSeq,TEXT("capture_identity_or_draw"),false);return;}
    const auto T=S.CaptureTransport,Q=S.CaptureSeq;
    const int64 Frame=int64(GFrameCounter),StateSeq=S.LastPublishedSeq;
    const FIntPoint Size=VP->GetSizeXY();
    auto J=Ack(T,Q,false,TEXT("capture_unavailable"),StateSeq);
    const TCHAR* Why=TEXT("capture_size");
    TArray<FColor> Pixels;
    bool Valid=false;
    FIntPoint ActualSize(0,0);
    EPixelFormat Format=PF_Unknown;
    if(Size.X>=320&&Size.Y>=180&&Size.X<=1920&&Size.Y<=1080){
        // Strong texture acquired on the ordered RT command, before EndDrawingCommand.
        // Synchronous flush keeps viewport and stack results alive; watchdog remains external.
        ENQUEUE_RENDER_COMMAND(PWGAutoViewportReadback)([VP,Size,&Pixels,&Valid,&ActualSize,&Format](FRHICommandListImmediate& RHICmdList){
            const FTextureRHIRef Texture=VP->GetShaderResourceTexture();
            if(!Texture.IsValid())return;
            Valid=true;
            ActualSize=FIntPoint(Texture->GetSizeX(),Texture->GetSizeY());
            Format=Texture->GetFormat();
            if(ActualSize!=Size||Texture->GetNumSamples()!=1||
                (Format!=PF_B8G8R8A8&&Format!=PF_R8G8B8A8&&Format!=PF_A2B10G10R10))return;
            RHICmdList.ReadSurfaceData(Texture.GetReference(),FIntRect(0,0,Size.X,Size.Y),Pixels,FReadSurfaceDataFlags(RCM_UNorm));
        });
        FlushRenderingCommands();
        Why=!Valid?TEXT("null_texture"):ActualSize!=Size?TEXT("texture_size_mismatch"):Pixels.Num()!=Size.X*Size.Y?TEXT("unsupported_or_readback_failed"):TEXT("blank_or_uniform");
        J->SetBoolField(TEXT("texture_valid"),Valid);
        J->SetNumberField(TEXT("texture_width"),ActualSize.X);J->SetNumberField(TEXT("texture_height"),ActualSize.Y);
        J->SetStringField(TEXT("texture_format"),Format==PF_B8G8R8A8?TEXT("PF_B8G8R8A8"):Format==PF_R8G8B8A8?TEXT("PF_R8G8B8A8"):Format==PF_A2B10G10R10?TEXT("PF_A2B10G10R10"):TEXT("unsupported"));
        J->SetNumberField(TEXT("texture_format_id"),int32(Format));J->SetNumberField(TEXT("texture_frame"),Frame);
        J->SetStringField(TEXT("texture_source"),TEXT("viewport_rendered_shader_resource"));
        if(Valid&&ActualSize==Size&&Pixels.Num()==Size.X*Size.Y){
            int32 MinR=255,MinG=255,MinB=255,MaxR=0,MaxG=0,MaxB=0;
            for(auto& Pixel:Pixels){
                MinR=FMath::Min(MinR,int32(Pixel.R));MinG=FMath::Min(MinG,int32(Pixel.G));MinB=FMath::Min(MinB,int32(Pixel.B));
                MaxR=FMath::Max(MaxR,int32(Pixel.R));MaxG=FMath::Max(MaxG,int32(Pixel.G));MaxB=FMath::Max(MaxB,int32(Pixel.B));Pixel.A=255;
            }
            if(FMath::Max3(MaxR,MaxG,MaxB)>8&&FMath::Max3(MaxR-MinR,MaxG-MinG,MaxB-MinB)>8){
                Why=TEXT("encode_or_write_failed");
                TArray64<uint8> Png;
                if(FPlatformTime::Seconds()<S.CaptureUntil&&CaptureCurrent(PC,VP)){
                    FImageUtils::PNGCompressImageArray(Size.X,Size.Y,TArrayView64<const FColor>(Pixels.GetData(),Pixels.Num()),Png);
                    if(Png.Num()>0&&Png.Num()<=16*1024*1024){
                        TArray<uint8> Bytes;Bytes.Append(Png.GetData(),int32(Png.Num()));
                        const FString Hash=Sha(Bytes),File=Name(TEXT("frame"),T,TEXT("png"));
                        if(FPlatformTime::Seconds()<S.CaptureUntil&&CaptureCurrent(PC,VP)&&!Hash.IsEmpty()&&NewBytes(Dir()/File,Bytes)){
                            J->SetBoolField(TEXT("accepted"),true);J->SetStringField(TEXT("reason"),TEXT("viewport_readback"));Why=TEXT("ok");
                            J->SetStringField(TEXT("capture_kind"),TEXT("game_viewport"));J->SetStringField(TEXT("file"),File);
                            J->SetStringField(TEXT("sha256"),Hash);J->SetNumberField(TEXT("bytes"),Bytes.Num());
                            J->SetNumberField(TEXT("width"),Size.X);J->SetNumberField(TEXT("height"),Size.Y);
                            J->SetNumberField(TEXT("draw_frame"),Frame);J->SetNumberField(TEXT("requested_state_seq"),S.CaptureStateSeq);
                            J->SetStringField(TEXT("camera"),GetPathNameSafe(PC->GetViewTarget()));J->SetStringField(TEXT("rhi"),GDynamicRHI->GetName());
                        }
                    }
                }
            }
        }
    }
    const double Finished=FPlatformTime::Seconds();S.CaptureTransport=0;
    J->SetNumberField(TEXT("readback_ms"),(Finished-Now)*1000.);
    if(Finished>=S.CaptureUntil){
        J->SetBoolField(TEXT("accepted"),false);J->SetStringField(TEXT("reason"),TEXT("readback_deadline_overrun"));Why=TEXT("readback_deadline_overrun");
        Stop(PC,Why,true);
    }else if(!CaptureCurrent(PC,VP)){
        J->SetBoolField(TEXT("accepted"),false);J->SetStringField(TEXT("reason"),TEXT("capture_unavailable"));Why=TEXT("capture_identity_after_readback");
    }
    J->SetStringField(TEXT("capture_diagnostic"),Why);
    UE_LOG(LogPWGv3Sandbox,Display,TEXT("PWG_AUTO_CAPTURE frame=%lld valid=%d format=%d size=%dx%d ms=%.3f result=%s"),static_cast<long long>(Frame),Valid,int32(Format),ActualSize.X,ActualSize.Y,(Finished-Now)*1000.,Why);
    S.LastCapture=Finished;PublishAck(PC,T,J);
}
static void Tick(APWGv3SandboxController* PC,bool Ready,int64 StateSeq,const FString& PawnId,int32 PawnEpoch,int32 ReadyEpoch,const UEnhancedPlayerInput* EP,const UEnhancedInputComponent* EI){
    if(!Requested()||!IsInGameThread()||!PC->IsLocalController())return;
    if(S.Owner.IsValid()&&S.Owner.Get()!=PC){Stop(S.Owner.Get(),TEXT("second_local_controller"),true);return;}
    if(!S.Owner.IsValid())S.Owner=PC;
    auto* LP=PC->GetLocalPlayer();auto* V=PC->GetWorld()?PC->GetWorld()->GetGameViewport():nullptr;
    Ready=Ready&&Proof()&&Fresh(StateSeq)&&FSlateApplication::IsInitialized()&&FSlateApplication::Get().IsRenderingOffScreen()&&GDynamicRHI&&FString(GDynamicRHI->GetName()).Equals(TEXT("D3D12"),ESearchCase::IgnoreCase)&&LP&&V&&V->Viewport&&PC->GetWorld()->GetGameInstance()&&PC->GetWorld()->GetGameInstance()->GetLocalPlayers().Num()==1;
    if(V&&S.View.Get()!=V){
        if(auto* Old=S.View.Get())Old->OnEndDraw().Remove(S.DrawHook);
        UGameViewportClient::OnViewportRendered().Remove(S.CaptureHook);
        S.View=V;S.DrawHook=V->OnEndDraw().AddLambda([](){++S.DrawCount;S.DrawFrame=int64(GFrameCounter);});
        S.CaptureHook=UGameViewportClient::OnViewportRendered().AddStatic(&CaptureRendered);
    }
    Identity Live{Std(Arg(TEXT("PWGv3Run="))),Std(Arg(TEXT("PWGv3Role="))),Std(Arg(TEXT("PWGv3Nonce="))),Std(PawnId),
        Attempt(),FPlatformProcess::GetCurrentProcessId(),PawnEpoch,ReadyEpoch};
    if(S.Live.pawn!=Live.pawn||S.Live.pawnEpoch!=Live.pawnEpoch||S.Live.readyEpoch!=Live.readyEpoch)
        Stop(PC,TEXT("epoch_changed"));
    S.Live=Live;const double Now=FPlatformTime::Seconds();
    if(!Ready||S.bFatal)ReleaseAll(PC,TEXT("not_ready_or_fault"));
    for(auto It=S.Held.CreateIterator();It;++It){
        if(Now>=It.Value().Until){
            Event(PC,It.Key(),It.Value().Device,false,true);
            UE_LOG(LogPWGv3Sandbox,Display,TEXT("PWG_AUTO_EXPIRE key=%s"),*It.Key().ToString());
            It.RemoveCurrent();
        }
    }
    for(const auto& H:S.Held)if(!PC->IsInputKeyDown(H.Key)){
        Stop(PC,TEXT("held_state_lost"),true);break;
    }
    S.bCaptureReady=Ready&&!S.bFatal;
    if(S.CaptureTransport&&(!S.bCaptureReady||Now>=S.CaptureUntil))CaptureReject(PC,StateSeq,Now>=S.CaptureUntil?TEXT("capture_deadline_no_draw"):TEXT("capture_not_ready"),Now>=S.CaptureUntil);
    if(S.bFatal||!Proof()||S.CaptureTransport||Now<S.NextPoll||S.NextTransport>MaxRequests)return;
    S.NextPoll=Now+.025;
    const int64 T=S.NextTransport;
    const FString File=Dir()/Name(TEXT("request"),T,TEXT("json"));
    if(!IFileManager::Get().FileExists(*File))return;
    ++S.NextTransport;auto J=Read(File);Command C;
    const bool Decoded=J&&Decode(*J,C)&&Number(*J,TEXT("transport_seq"),T);
    const int64 Wall=UtcMs();
    const char* Error=Decoded?Check(C,Live,S.LastSeq,Wall,Ready):"malformed";
    if(Error){PublishAck(PC,T,Ack(T,Decoded?C.seq:0,false,UTF8_TO_TCHAR(Error),StateSeq));return;}
    S.LastSeq=C.seq;
    if(C.op=="capture"){
        double CaptureDeadline=Now+FMath::Min(2.,double(C.ttl-(Wall-C.issued>0?Wall-C.issued:0))/1000.);
        for(const auto& H:S.Held)CaptureDeadline=FMath::Min(CaptureDeadline,H.Value.Until-.1);
        if(Now-S.LastCapture<.5||CaptureDeadline-Now<.75){
            PublishAck(PC,T,Ack(T,C.seq,false,TEXT("capture_rate_or_held"),StateSeq));return;
        }
        S.CaptureTransport=T;S.CaptureSeq=C.seq;S.CaptureDraw=S.DrawCount;S.CaptureStateSeq=StateSeq;
        S.CaptureUntil=CaptureDeadline;S.CaptureIdentity=Live;S.CapturePawn=PC->GetPawn();S.CaptureViewport=V->Viewport;return;
    }
    bool Accepted=true;const TCHAR* Reason=TEXT("dispatched");
    if(C.op=="cancel"){ReleaseAll(PC,TEXT("cancel"));Reason=TEXT("cancelled");}
    else{
        const FKey K=ToKey(C.key);
        bool Bound=false;
        if(EP&&EI)for(const auto& Mapping:EP->GetEnhancedActionMappingsView()){
            if(Mapping.Key!=K||!Mapping.Action)continue;
            for(const auto& Binding:EI->GetActionEventBindings()){
                if(Binding&&Binding->GetAction()==Mapping.Action.Get()){Bound=true;break;}
            }
            if(Bound)break;
        }
        if(C.op!="release"&&!Bound){Accepted=false;Reason=TEXT("key_not_bound_to_pawn_action");Stop(PC,Reason,true);}
        else if(C.op=="release"){
            if(auto* H=S.Held.Find(K)){
                Accepted=Event(PC,K,H->Device,false);
                if(!Accepted){Event(PC,K,H->Device,false,true);Reason=TEXT("viewport_release_rejected");S.bFatal=true;}
                S.Held.Remove(K);
                if(!Accepted)ReleaseAll(PC,TEXT("viewport_release_rejected"));
            }else{Accepted=false;Reason=TEXT("not_held");}
        }else if(auto* H=S.Held.Find(K)){
            if(C.op=="press"){Accepted=false;Reason=TEXT("already_held");}
            else if(!PC->IsInputKeyDown(K)){
                ReleaseAll(PC,TEXT("held_state_lost"));S.bFatal=true;Accepted=false;Reason=TEXT("held_state_lost");
            }else{H->Until=Now+double(LeaseMs(C,Wall))/1000.;Reason=TEXT("lease_renewed");}
        }else{
            auto& Mapper=IPlatformInputDeviceMapper::Get();
            const auto Device=Mapper.GetDefaultInputDevice();
            if(!Device.IsValid()||Mapper.GetUserForInputDevice(Device)!=LP->GetPlatformUserId()){
                Accepted=false;Reason=TEXT("device_not_owned");
            }else if(PC->IsInputKeyDown(K)){Accepted=false;Reason=TEXT("key_already_down");}
            else{
                S.Held.Add(K,FHeld{Device,Now+double(LeaseMs(C,Wall))/1000.});
                Accepted=Event(PC,K,Device,true);
                if(!Accepted){ReleaseAll(PC,TEXT("viewport_route_rejected"));S.bFatal=true;Reason=TEXT("viewport_route_rejected");}
            }
        }
    }
    S.LastDispatchSeq=C.seq;S.LastReason=Reason;
    UE_LOG(LogPWGv3Sandbox,Display,TEXT("PWG_AUTO_INPUT seq=%lld op=%s key=%s accepted=%d frame=%llu"),
        static_cast<long long>(C.seq),UTF8_TO_TCHAR(C.op.c_str()),UTF8_TO_TCHAR(C.key.c_str()),Accepted,static_cast<unsigned long long>(GFrameCounter));
    PublishAck(PC,T,Ack(T,C.seq,Accepted,Reason,StateSeq));
}
static TSharedPtr<FJsonObject> Observation(){
    auto J=MakeShared<FJsonObject>();J->SetStringField(TEXT("input_backend"),TEXT("native_key"));
    J->SetStringField(TEXT("display"),TEXT("offscreen_rendered"));J->SetStringField(TEXT("injection_layer"),TEXT("game_viewport_fkey"));
    J->SetNumberField(TEXT("attempt"),Attempt());J->SetNumberField(TEXT("last_command_seq"),S.LastSeq);
    J->SetNumberField(TEXT("last_dispatch_seq"),S.LastDispatchSeq);J->SetNumberField(TEXT("held_count"),S.Held.Num());
    J->SetNumberField(TEXT("frame"),double(GFrameCounter));J->SetNumberField(TEXT("draw_count"),S.DrawCount);
    J->SetBoolField(TEXT("fault"),S.bFatal);J->SetStringField(TEXT("last_reason"),S.LastReason);
    J->SetBoolField(TEXT("last_viewport_handled"),S.bViewportHandled);
    J->SetBoolField(TEXT("last_controller_route_observed"),S.bReachedController);
    J->SetBoolField(TEXT("slate_offscreen"),FSlateApplication::IsInitialized()&&FSlateApplication::Get().IsRenderingOffScreen());return J;
}
}
#endif
