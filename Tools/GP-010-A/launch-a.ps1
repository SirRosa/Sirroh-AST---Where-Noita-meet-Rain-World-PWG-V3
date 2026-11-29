param([ValidateSet('Play','Play2','Editor','Negative')][string]$Role)
$ErrorActionPreference='Stop'
$p='D:\0 Sirro\Unreal Projects\AST_V1_18'
$e=Join-Path $p 'Saved\ChatGPT\PWGv3\GP-010\20261129-GP010A-01\GP-010-A'
$exe='D:\0 Sirro\UE 5.8.1\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe'
if(Get-Process -Name UnrealEditor,UnrealEditor-Cmd,UnrealBuildTool,ShaderCompileWorker,LiveCodingConsole -ErrorAction SilentlyContinue){throw 'UE slot occupied'}
$old=Get-Content (Join-Path $e 'before-build-private.json') -Raw | ConvertFrom-Json
function Get-Protected {
  $all=@(foreach($dir in @('Saved\SaveGames','Config','Saved\Autosaves','Saved\DebugMenu','Saved\Ludus','Saved\LudusCache','.Aura','Saved\SourceControl','Saved\Collections')){
    $q=Join-Path $p $dir
    if(Test-Path -LiteralPath $q){ Get-ChildItem -LiteralPath $q -Recurse -File -Force | ForEach-Object {
      [pscustomobject]@{path=$_.FullName.Substring($p.Length+1);size=$_.Length;sha256=(Get-FileHash -LiteralPath $_.FullName).Hash.ToLowerInvariant()}
    }}
  })
  $all+=Get-Item (Join-Path $p 'AST_V1_18.uproject') | ForEach-Object {[pscustomobject]@{path=$_.Name;size=$_.Length;sha256=(Get-FileHash -LiteralPath $_.FullName).Hash.ToLowerInvariant()}}
  return @($all | Sort-Object path)
}
function Assert-Protected($name) {
  $new=Get-Protected
  $new | ConvertTo-Json -Depth 4 | Set-Content -Encoding UTF8 (Join-Path $ev "$name-private.json")
  $diff=Compare-Object @($old | Sort-Object path) $new -Property path,size,sha256
  if($diff){$diff | ConvertTo-Json | Set-Content (Join-Path $ev "$name-diff.json"); throw 'Protected files changed'}
  Write-Output "PROTECTED_MATCH $name count=$($new.Count)"
}
function Assert-Saves {
  $new=@(Get-ChildItem -LiteralPath (Join-Path $p 'Saved\SaveGames') -File -Recurse | ForEach-Object {
      [pscustomobject]@{path=$_.FullName.Substring($p.Length+1);size=$_.Length;sha256=(Get-FileHash -LiteralPath $_.FullName).Hash.ToLowerInvariant()}
  })
  $diff=Compare-Object @($old | Where-Object path -like 'Saved\SaveGames\*') $new -Property path,size,sha256
  if($diff){throw 'Production save drift'}
  if(Get-ChildItem -LiteralPath (Join-Path $saved 'SaveGames') -File -Recurse -ErrorAction SilentlyContinue){throw 'Unexpected sandbox SaveGame'}
}
$root=Join-Path $e "isolated\$Role"
$saved=Join-Path $root 'Saved'
$probe=Get-Content (Join-Path $e "$Role-commandlet\probe-result-private.json") -Raw | ConvertFrom-Json
if($probe.root -ne $saved -or !$probe.save -or !$probe.load -or !$probe.payload -or !$probe.delete){throw 'Probe missing or invalid'}
$cur=Get-Item -LiteralPath $saved
while($cur){if($cur.Attributes -band [IO.FileAttributes]::ReparsePoint){throw "Reparse: $($cur.FullName)"};$cur=$cur.Parent}
$ev=Join-Path $e "$Role-runtime"
if(Test-Path -LiteralPath $ev){throw 'Runtime evidence exists'}
New-Item -ItemType Directory -Path $ev | Out-Null
Assert-Protected 'before'
Assert-Saves
$log=Join-Path $ev 'UE.log'
$args=@(
 ('"'+(Join-Path $p 'AST_V1_18.uproject')+'"'),
 '/AST_PWGv3/Maps/L_PWGv3_Sandbox',
 ('-UserDir="'+$root.Replace('\','/')+'"'),
 ('-PWGv3ExpectedSavedDir="'+$saved.Replace('\','/')+'"'),
 '-PWGv3Run=20261129-GP010A-01',
 "-PWGv3Role=$Role",
 '-PWGv3Sandbox','-DisablePlugins=LudusAI','-nosplash','-nosound','-NoLiveCoding','-unattended',
 '-d3d12','-windowed','-ResX=1280','-ResY=720','-ForceRes','-SCCProvider=None',
 ('-abslog="'+$log.Replace('\','/')+'"'),
 '-ini:Engine:[/Script/EngineSettings.GameMapsSettings]:GameInstanceClass=/Script/Engine.GameInstance',
 '-ini:EditorPerProjectUserSettings:[/Script/UnrealEd.EditorLoadingSavingSettings]:bAutoSaveEnable=False,[/Script/UnrealEd.EditorLoadingSavingSettings]:bMonitorContentDirectories=False'
)
if($Role -like 'Play*'){$args+= '-game'}else{
  $args+=@('-PWGv3AllowPIE','-EnablePlugins=PythonScriptPlugin,BlueprintAnalyzer',
    ('-ExecutePythonScript="'+(Join-Path $e 'editor_play.py').Replace('\','/')+'"'),
    '-ini:Engine:[/Script/EngineSettings.GameMapsSettings]:EditorStartupMap=/AST_PWGv3/Maps/L_PWGv3_Sandbox.L_PWGv3_Sandbox')
}
$proc=Start-Process -FilePath $exe -ArgumentList $args -PassThru
$handle=$proc.Handle
$procId=$proc.Id
[pscustomobject]@{pid=$procId;args=$args;role=$Role;root=$root;startedUtc=[DateTime]::UtcNow.ToString('o');actual=(Get-CimInstance Win32_Process -Filter "ProcessId=$procId").CommandLine} | ConvertTo-Json -Depth 4 | Set-Content (Join-Path $ev 'process-private.json')
Write-Output "UE_PID=$procId ROLE=$Role"
$ready=$false
$start=[DateTime]::UtcNow
$polls=0
try{
  while(([DateTime]::UtcNow-$start).TotalSeconds -lt 180){
    $proc.Refresh()
    if($proc.HasExited){throw "UE exited before ready: $($proc.ExitCode)"}
    Assert-Saves
    $polls++
    if(Test-Path $log){
      $l=Get-Content -LiteralPath $log -Tail 2000
      if($l -match 'PWGv3_GATE_DENIED|PWGv3_CAMERA_MISSING|Fatal error|Unhandled Exception'){throw 'Runtime gate/fatal'}
      if(($l -match 'PWGv3_GATE_OPEN') -and ($l -match 'PWGv3_DIAGNOSTIC_READY') -and ($l -match 'PWGv3_CAMERA_READY')){
        $ready=$true
        Write-Output "READY $Role PID=$procId"
        $l | Select-String 'PWGv3_GATE_OPEN|PWGv3_DIAGNOSTIC_READY|PWGv3_CAMERA_READY|Game class is' | ForEach-Object Line
        break
      }
    }
    Start-Sleep -Seconds 1
  }
  if(!$ready){throw 'Readiness timeout'}
  $deadline=[DateTime]::UtcNow.AddSeconds(60)
  while([DateTime]::UtcNow -lt $deadline){
    $proc.Refresh()
    if($proc.HasExited){throw "UE exited while ready: $($proc.ExitCode)"}
    Assert-Saves
    $polls++
    if(Test-Path (Join-Path $ev 'stop.flag')){break}
    Start-Sleep -Seconds 1
  }
} finally {
  $proc.Refresh()
  if(!$proc.HasExited){
    $null=$proc.CloseMainWindow()
    if(!$proc.WaitForExit(15000)){$proc.Kill();$proc.WaitForExit()}
  }
  $proc.Refresh()
  Write-Output "UE_EXIT=$($proc.ExitCode) SAVE_POLLS=$polls READY=$ready"
  Assert-Protected 'after'
  Assert-Saves
}
