$ErrorActionPreference='Stop'
$manifest=@(
[pscustomobject]@{repo='Plugins/AST_PWGv3/AST_PWGv3.uplugin';local='D:\0 Sirro\Unreal Projects\AST_V1_18\Plugins\AST_PWGv3\AST_PWGv3.uplugin';expected='8927ec6a1a41ee1ac0d7cb55af292f1a7b176e3a'},
[pscustomobject]@{repo='Plugins/AST_PWGv3/Source/AST_PWGv3/AST_PWGv3.Build.cs';local='D:\0 Sirro\Unreal Projects\AST_V1_18\Plugins\AST_PWGv3\Source\AST_PWGv3\AST_PWGv3.Build.cs';expected='b65759fec819bcc3f4b84827cd0ddf0948de93c4'},
[pscustomobject]@{repo='Plugins/AST_PWGv3/Source/AST_PWGv3/Private/AST_PWGv3.cpp';local='D:\0 Sirro\Unreal Projects\AST_V1_18\Plugins\AST_PWGv3\Source\AST_PWGv3\Private\AST_PWGv3.cpp';expected='afcc52efeacecbf5321fd48cef6a2609cd4c12b3'},
[pscustomobject]@{repo='Plugins/AST_PWGv3/Source/AST_PWGv3/Private/PWGv3SandboxGameMode.cpp';local='D:\0 Sirro\Unreal Projects\AST_V1_18\Plugins\AST_PWGv3\Source\AST_PWGv3\Private\PWGv3SandboxGameMode.cpp';expected='22f9832422c807b1c6776231cddd3a7c5d2c3ef3'},
[pscustomobject]@{repo='Plugins/AST_PWGv3/Source/AST_PWGv3/Public/PWGv3SandboxGameMode.h';local='D:\0 Sirro\Unreal Projects\AST_V1_18\Plugins\AST_PWGv3\Source\AST_PWGv3\Public\PWGv3SandboxGameMode.h';expected='eb7b757c792f6dc07aad32894fff97e8aa3b278c'},
[pscustomobject]@{repo='Tools/GP-010-A/create_fixture.py';local='D:\0 Sirro\Unreal Projects\AST_V1_18\Saved\ChatGPT\PWGv3\GP-010\20261129-GP010A-01\GP-010-A\create_fixture.py';expected='631b9542853279cd14db527cf683312ae9170195'}
)
foreach($m in $manifest){
  $bytes=[IO.File]::ReadAllBytes($m.local)
  $prefix=[Text.Encoding]::ASCII.GetBytes("blob $($bytes.Length)`0")
  $blob=New-Object byte[] ($prefix.Length+$bytes.Length)
  [Array]::Copy($prefix,0,$blob,0,$prefix.Length)
  [Array]::Copy($bytes,0,$blob,$prefix.Length,$bytes.Length)
  $sha1=([BitConverter]::ToString([Security.Cryptography.SHA1]::Create().ComputeHash($blob))).Replace('-','').ToLowerInvariant()
  if($sha1 -ne $m.expected){throw "Mismatch $($m.repo)"}
  [pscustomobject]@{path=$m.repo;git_blob=$sha1;sha256=(Get-FileHash -LiteralPath $m.local).Hash.ToLowerInvariant();size=$bytes.Length}
} 
