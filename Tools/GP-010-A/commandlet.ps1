param([ValidateSet('MapCreate','MapCreate2','MapCreate3','Play','Play2','Editor','Negative')][string]$Role)
$ErrorActionPreference='Stop'
$p='D:\0 Sirro\Unreal Projects\AST_V1_18'
$e=Join-Path $p 'Saved\ChatGPT\PWGv3\GP-010\20261129-GP010A-01\GP-010-A'
$exe='D:\0 Sirro\UE 5.8.1\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
if(Get-Process -Name UnrealEditor,UnrealEditor-Cmd,UnrealBuildTool,ShaderCompileWorker,LiveCodingConsole -ErrorAction SilentlyContinue){throw 'UE slot occupied'}
function Assert-Protected {
  $old=Get-Content (Join-Path $e 'before-build-private.json') -Raw | ConvertFrom-Json
  $new=@(foreach($dir in @('Saved\SaveGames','Config','Saved\Autosaves','Saved\DebugMenu','Saved\Ludus','Saved\LudusCache','.Aura','Saved\SourceControl','Saved\Collections')){
    $q=Join-Path $p $dir
    if(Test-Path -LiteralPath $q){ Get-ChildItem -LiteralPath $q -Recurse -File -Force | ForEach-Object {
      [pscustomobject]@{path=$_.FullName.Substring($p.Length+1);size=$_.Length;sha256=(Get-FileHash -LiteralPath $_.FullName).Hash.ToLowerInvariant()}
    }}
  })
  $new+=Get-Item (Join-Path $p 'AST_V1_18.uproject') | ForEach-Object {[pscustomobject]@{path=$_.Name;size=$_.Length;sha256=(Get-FileHash -LiteralPath $_.FullName).Hash.ToLowerInvariant()}}
  $diff=Compare-Object @($old | Sort-Object path) @($new | Sort-Object path) -Property path,size,sha256
  $new | Sort-Object path | ConvertTo-Json -Depth 4 | Set-Content -Encoding UTF8 (Join-Path $e "$Role-protected-last.json")
  if($diff){$diff | ConvertTo-Json | Set-Content (Join-Path $e "$Role-protected-diff.json"); throw 'Protected files changed'}
  Write-Output "PROTECTED_MATCH count=$($new.Count)"
}
Assert-Protected
$root=Join-Path $e "isolated\$Role"
if(Test-Path -LiteralPath $root){throw "Root already exists: $root"}
$dir=New-Item -ItemType Directory -Path $root -Force
$cur=$dir
while($cur){if($cur.Attributes -band [IO.FileAttributes]::ReparsePoint){throw "Reparse: $($cur.FullName)"};$cur=$cur.Parent}
$saved=Join-Path $root 'Saved'
$ev=New-Item -ItemType Directory -Path (Join-Path $e "$Role-commandlet") -Force
$env:PWGV3_EXPECTED_SAVED=$saved
$env:PWGV3_EVIDENCE=$ev.FullName
$script=if($Role -like 'MapCreate*'){Join-Path $e 'create_fixture.py'}else{Join-Path $e 'probe_a.py'}
$args=@(
  ('"'+(Join-Path $p 'AST_V1_18.uproject')+'"'),
  '-run=PythonScript',
  ('-Script="'+$script.Replace('\','/')+'"'),
  ('-UserDir="'+$root.Replace('\','/')+'"'),
  '-DisablePlugins=LudusAI',
  '-EnablePlugins=PythonScriptPlugin,BlueprintAnalyzer',
  '-unattended','-nullrhi','-nosound','-nosplash','-SCCProvider=None','-stdout','-FullStdOutLogOutput',
  ('-abslog="'+(Join-Path $ev.FullName 'UE.log').Replace('\','/')+'"'),
  '-ini:EditorPerProjectUserSettings:[/Script/UnrealEd.EditorLoadingSavingSettings]:bAutoSaveEnable=False,[/Script/UnrealEd.EditorLoadingSavingSettings]:bMonitorContentDirectories=False'
)
$proc=Start-Process -FilePath $exe -ArgumentList $args -PassThru -RedirectStandardOutput (Join-Path $ev.FullName 'stdout.log') -RedirectStandardError (Join-Path $ev.FullName 'stderr.log')
[pscustomobject]@{pid=$proc.Id;args=$args;role=$Role;root=$root;startedUtc=[DateTime]::UtcNow.ToString('o')} | ConvertTo-Json -Depth 4 | Set-Content (Join-Path $ev.FullName 'process-private.json')
Write-Output "UE_PID=$($proc.Id) ROLE=$Role"
$handle=$proc.Handle
$proc.WaitForExit()
$proc.Refresh()
$code=$proc.ExitCode
Write-Output "UE_EXIT=$code"
Assert-Protected
if($Role -notlike 'MapCreate*'){
  $result=Get-Content (Join-Path $ev.FullName 'probe-result-private.json') -Raw | ConvertFrom-Json
  $hash=(Get-FileHash (Join-Path $ev.FullName 'probe-synthetic.sav')).Hash.ToLowerInvariant()
  if($hash -ne $result.sha256 -or (Test-Path -LiteralPath $result.physical_file) -or $result.root -ne $saved -or !$result.payload){throw 'Probe external verification failed'}
  Write-Output "PROBE_EXTERNAL_MATCH hash=$hash"
}else{
  if(!(Test-Path (Join-Path $ev.FullName 'fixture-created.json'))){throw 'Map create evidence missing'}
  Get-Content (Join-Path $ev.FullName 'fixture-created.json')
}
exit $code
