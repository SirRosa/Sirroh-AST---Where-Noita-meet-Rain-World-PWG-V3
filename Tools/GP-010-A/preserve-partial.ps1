$ErrorActionPreference='Stop'
$p='D:\0 Sirro\Unreal Projects\AST_V1_18'
$e=Join-Path $p 'Saved\ChatGPT\PWGv3\GP-010\20261129-GP010A-01\GP-010-A'
if(Get-Process -Name UnrealEditor,UnrealEditor-Cmd,UnrealBuildTool,ShaderCompileWorker -ErrorAction SilentlyContinue){throw 'UE busy'}
$c=Join-Path $p 'Plugins\AST_PWGv3\Content'
$dst=Join-Path $e 'failed-mapcreate-content'
if(Test-Path $dst){throw 'Checkpoint already exists'}
Get-ChildItem -LiteralPath $c -Recurse -File | ForEach-Object {[pscustomobject]@{path=$_.FullName.Substring($c.Length+1);size=$_.Length;sha256=(Get-FileHash -LiteralPath $_.FullName).Hash.ToLowerInvariant()}} | ConvertTo-Json -Depth 4 | Set-Content (Join-Path $e 'failed-mapcreate-manifest-private.json')
Move-Item -LiteralPath $c -Destination $dst
Write-Output 'Partial own Content moved intact to private checkpoint'
