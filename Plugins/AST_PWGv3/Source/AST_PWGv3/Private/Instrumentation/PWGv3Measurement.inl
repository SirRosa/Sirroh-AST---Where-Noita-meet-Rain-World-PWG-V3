// GP-010-E1. Private native measurement bridge; included by the sandbox TU
// to reuse its validated role-path, token and atomic-publication helpers.
// No game mechanics, settings mutations, approval or production writer.
namespace PWGv3E
{
#if CSV_PROFILER && PLATFORM_WINDOWS
struct FPeerCounters
{
    double Time=0;
    int64 In=0, Out=0, Received=0, Lost=0;
};
struct FCapture
{
    TWeakObjectPtr<APlayerController> Owner;
    FString Dir, Id, Condition, File, StartName, StopName;
    TSharedPtr<FJsonObject> Requested;
    TSharedFuture<FString> Closed;
    double Started=0, NextSample=0, CpuMs=0, WallMs=0;
    int32 Phase=0; // 0 idle, 1 starting, 2 capturing, 3 closing
    bool bMenu=false, bLoading=false, bSettingsDrift=false, bMetricError=false, bTimedOut=false;
    TMap<FString,FPeerCounters> Peers;
    FDelegateHandle TickStart,TickEnd;
    double WorldTickBegin=0;
    TArray<double> ServerTicks;
};
static FCapture Capture;
static TWeakObjectPtr<APlayerController> PollOwner;
static double NextPoll=0;
static TSet<FString> Consumed;
static TMap<FString,TSharedPtr<FJsonObject>> Pending;
static double ThreadCpuMs()
{
    FILETIME Create, Exit, Kernel, User;
    if(!::GetThreadTimes(::GetCurrentThread(),&Create,&Exit,&Kernel,&User)) return -1;
    ULARGE_INTEGER K,U;
    K.LowPart=Kernel.dwLowDateTime; K.HighPart=Kernel.dwHighDateTime;
    U.LowPart=User.dwLowDateTime; U.HighPart=User.dwHighDateTime;
    return double(K.QuadPart+U.QuadPart)/10000.0;
}
static TSharedPtr<FJsonObject> ActualSettings(UWorld* World)
{
    if(!World || !World->GetGameViewport() || !GDynamicRHI) return nullptr;
    FVector2D Size;
    World->GetGameViewport()->GetViewportSize(Size);
    const auto* V=IConsoleManager::Get().FindConsoleVariable(TEXT("r.VSync"));
    const auto* F=IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS"));
    if(!V || !F || Size.X<=0 || Size.Y<=0) return nullptr;
    auto J=MakeShared<FJsonObject>();
    J->SetStringField(TEXT("resolution"),FString::Printf(TEXT("%dx%d"),FMath::RoundToInt(Size.X),FMath::RoundToInt(Size.Y)));
    J->SetStringField(TEXT("rhi"),GDynamicRHI->GetName());
    J->SetNumberField(TEXT("vsync"),V->GetInt());
    J->SetNumberField(TEXT("max_fps"),F->GetFloat());
    J->SetNumberField(TEXT("quality"),Scalability::GetQualityLevels().GetSingleQualityLevel());
    return J;
}
static TSharedPtr<FJsonObject> Profile(UWorld* World)
{
    auto J=MakeShared<FJsonObject>();
    const auto Actual=ActualSettings(World);
    if(Actual) J->SetObjectField(TEXT("settings"),Actual);
    if(World&&World->GetGameViewport()&&World->GetGameViewport()->Viewport)
        J->SetNumberField(TEXT("window_mode"),int32(World->GetGameViewport()->Viewport->GetWindowMode()));
    J->SetNumberField(TEXT("scalability_resolution_quality"),Scalability::GetQualityLevels().ResolutionQuality);
    for(const TCHAR* Key:{TEXT("r.ScreenPercentage"),TEXT("r.DynamicRes.OperationMode")})
        if(const auto* V=IConsoleManager::Get().FindConsoleVariable(Key)) J->SetNumberField(Key,V->GetFloat());
    return J;
}
static bool Match(const TSharedPtr<FJsonObject>& A,const TSharedPtr<FJsonObject>& B)
{
    if(!A||!B||A->Values.Num()!=5||B->Values.Num()!=5) return false;
    for(const TCHAR* K:{TEXT("resolution"),TEXT("rhi")})
    {
        FString X,Y;
        if(!A->TryGetStringField(K,X)||!B->TryGetStringField(K,Y)||X!=Y) return false;
    }
    for(const TCHAR* K:{TEXT("vsync"),TEXT("max_fps"),TEXT("quality")})
    {
        double X=0,Y=0;
        if(!A->TryGetNumberField(K,X)||!B->TryGetNumberField(K,Y)||!FMath::IsFinite(X)||!FMath::IsFinite(Y)||X!=Y) return false;
    }
    return true;
}
static TSharedPtr<FJsonObject> Ack(const FString& Id,const FString& Op,const FString& Condition,
    const TSharedPtr<FJsonObject>& Settings,bool bPass,const FString& Reason)
{
    auto J=MakeShared<FJsonObject>();
    J->SetNumberField(TEXT("version"),1);
    J->SetStringField(TEXT("run_id"),Arg(TEXT("PWGv3Run=")));
    J->SetStringField(TEXT("role"),Arg(TEXT("PWGv3Role=")));
    J->SetStringField(TEXT("nonce"),Arg(TEXT("PWGv3Nonce=")));
    J->SetStringField(TEXT("interval_id"),Id);
    J->SetStringField(TEXT("op"),Op);
    J->SetStringField(TEXT("condition"),Condition);
    J->SetStringField(TEXT("phase"),bPass?TEXT("gameplay"):TEXT("invalid"));
    J->SetStringField(TEXT("status"),bPass?TEXT("PASS"):TEXT("FAIL"));
    if(Settings) J->SetObjectField(TEXT("actual_settings"),Settings);
    if(!Reason.IsEmpty()) J->SetStringField(TEXT("reason"),Reason);
    J->SetStringField(TEXT("utc"),FDateTime::UtcNow().ToIso8601());
    J->SetNumberField(TEXT("mono_ms"),FPlatformTime::Seconds()*1000.);
    return J;
}
static void QueueAck(const FString& Name,const TSharedPtr<FJsonObject>& J)
{
    Consumed.Add(Name);
    Pending.Add(Name,J);
}
static void FlushAcks(const FString& Dir)
{
    for(auto It=Pending.CreateIterator();It;++It)
    {
        const FString Path=Dir/TEXT("acks")/It.Key();
        if(IFileManager::Get().FileExists(*Path))
        {
            // Never replace a prior acknowledgement; external modification is not success.
            UE_LOG(LogPWGv3Sandbox,Error,TEXT("E1_ACK_ALREADY_EXISTS %s"),*It.Key());
            It.RemoveCurrent();
        }
        else if(AtomicJson(Dir/TEXT("acks"),It.Key(),It.Value())) It.RemoveCurrent();
    }
}
static bool HashAndCount(const FString& Path,FString& Hash,int32& Count)
{
    TArray<uint8> Bytes;
    if(!FFileHelper::LoadFileToArray(Bytes,*Path)||Bytes.IsEmpty()) return false;
    BCRYPT_ALG_HANDLE Algorithm=nullptr;
    if(BCryptOpenAlgorithmProvider(&Algorithm,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0) return false;
    uint8 Digest[32]={};
    const NTSTATUS Status=BCryptHash(Algorithm,nullptr,0,Bytes.GetData(),static_cast<ULONG>(Bytes.Num()),Digest,sizeof(Digest));
    BCryptCloseAlgorithmProvider(Algorithm,0);
    if(Status<0) return false;
    Hash=BytesToHex(Digest,sizeof(Digest)).ToLower();
    FString Text;
    FFileHelper::BufferToString(Text,Bytes.GetData(),Bytes.Num());
    TArray<FString> Lines,Columns;
    Text.ParseIntoArrayLines(Lines);
    int32 Frame=INDEX_NONE;
    for(const auto& Line:Lines)
    {
        if(!Line.StartsWith(TEXT("EVENTS,"))) continue;
        Line.ParseIntoArray(Columns,TEXT(","),false);
        if(Columns.Contains(TEXT("FrameTime"))) Frame=Columns.Find(TEXT("FrameTime"));
    }
    if(Frame==INDEX_NONE) return false;
    Count=0;
    // The UE EVENTS field may be quoted with commas; count the same positive
    // finite FrameTime values as the external CSV parser, not total lines.
    for(const auto& Line:Lines)
    {
        if(Line.StartsWith(TEXT("EVENTS,"))||Line.StartsWith(TEXT("["))) continue;
        Columns.Reset();
        FString Cell; bool bQuoted=false;
        for(int32 I=0;I<Line.Len();++I)
        {
            const TCHAR Ch=Line[I];
            if(Ch=='"')
            {
                if(bQuoted&&I+1<Line.Len()&&Line[I+1]=='"'){Cell.AppendChar(Ch);++I;}
                else bQuoted=!bQuoted;
            }
            else if(Ch==','&&!bQuoted){Columns.Add(MoveTemp(Cell));Cell.Reset();}
            else Cell.AppendChar(Ch);
        }
        Columns.Add(MoveTemp(Cell));
        double V=0;
        if(!bQuoted&&Columns.IsValidIndex(Frame)&&LexTryParseString(V,*Columns[Frame])&&FMath::IsFinite(V)&&V>0) ++Count;
    }
    return Count>0;
}
static void Metric(FString& Lines,const TCHAR* Name,double Value,const TCHAR* Source,const FString& Peer=FString())
{
    if(!FMath::IsFinite(Value)||Value<0) return;
    auto J=MakeShared<FJsonObject>();
    J->SetStringField(TEXT("role"),Arg(TEXT("PWGv3Role=")));
    J->SetStringField(TEXT("nonce"),Arg(TEXT("PWGv3Nonce=")));
    J->SetStringField(TEXT("interval_id"),Capture.Id);
    J->SetStringField(TEXT("phase"),TEXT("gameplay"));
    J->SetStringField(TEXT("metric"),Name);
    J->SetStringField(TEXT("source"),Source);
    J->SetNumberField(TEXT("value"),Value);
    J->SetNumberField(TEXT("mono_ms"),FPlatformTime::Seconds()*1000.);
    J->SetStringField(TEXT("utc"),FDateTime::UtcNow().ToIso8601());
    if(!Peer.IsEmpty()) J->SetStringField(TEXT("peer_id"),Peer);
    FString Line;
    auto W=TJsonWriterFactory<TCHAR,TCondensedJsonPrintPolicy<TCHAR>>::Create(&Line);
    if(FJsonSerializer::Serialize(J,W)) Lines+=Line+TEXT("\n");
    else Capture.bMetricError=true;
}
static void SamplePeer(FString& Lines,UNetConnection* C,const FString& Id,double Now)
{
    if(!C||Id.IsEmpty()) return;
    FPeerCounters Current;
    Current.Time=Now;
    Current.In=C->InTotalBytes; Current.Out=C->OutTotalBytes;
    Current.Received=C->InTotalPackets; Current.Lost=C->InTotalPacketsLost;
    if(auto* Old=Capture.Peers.Find(Id))
    {
        const double Dt=Now-Old->Time;
        const int64 Received=Current.Received-Old->Received, Lost=Current.Lost-Old->Lost;
        if(Dt>0&&Current.In>=Old->In&&Current.Out>=Old->Out)
        {
            Metric(Lines,TEXT("PeerBytesInPerS"),double(Current.In-Old->In)/Dt,TEXT("UNetConnection.InTotalBytes.delta"),Id);
            Metric(Lines,TEXT("PeerBytesOutPerS"),double(Current.Out-Old->Out)/Dt,TEXT("UNetConnection.OutTotalBytes.delta"),Id);
        }
        if(Received>=0&&Lost>=0&&Received+Lost>0)
            Metric(Lines,TEXT("PeerPacketLoss"),100.*double(Lost)/double(Received+Lost),TEXT("UNetConnection.inbound.lost/(received+lost).percent"),Id);
    }
    Capture.Peers.Add(Id,Current);
    if(C->AvgLag>0.f) Metric(Lines,TEXT("PeerRTTMs"),double(C->AvgLag)*1000.,TEXT("UNetConnection.AvgLag.seconds"),Id);
}
static bool AppendMetrics(const FString& Lines)
{
    if(Lines.IsEmpty()) return true;
    const FString File=Capture.Dir/TEXT("metrics.jsonl");
    if(!NoReparse(File)) return false;
    // One writer per role. Compatible with B2 share-delete readers.
    // Retry only before any bytes are written, never retry a partial write.
    HANDLE H=INVALID_HANDLE_VALUE;
    DWORD Error=ERROR_SUCCESS;
    for(int32 Attempt=0;Attempt<4;++Attempt)
    {
        H=::CreateFileW(*File,FILE_APPEND_DATA,FILE_SHARE_READ|FILE_SHARE_DELETE,
            nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
        if(H!=INVALID_HANDLE_VALUE) break;
        Error=::GetLastError();
        if(Error!=ERROR_SHARING_VIOLATION&&Error!=ERROR_LOCK_VIOLATION) break;
        if(Attempt<3) FPlatformProcess::SleepNoStats(0.001f);
    }
    if(H==INVALID_HANDLE_VALUE)
    {
        UE_LOG(LogPWGv3Sandbox,Error,TEXT("E1_METRICS_OPEN_FAIL id=%s win32=%u"),*Capture.Id,Error);
        return false;
    }
    BY_HANDLE_FILE_INFORMATION Info{};
    if(!::GetFileInformationByHandle(H,&Info)||(Info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT))
    {
        ::CloseHandle(H);
        UE_LOG(LogPWGv3Sandbox,Error,TEXT("E1_METRICS_HANDLE_INVALID id=%s"),*Capture.Id);
        return false;
    }
    FTCHARToUTF8 Utf8(*Lines);
    DWORD Written=0;
    const DWORD Bytes=static_cast<DWORD>(Utf8.Length());
    const bool bWrite=::WriteFile(H,Utf8.Get(),Bytes,&Written,nullptr)!=0;
    Error=bWrite?ERROR_SUCCESS : ::GetLastError();
    const bool bClosed=::CloseHandle(H)!=0;
    if(!bWrite||Written!=Bytes||!bClosed)
    {
        UE_LOG(LogPWGv3Sandbox,Error,TEXT("E1_METRICS_WRITE_FAIL id=%s bytes=%u written=%u win32=%u close=%d"),
            *Capture.Id,Bytes,Written,Error,bClosed);
        return false;
    }
    return true;
}
static void FlushServerTicks(FString& Lines)
{
    for(double Ms:Capture.ServerTicks) Metric(Lines,TEXT("ServerTickMs"),Ms,TEXT("FWorldDelegates.OnWorldTickStart/End.host-world-wall-ms"));
    Capture.ServerTicks.Reset();
}
static void RemoveWorldHooks()
{
    if(Capture.TickStart.IsValid()) FWorldDelegates::OnWorldTickStart.Remove(Capture.TickStart);
    if(Capture.TickEnd.IsValid()) FWorldDelegates::OnWorldTickEnd.Remove(Capture.TickEnd);
    Capture.TickStart.Reset();Capture.TickEnd.Reset();Capture.WorldTickBegin=0;
}
static void AddWorldHooks(APlayerController* Owner)
{
    if(Owner->GetNetMode()!=NM_ListenServer||Capture.Condition==TEXT("baseline")) return;
    Capture.TickStart=FWorldDelegates::OnWorldTickStart.AddLambda([](UWorld* W,ELevelTick,float)
    {
        if(Capture.Phase==2&&Capture.Owner.IsValid()&&Capture.Owner->GetWorld()==W) Capture.WorldTickBegin=FPlatformTime::Seconds();
    });
    Capture.TickEnd=FWorldDelegates::OnWorldTickEnd.AddLambda([](UWorld* W,ELevelTick,float)
    {
        if(Capture.Phase==2&&Capture.Owner.IsValid()&&Capture.Owner->GetWorld()==W&&Capture.WorldTickBegin>0)
        {
            Capture.ServerTicks.Add((FPlatformTime::Seconds()-Capture.WorldTickBegin)*1000.);
            Capture.WorldTickBegin=0;
        }
    });
}
static void CloseCapture(FCsvProfiler* Csv)
{
    RemoveWorldHooks();
    Capture.Closed=Csv->EndCapture();Capture.Phase=3;
}
static void Sample(APlayerController* Owner,double Now)
{
    FString Lines;
    if(Capture.Condition!=TEXT("baseline"))
    {
        FlushServerTicks(Lines);
        UWorld* W=Owner->GetWorld();
        int32 Actors=0, Fixtures=0, Objects=0;
        for(TActorIterator<AActor> It(W);It;++It) if(!It->IsActorBeingDestroyed()) ++Actors;
        for(TActorIterator<APWGv3FixtureBlock> It(W);It;++It) if(!It->IsActorBeingDestroyed()) ++Fixtures;
        for(TObjectIterator<UObject> It;It;++It) ++Objects;
        Metric(Lines,TEXT("ActorCount/TotalActorCount"),Actors,TEXT("TActorIterator.active-world"));
        Metric(Lines,TEXT("FixtureCount"),Fixtures,TEXT("TActorIterator.PWGv3FixtureBlock"));
        Metric(Lines,TEXT("UObjectCount"),Objects,TEXT("TObjectIterator.process.non-CDO"));
        if(APawn* Pawn=Owner->GetPawn()) Metric(Lines,TEXT("YDriftCm"),FMath::Abs(Pawn->GetActorLocation().Y),TEXT("actual_pawn.abs_y_cm"));
        if(auto* Driver=W->GetNetDriver())
        {
            if(W->GetNetMode()==NM_Client)
                SamplePeer(Lines,Driver->ServerConnection,TEXT("server_connection"),Now);
            else for(UNetConnection* Conn:Driver->ClientConnections)
            {
                auto* PS=Conn&&Conn->PlayerController?Conn->PlayerController->GetPlayerState<APWGv3SandboxPlayerState>():nullptr;
                if(PS) SamplePeer(Lines,Conn,PS->ConnectionId,Now);
            }
        }
    }
    if(!AppendMetrics(Lines)) Capture.bMetricError=true;
}
static void Finish(APlayerController* Owner)
{
    FString Hash; int32 Count=0;
    const FString Path=Canonical(Capture.Closed.Get());
    const auto Actual=ActualSettings(Owner->GetWorld());
    const bool bFile=Path.Equals(Canonical(Capture.File),ESearchCase::IgnoreCase)&&
        IsInsideRole(Path,FPaths::GetPath(Capture.Dir))&&HashAndCount(Path,Hash,Count);
    FString Lines;
    FlushServerTicks(Lines);
    if(Capture.CpuMs>=0) Metric(Lines,TEXT("TelemetryCpuMs"),Capture.CpuMs,TEXT("Windows.GetThreadTimes.E1-bridge-scoped-total"));
    if(!AppendMetrics(Lines)) Capture.bMetricError=true;
    const bool bPass=bFile&&!Capture.bMenu&&!Capture.bLoading&&!Capture.bSettingsDrift&&!Capture.bMetricError&&!Capture.bTimedOut&&Match(Actual,Capture.Requested);
    auto J=Ack(Capture.Id,TEXT("measure_stop"),Capture.Condition,Actual,bPass,bPass?TEXT(""):TEXT("mixed_phase_settings_csv_or_metrics_failure"));
    auto Window=MakeShared<FJsonObject>();
    Window->SetStringField(TEXT("phase"),bPass?TEXT("gameplay"):TEXT("invalid"));
    Window->SetBoolField(TEXT("contains_loading"),Capture.bLoading);
    Window->SetBoolField(TEXT("contains_menu"),Capture.bMenu);
    Window->SetNumberField(TEXT("frame_count"),Count);
    Window->SetNumberField(TEXT("elapsed_wall_ms"),(FPlatformTime::Seconds()-Capture.Started)*1000.);
    J->SetObjectField(TEXT("window"),Window);
    J->SetNumberField(TEXT("instrumentation_wall_ms"),Capture.WallMs);
    J->SetObjectField(TEXT("actual_render_profile"),Profile(Owner->GetWorld()));
    J->SetNumberField(TEXT("e_world_hooks_at_close"),int32(Capture.TickStart.IsValid())+int32(Capture.TickEnd.IsValid()));
    J->SetBoolField(TEXT("metrics_io_error"),Capture.bMetricError);
    J->SetBoolField(TEXT("settings_drift"),Capture.bSettingsDrift);
    J->SetBoolField(TEXT("native_timeout"),Capture.bTimedOut);
    if(bFile){J->SetStringField(TEXT("csv_path"),Path);J->SetStringField(TEXT("csv_sha256"),Hash);}
    if(!Capture.StopName.IsEmpty()) QueueAck(Capture.StopName,J);
    UE_LOG(LogPWGv3Sandbox,Display,TEXT("E1_MEASURE_END id=%s pass=%d frames=%d"),*Capture.Id,bPass,Count);
    Capture=FCapture{};
}
static void End(APlayerController* Owner);
static bool ShouldTick()
{
    static const bool bHarness=FParse::Param(FCommandLine::Get(),TEXT("PWGv3Harness"));
    return bHarness&&(Capture.Phase!=0||FPlatformTime::Seconds()>=NextPoll);
}
static void Tick(APlayerController* Owner,const FString& Phase,bool bReady,TFunctionRef<bool()> Gate)
{
    const double Cpu=ThreadCpuMs(), Begin=FPlatformTime::Seconds();
    const bool bPoll=Begin>=NextPoll||PollOwner.Get()!=Owner;
    FString Dir=Capture.Dir;
    if(bPoll)
    {
        Dir=Canonical(Arg(TEXT("PWGv3Evidence=")));
        const FString Root=FPaths::GetPath(Canonical(FPaths::ProjectSavedDir()));
        if(!Gate()||!Dir.Equals(Root/TEXT("bridge"),ESearchCase::IgnoreCase)||!IsInsideRole(Dir,Root))
        {
            End(Owner);NextPoll=Begin+.1;return;
        }
    }
    if(PollOwner.Get()!=Owner)
    {
        if(Capture.Phase!=0) return;
        PollOwner=Owner;Consumed.Reset();Pending.Reset();NextPoll=0;
    }
    ON_SCOPE_EXIT
    {
        if(Capture.Phase!=0)
        {
            const double After=ThreadCpuMs();
            if(Cpu<0||After<Cpu||Capture.CpuMs<0) Capture.CpuMs=-1;
            else Capture.CpuMs+=After-Cpu;
            Capture.WallMs+=(FPlatformTime::Seconds()-Begin)*1000.;
        }
    };
    auto* Csv=FCsvProfiler::Get();
    if(Capture.Phase!=0)
    {
        Capture.bMenu|=Phase==TEXT("menu");
        Capture.bLoading|=Phase==TEXT("loading");
        if(!bReady&&Phase==TEXT("gameplay")) Capture.bLoading=true;
        if(Capture.Phase==1&&FCsvProfiler::IsCapturing())
        {
            Capture.Phase=2;
            AddWorldHooks(Owner);
            auto Actual=ActualSettings(Owner->GetWorld());
            const bool bPass=bReady&&!Capture.bMenu&&!Capture.bLoading&&Match(Actual,Capture.Requested);
            if(!bPass) Capture.bSettingsDrift=true;
            auto StartAck=Ack(Capture.Id,TEXT("measure_start"),Capture.Condition,Actual,bPass,bPass?TEXT(""):TEXT("start_phase_or_settings_changed"));
            StartAck->SetObjectField(TEXT("actual_render_profile"),Profile(Owner->GetWorld()));
            QueueAck(Capture.StartName,StartAck);
        }
        if(Capture.Phase==2 && (Begin-Capture.Started>100.||Capture.bMenu||Capture.bLoading||Capture.bSettingsDrift))
        {
            Capture.bTimedOut=Begin-Capture.Started>100.;
            // Close invalid captures immediately; keep waiting for stop request to
            // return a native FAIL rather than inventing a gameplay interval.
            CloseCapture(Csv);
        }
        if(Capture.Phase==2&&Begin>=Capture.NextSample)
        {
            Capture.NextSample=Begin+1.;
            if(!Match(ActualSettings(Owner->GetWorld()),Capture.Requested)) Capture.bSettingsDrift=true;
            if(!Capture.bMenu&&!Capture.bLoading&&!Capture.bSettingsDrift) Sample(Owner,Begin);
        }
        if(Capture.Phase==3&&Capture.Closed.IsValid()&&Capture.Closed.IsReady()&&!Capture.StopName.IsEmpty())
            Finish(Owner);
    }
    if(Begin<NextPoll) return;
    NextPoll=Begin+.1;
    const FString Requests=Dir/TEXT("requests"), Acks=Dir/TEXT("acks"), Data=Dir/TEXT("csv");
    if(!NoReparse(Requests)||!NoReparse(Acks)||!NoReparse(Data)||!IFileManager::Get().DirectoryExists(*Requests)) return;
    if(!IFileManager::Get().MakeDirectory(*Acks,true)||!IFileManager::Get().MakeDirectory(*Data,true)) return;
    FlushAcks(Dir);
    TArray<FString> Names;
    IFileManager::Get().FindFiles(Names,*(Requests/TEXT("*.json")),true,false);
    Names.Sort();
    for(const FString& Name:Names)
    {
        if(Consumed.Contains(Name)||IFileManager::Get().FileExists(*(Acks/Name))) continue;
        const FString Path=Requests/Name;
        const int64 Size=IFileManager::Get().FileSize(*Path);
        if(!NoReparse(Path)||Size<=0||Size>16384) continue;
        FString Text,Id,Op,Condition,Nonce,Run,Role;
        double Version=0;
        TSharedPtr<FJsonObject> J;
        const TSharedPtr<FJsonObject>* Settings=nullptr;
        if(!FFileHelper::LoadFileToString(Text,*Path)||!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),J)||!J||
            !J->TryGetNumberField(TEXT("version"),Version)||Version!=1||
            !J->TryGetStringField(TEXT("interval_id"),Id)||!SafeToken(Id)||
            !J->TryGetStringField(TEXT("op"),Op)||(Op!=TEXT("measure_start")&&Op!=TEXT("measure_stop"))||
            Name!=Id+TEXT("-")+Op+TEXT(".json")||
            !J->TryGetStringField(TEXT("condition"),Condition)||(Condition!=TEXT("baseline")&&Condition!=TEXT("telemetry")&&Condition!=TEXT("telemetry_capture"))||
            !J->TryGetStringField(TEXT("nonce"),Nonce)||Nonce!=Arg(TEXT("PWGv3Nonce="))||
            !J->TryGetStringField(TEXT("run_id"),Run)||Run!=Arg(TEXT("PWGv3Run="))||
            !J->TryGetStringField(TEXT("role"),Role)||Role!=Arg(TEXT("PWGv3Role="))||
            !J->TryGetObjectField(TEXT("settings"),Settings)||!Settings||!Settings->IsValid()) continue;
        auto Actual=ActualSettings(Owner->GetWorld());
        if(Op==TEXT("measure_start"))
        {
            const FString File=Data/(Id+TEXT(".csv"));
            if(!bReady||Phase!=TEXT("gameplay")||!Match(Actual,*Settings)||Capture.Phase!=0||
                FCsvProfiler::IsCapturing()||Csv->IsWritingFile()||Csv->IsEndCapturePending()||
                !NoReparse(File)||IFileManager::Get().FileExists(*File))
            {
                QueueAck(Name,Ack(Id,Op,Condition,Actual,false,TEXT("not_ready_settings_or_capture_busy")));continue;
            }
            Capture=FCapture{};
            Capture.Owner=Owner;Capture.Dir=Dir;Capture.Id=Id;Capture.Condition=Condition;
            Capture.File=File;Capture.Requested=*Settings;Capture.StartName=Name;
            Capture.Started=Begin;Capture.NextSample=Begin;Capture.Phase=1;
            Consumed.Add(Name);
            Csv->BeginCapture(-1,Data,Id+TEXT(".csv"));
            UE_LOG(LogPWGv3Sandbox,Display,TEXT("E1_MEASURE_START id=%s condition=%s"),*Id,*Condition);
        }
        else
        {
            if(Capture.Phase<2||Capture.Id!=Id||Capture.Condition!=Condition||!Match(Capture.Requested,*Settings)||!Capture.StopName.IsEmpty())
            {
                QueueAck(Name,Ack(Id,Op,Condition,Actual,false,TEXT("no_matching_capture")));continue;
            }
            Capture.StopName=Name;Consumed.Add(Name);
            Capture.bSettingsDrift|=!Match(Actual,Capture.Requested);
            if(Capture.Phase==2) CloseCapture(Csv);
        }
    }
    FlushAcks(Dir);
}
static void End(APlayerController* Owner)
{
    if(Capture.Owner.Get()==Owner&&Capture.Phase!=0)
    {
        RemoveWorldHooks();
        if(FCsvProfiler::IsCapturing()&&Capture.Phase!=3) FCsvProfiler::Get()->EndCapture();
        UE_LOG(LogPWGv3Sandbox,Warning,TEXT("E1_MEASURE_ABORT teardown id=%s"),*Capture.Id);
        Capture=FCapture{};
    }
    if(PollOwner.Get()==Owner){PollOwner.Reset();Consumed.Reset();Pending.Reset();}
}
#else
static bool ShouldTick() { return false; }
static TSharedPtr<FJsonObject> Profile(UWorld*) { return MakeShared<FJsonObject>(); }
static void Tick(APlayerController*,const FString&,bool,TFunctionRef<bool()>) {}
static void End(APlayerController*) {}
#endif
}
