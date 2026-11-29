$ErrorActionPreference='Stop'
$p='D:\0 Sirro\Unreal Projects\AST_V1_18'
$e=Join-Path $p 'Saved\ChatGPT\PWGv3\GP-010\20261129-GP010A-01\GP-010-A'
$engine='D:\0 Sirro\UE 5.8.1\UE_5.8'
if(Get-Process -Name UnrealEditor,UnrealEditor-Cmd,UnrealBuildTool,ShaderCompileWorker,LiveCodingConsole -ErrorAction SilentlyContinue){throw 'UE slot occupied'}
function Snapshot-Protected($name) {
  $paths=@('Saved\SaveGames','Config','Saved\Autosaves','Saved\DebugMenu','Saved\Ludus','Saved\LudusCache','.Aura','Saved\SourceControl','Saved\Collections')
  $all=@(foreach($dir in $paths) {
    $q=Join-Path $p $dir
    if(Test-Path -LiteralPath $q){ Get-ChildItem -LiteralPath $q -Recurse -File -Force | ForEach-Object {
      [pscustomobject]@{path=$_.FullName.Substring($p.Length+1);size=$_.Length;sha256=(Get-FileHash -LiteralPath $_.FullName).Hash.ToLowerInvariant()}
    }}
  })
  $all+=Get-Item (Join-Path $p 'AST_V1_18.uproject') | ForEach-Object {[pscustomobject]@{path=$_.Name;size=$_.Length;sha256=(Get-FileHash -LiteralPath $_.FullName).Hash.ToLowerInvariant()}}
  $all | Sort-Object path | ConvertTo-Json -Depth 4 | Set-Content -Encoding UTF8 (Join-Path $e "$name-private.json")
  Write-Output "PROTECTED $name count=$($all.Count)"
}
Snapshot-Protected 'before-build'
Get-ChildItem -LiteralPath (Join-Path $p 'Plugins\AST_PWGv3') -File -Recurse | ForEach-Object {
  [pscustomobject]@{path=$_.FullName.Substring($p.Length+1);size=$_.Length;sha256=(Get-FileHash -LiteralPath $_.FullName).Hash.ToLowerInvariant()}
} | ConvertTo-Json -Depth 4 | Set-Content -Encoding UTF8 (Join-Path $e 'source-manifest-private.json')
& (Join-Path $engine 'Engine\Build\BatchFiles\Build.bat') AST_V1_18Editor Win64 Development "-Project=$p\AST_V1_18.uproject" -WaitMutex -NoHotReloadFromIDE "-Log=$e\build.log" 2>&1 | Tee-Object -FilePath (Join-Path $e 'build-stdout.log')
$code=$LASTEXITCODE
Write-Output "BUILD_EXIT=$code"
Snapshot-Protected 'after-build'
exit $code
