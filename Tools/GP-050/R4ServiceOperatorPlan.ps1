[CmdletBinding()]
param(
    [ValidateSet('Plan','CaptureStopped','VerifyRollback')][string]$Action='Plan',
    [string]$Binary,[string]$Sha256,[string]$World,[string]$Seed,
    [string]$Epoch,[string]$Side,[string]$HostSid,[string]$PlanFile,[string]$OwnershipFile
)
# Read-only; no service, registry, permission, trust or filesystem mutations.
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
$script:R4Name='PWG-R4-Test'
$script:R4Root='C:\ProgramData\PWG-R4'
$script:R4Store=Join-Path $script:R4Root 'R4-Trust'
$script:R4Exe=Join-Path $script:R4Root 'R4SupervisorHost.exe'
function Require-R4([bool]$Condition,[string]$Reason){if(!$Condition){throw "R4_PLAN_DENIED $Reason"}}
function Convert-R4UInt([string]$Value,[bool]$Nonzero){
    [uint64]$n=0
    Require-R4 ($Value -cmatch '^[0-9]+$' -and [uint64]::TryParse($Value,[ref]$n)) 'invalid number'
    Require-R4 (!$Nonzero -or $n -ne 0) 'zero identity'
    return $n.ToString([Globalization.CultureInfo]::InvariantCulture)
}
function New-R4Config([string]$World,[string]$Seed,[string]$Epoch,[string]$Side,[string]$HostSid,[string]$Sha256){
    $w=Convert-R4UInt $World $true;$s=Convert-R4UInt $Seed $false;$e=Convert-R4UInt $Epoch $true
    $z=Convert-R4UInt $Side $true
    Require-R4 ($z -in @('128','256')) 'invalid side'
    Require-R4 ($HostSid -cmatch '^S-[0-9]+(-[0-9]+)+$') 'invalid SID'
    $sid=[Security.Principal.SecurityIdentifier]::new($HostSid)
    Require-R4 ($sid.Value -notin @('S-1-5-18','S-1-5-32-544')) 'trusted principal cannot be host'
    Require-R4 ($Sha256 -cmatch '^[0-9a-fA-F]{64}$') 'invalid SHA256'
    [pscustomobject][ordered]@{world=$w;seed=$s;epoch=$e;side=$z;hostSid=$sid.Value;sha256=$Sha256.ToLowerInvariant()}
}
function Get-R4Images($Config){
    $tail="$($Config.world) $($Config.seed) $($Config.epoch) $($Config.side) $($Config.hostSid)"
    [pscustomobject][ordered]@{
        preflight=('"'+$script:R4Exe+'" service-preflight '+$tail)
        provision=('"'+$script:R4Exe+'" service-provision-fresh '+$tail)
        serve=('"'+$script:R4Exe+'" service-serve '+$tail)
    }
}
function New-R4Plan($Config,$Facts){
    Require-R4 (!$Facts.serviceExists) 'service already exists'
    Require-R4 (!$Facts.rootExists) 'fixed root already exists'
    Require-R4 (!$Facts.storeExists -and $Facts.storeFresh) 'store not fresh'
    Require-R4 (!$Facts.reparse -and $Facts.ancestorsSafe) 'unsafe path or ancestor'
    Require-R4 ($Facts.sha256 -ceq $Config.sha256) 'binary hash mismatch'
    [pscustomobject][ordered]@{
        schema='PWG-R4-SVC1-plan-v1';serviceName=$script:R4Name;root=$script:R4Root
        store=$script:R4Store;exe=$script:R4Exe;config=$Config;images=(Get-R4Images $Config)
        before=[pscustomobject][ordered]@{serviceAbsent=$true;rootAbsent=$true;storeAbsent=$true}
        created=$false;account='LocalSystem';startMode='Manual';serviceType='Own Process'
        plannedArtifacts=@($script:R4Root,$script:R4Store,$script:R4Exe,$script:R4Name)
    }
}
function Get-R4Item([string]$Path){
    try { Get-Item -LiteralPath $Path -Force -ErrorAction Stop }
    catch [System.Management.Automation.ItemNotFoundException]{return $null}
}
function Assert-R4NoReparse([string]$Path){
    Require-R4 ($Path -match '^[A-Za-z]:[\\/]' -and $Path.Substring(2) -notmatch ':') 'nonlocal path'
    $full=[IO.Path]::GetFullPath($Path)
    Require-R4 ($full -ieq $Path.Replace('/','\')) 'noncanonical path'
    Require-R4 (([IO.DriveInfo]::new([IO.Path]::GetPathRoot($full))).DriveType -eq [IO.DriveType]::Fixed) 'nonfixed drive'
    for($q=$full;$q;){
        $item=Get-R4Item $q
        if($item){Require-R4 (!(($item.Attributes -band [IO.FileAttributes]::ReparsePoint))) "reparse $q"}
        $parent=[IO.Path]::GetDirectoryName($q)
        if(!$parent -or $parent -eq $q){break};$q=$parent
    }
}
function Get-R4Acl([string]$Path,[bool]$Inside,[bool]$Root=$false){
    $acl=Get-Acl -LiteralPath $Path -ErrorAction Stop
    $raw=[Security.AccessControl.RawSecurityDescriptor]::new($acl.GetSecurityDescriptorBinaryForm(),0)
    $trusted=@('S-1-5-18','S-1-5-32-544')
    if(!$Inside){$trusted+= 'S-1-5-80-956008885-3418522649-1831038044-1853292631-2271478464'}
    Require-R4 ($raw.Owner.Value -in $trusted -and $null -ne $raw.DiscretionaryAcl) "unsafe owner or DACL $Path"
    if($Root){Require-R4 ([bool]($raw.ControlFlags -band [Security.AccessControl.ControlFlags]::DiscretionaryAclProtected)) "unprotected root DACL"}
    foreach($ace in $raw.DiscretionaryAcl){
        if($ace.AceType -eq [Security.AccessControl.AceType]::AccessDenied){continue}
        Require-R4 ($ace.AceType -eq [Security.AccessControl.AceType]::AccessAllowed) "unsupported ACE $Path"
        if($ace.SecurityIdentifier.Value -in $trusted){continue}
        Require-R4 (!$Inside) "untrusted allow ACE $Path"
        $inheritOnly=[bool]($ace.AceFlags -band [Security.AccessControl.AceFlags]::InheritOnly)
        Require-R4 ($inheritOnly -or !($ace.AccessMask -band 0x100D0040)) "untrusted ancestor write/delete ownership rights $Path"
    }
    return $raw.GetSddlForm([Security.AccessControl.AccessControlSections]::Owner -bor [Security.AccessControl.AccessControlSections]::Group -bor [Security.AccessControl.AccessControlSections]::Access)
}
function Get-R4Service {
    Get-CimInstance -ClassName Win32_Service -Filter "Name='PWG-R4-Test'" -ErrorAction Stop
}
function Get-R4PlanFacts([string]$Binary){
    Assert-R4NoReparse $Binary
    $f=Get-R4Item $Binary
    Require-R4 ($null -ne $f -and !$f.PSIsContainer) 'binary missing'
    Assert-R4NoReparse $script:R4Root
    $root=Get-R4Item $script:R4Root
    $svc=Get-R4Service
    # Do not inspect or change a pre-existing trust namespace.
    if($root -or $svc){
        return [pscustomobject]@{serviceExists=[bool]$svc;rootExists=[bool]$root;storeExists=$false;storeFresh=$false;reparse=$false;ancestorsSafe=$false;sha256=''}
    }
    $null=Get-R4Acl 'C:\' $false
    $null=Get-R4Acl 'C:\ProgramData' $false
    [pscustomobject]@{serviceExists=$false;rootExists=$false;storeExists=$false;storeFresh=$true;reparse=$false;ancestorsSafe=$true;sha256=(Get-FileHash -LiteralPath $Binary -Algorithm SHA256).Hash.ToLowerInvariant()}
}
function Assert-R4Plan($Plan){
    Require-R4 ($Plan.schema -ceq 'PWG-R4-SVC1-plan-v1' -and $Plan.serviceName -ceq $script:R4Name -and $Plan.root -ceq $script:R4Root -and $Plan.store -ceq $script:R4Store -and $Plan.exe -ceq $script:R4Exe) 'wrong plan identity'
    Require-R4 ($Plan.before.serviceAbsent -eq $true -and $Plan.before.rootAbsent -eq $true -and $Plan.before.storeAbsent -eq $true -and $Plan.created -eq $false) 'no absent-before proof'
    Require-R4 ($Plan.account -ceq 'LocalSystem' -and $Plan.startMode -ceq 'Manual' -and $Plan.serviceType -ceq 'Own Process') 'wrong service configuration'
    $c=$Plan.config
    $validated=New-R4Config $c.world $c.seed $c.epoch $c.side $c.hostSid $c.sha256
    $images=Get-R4Images $validated
    Require-R4 ($Plan.images.preflight -ceq $images.preflight -and $Plan.images.provision -ceq $images.provision -and $Plan.images.serve -ceq $images.serve) 'changed command line'
}
function Get-R4OwnedInventory($Plan){
    Assert-R4Plan $Plan
    $svc=Get-R4Service
    Require-R4 ($null -ne $svc) 'service absent'
    Require-R4 ($svc.State -eq 'Stopped' -and $svc.ProcessId -eq 0 -and $svc.StartMode -eq 'Manual' -and $svc.StartName -eq 'LocalSystem' -and $svc.ServiceType -eq 'Own Process') 'service running or configuration mismatch'
    Require-R4 ($svc.PathName -cin @($Plan.images.preflight,$Plan.images.provision,$Plan.images.serve)) 'service ImagePath mismatch'
    Assert-R4NoReparse $script:R4Root
    $null=Get-R4Acl 'C:\' $false
    $null=Get-R4Acl 'C:\ProgramData' $false
    $root=Get-R4Item $script:R4Root;$store=Get-R4Item $script:R4Store;$exe=Get-R4Item $script:R4Exe
    Require-R4 ($null -ne $root -and $root.PSIsContainer -and $null -ne $store -and $store.PSIsContainer -and $null -ne $exe -and !$exe.PSIsContainer) 'incomplete installation'
    $children=@(Get-ChildItem -LiteralPath $script:R4Root -Force)
    Require-R4 ($children.Count -eq 2 -and @($children.Name | Where-Object {$_ -cnotin @('R4-Trust','R4SupervisorHost.exe')}).Count -eq 0) 'unknown root artifact'
    $items=@($root,$store,$exe)
    Assert-R4NoReparse $script:R4Store
    foreach($f in @(Get-ChildItem -LiteralPath $script:R4Store -Force | Sort-Object Name)){
        Require-R4 (!$f.PSIsContainer -and ($f.Name -ceq '.writer.lock' -or $f.Name -cmatch '^(0|[1-9][0-9]{0,2})\.(pins|generation)(\.pending)?$')) 'unknown store artifact'
        $items+= $f
    }
    $artifacts=@(foreach($f in $items){
        Assert-R4NoReparse $f.FullName
        $acl=Get-R4Acl $f.FullName $true ($f.FullName -ieq $script:R4Root)
        $hash=if($f.PSIsContainer){''}else{(Get-FileHash -LiteralPath $f.FullName -Algorithm SHA256).Hash.ToLowerInvariant()}
        [pscustomobject][ordered]@{path=$f.FullName;directory=[bool]$f.PSIsContainer;sha256=$hash;sddl=$acl}
    })
    Require-R4 (($artifacts | Where-Object path -eq $script:R4Exe).sha256 -ceq $Plan.config.sha256) 'staged executable hash mismatch'
    [pscustomobject][ordered]@{
        schema='PWG-R4-SVC1-ownership-v1';serviceName=$script:R4Name
        imagePath=$svc.PathName;account=$svc.StartName;startMode=$svc.StartMode;serviceType=$svc.ServiceType
        artifacts=$artifacts
    }
}
function Assert-R4Ownership($Expected,$Observed){
    Require-R4 ($Expected.schema -ceq 'PWG-R4-SVC1-ownership-v1' -and $Expected.serviceName -ceq $script:R4Name) 'invalid ownership manifest'
    $a=ConvertTo-Json -InputObject $Expected -Depth 12 -Compress
    $b=ConvertTo-Json -InputObject $Observed -Depth 12 -Compress
    Require-R4 ($a -ceq $b) 'cleanup ownership/inventory mismatch'
}
if($MyInvocation.InvocationName -ne '.'){
    if($Action -eq 'Plan'){
        $config=New-R4Config $World $Seed $Epoch $Side $HostSid $Sha256
        $plan=New-R4Plan $config (Get-R4PlanFacts $Binary)
        $plan | ConvertTo-Json -Depth 12
    }else{
        Require-R4 ([bool]$PlanFile) 'plan file required'
        $plan=Get-Content -LiteralPath $PlanFile -Raw | ConvertFrom-Json
        $observed=Get-R4OwnedInventory $plan
        if($Action -eq 'CaptureStopped'){$observed | ConvertTo-Json -Depth 12}
        else{
            Require-R4 ([bool]$OwnershipFile) 'ownership file required'
            $expected=Get-Content -LiteralPath $OwnershipFile -Raw | ConvertFrom-Json
            Assert-R4Ownership $expected $observed
            'R4_ROLLBACK_INVENTORY_MATCH (read-only; no deletion authorized by script)'
        }
    }
}
