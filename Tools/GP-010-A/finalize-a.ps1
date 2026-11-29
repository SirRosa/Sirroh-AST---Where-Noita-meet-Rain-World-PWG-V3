$ErrorActionPreference='Stop'
$e='D:\0 Sirro\Unreal Projects\AST_V1_18\Saved\ChatGPT\PWGv3\GP-010\20261129-GP010A-01\GP-010-A'
$p=Split-Path (Split-Path (Split-Path (Split-Path (Split-Path (Split-Path $e)))))
$active=@(Get-Process -Name UnrealEditor,UnrealEditor-Cmd,UnrealBuildTool,ShaderCompileWorker,LiveCodingConsole -ErrorAction SilentlyContinue)
if($active.Count){throw 'UE slot occupied'}
$old=Get-Content (Join-Path $e 'before-build-private.json') -Raw | ConvertFrom-Json
$p='D:\0 Sirro\Unreal Projects\AST_V1_18'
$new=@(foreach($i in $old){$q=Get-Item -LiteralPath (Join-Path $p $i.path);[pscustomobject]@{path=$i.path;size=$q.Length;sha256=(Get-FileHash $q.FullName).Hash.ToLowerInvariant()}})
if(Compare-Object @($old | Sort-Object path) @($new | Sort-Object path) -Property path,size,sha256){throw 'Final drift'}
$m=Get-Content (Join-Path $e 'asset-manifest-private.json') -Raw | ConvertFrom-Json
foreach($i in $m){$q=Join-Path $p $i.path;$rest=Join-Path (Join-Path $e 'archive-restore-check') ($i.path -replace '^Plugins\\AST_PWGv3\\','');if((Get-FileHash $q).Hash -ne $i.sha256 -or (Get-FileHash $rest).Hash -ne $i.sha256){throw 'Asset drift'}}
$names=@('build.log','before-build-private.json','after-build-private.json','asset-manifest-private.json','source-manifest-private.json','git-source-verified.json','GP010A-20261129-final-content.zip','Play-runtime\UE.log','Play-runtime\render.png','Editor-runtime\UE.log','Play2-runtime\UE.log','Play2-runtime\window-render.png','Play2-runtime\window-render.png.jpg','Play2-runtime\before-private.json','Play2-runtime\after-private.json','Play2-runtime\process-private.json','Play2-commandlet\probe-result-private.json','Editor-commandlet\probe-result-private.json','MapCreate3-commandlet\fixture-created.json')
$index=@(foreach($n in $names){$q=Join-Path $e $n;if(Test-Path $q){$f=Get-Item $q;[pscustomobject]@{path=$n;size=$f.Length;sha256=(Get-FileHash $q).Hash.ToLowerInvariant()}}})
[pscustomobject]@{utc=[DateTime]::UtcNow.ToString('o');ue_processes=$active.Count;protected_baseline_verified=$new.Count;archive_restore_verified=$m.Count;files=$index}|ConvertTo-Json -Depth 6 | Set-Content -Encoding UTF8 (Join-Path $e 'final-evidence-index-private.json')
Write-Output "SLOT_FREE=$($active.Count -eq 0) PROTECTED=$($new.Count) RESTORE=$($m.Count)"
Get-FileHash (Join-Path $e 'Play2-runtime\window-render.png'),(Join-Path $e 'final-evidence-index-private.json') | Format-List
