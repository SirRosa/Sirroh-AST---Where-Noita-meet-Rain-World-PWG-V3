#pragma once
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "SandboxPanel/PWGv3FixtureCore.h"
#include "SandboxPanel/PWGv3SandboxPanelObservation.h"
#include "PWGv3SandboxPanelHUD.generated.h"

class FPWGv3SandboxPanelService;

// F2 opts in on the exact Sandbox GM/controller, no global HUD or input mapping.
// Client may inspect and click, but every world operation is denied locally;
// there is no RPC. F2 owns cursor/focus/input-mode lifecycle.
UCLASS(NotBlueprintable, NotPlaceable)
class AST_PWGV3_API APWGv3SandboxPanelHUD final : public AHUD
{
    GENERATED_BODY()
public:
    void AttachService(FPWGv3SandboxPanelService* InService);
    void SetPanelVisible(bool bValue);
    bool SetDraftRequest(const PWGv3Fixture::Request& Value);
    bool WantsPersistence() const { return bDesiredPersistence; }
    bool IsPanelVisible() const { return bPanelVisible; }
    const PWGv3Fixture::Request& GetDraftRequest() const { return Draft; }
    const FString& GetLocalStatus() const { return LocalStatus; }
    int64 GetClickSequence() const { return ClickSequence; }
    FName GetLastClick() const { return LastClick; }
    virtual void DrawHUD() override;
    virtual void NotifyHitBoxClick(FName BoxName) override;
private:
    bool AllowedView() const;
    void Button(const TCHAR* Key,const FString& Label,float X,float Y,float Width=54);
    FPWGv3SandboxPanelService* Service=nullptr; // non-owning, detach before GM teardown
    PWGv3Fixture::Request Draft;
    FPWGv3SandboxPanelObservation Observation;
    FString LocalStatus=TEXT("NOT_READY: integration pending");
    double LastObserve=-1;
    float LayoutScale=1.f;
    int64 ClickSequence=0;
    FName LastClick;
    bool bDraftInitialized=false;
    bool bPanelVisible=false;
    bool bDesiredPersistence=false;
};
