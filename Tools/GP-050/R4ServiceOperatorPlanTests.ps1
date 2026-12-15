$ErrorActionPreference='Stop'
. "$PSScriptRoot\R4ServiceOperatorPlan.ps1"
$checks=0
function Pass([scriptblock]$Block){& $Block;$script:checks++}
function Deny([scriptblock]$Block,[string]$Reason){
    $denied=$false
    try { $null=& $Block } catch { $denied=$_.Exception.Message -like "*$Reason*" }
    if(!$denied){throw "expected denial: $Reason"};$script:checks++
}
$hash='a'*64
$sid='S-1-5-21-1-2-3-1001'
$cfg=New-R4Config '1' '0' '1' '128' $sid $hash
function Facts {
    [pscustomobject]@{serviceExists=$false;rootExists=$false;storeExists=$false;storeFresh=$true;reparse=$false;ancestorsSafe=$true;sha256=$hash}
}
Pass { $p=New-R4Plan $cfg (Facts);Assert-R4Plan $p;Require-R4 (!$p.created) 'dry-run mutated' }
Deny {New-R4Config '0' '0' '1' '128' $sid $hash} 'zero identity'
Deny {New-R4Config '1' 'x' '1' '128' $sid $hash} 'invalid number'
Deny {New-R4Config '1' '0' '1' '64' $sid $hash} 'invalid side'
Deny {New-R4Config '1' '0' '1' '128' 'S-1-5-18' $hash} 'trusted principal'
Deny {New-R4Config '1' '0' '1' '128' $sid 'no'} 'invalid SHA256'
Deny {$f=Facts;$f.serviceExists=$true;New-R4Plan $cfg $f} 'service already exists'
Deny {$f=Facts;$f.rootExists=$true;New-R4Plan $cfg $f} 'fixed root already exists'
Deny {$f=Facts;$f.storeExists=$true;New-R4Plan $cfg $f} 'store not fresh'
Deny {$f=Facts;$f.storeFresh=$false;New-R4Plan $cfg $f} 'store not fresh'
Deny {$f=Facts;$f.reparse=$true;New-R4Plan $cfg $f} 'unsafe path'
Deny {$f=Facts;$f.ancestorsSafe=$false;New-R4Plan $cfg $f} 'unsafe path'
Deny {$f=Facts;$f.sha256='b'*64;New-R4Plan $cfg $f} 'binary hash mismatch'
Deny {$p=New-R4Plan $cfg (Facts);$p.images.serve+=' bad';Assert-R4Plan $p} 'changed command line'
$owned=[pscustomobject][ordered]@{schema='PWG-R4-SVC1-ownership-v1';serviceName='PWG-R4-Test';imagePath='pinned';account='LocalSystem';startMode='Manual';serviceType='Own Process';artifacts=@([pscustomobject][ordered]@{path='inert';directory=$false;sha256=$hash;sddl='owner'})}
Pass { Assert-R4Ownership $owned ($owned | ConvertTo-Json -Depth 12 | ConvertFrom-Json) }
Deny {$other=$owned | ConvertTo-Json -Depth 12 | ConvertFrom-Json;$other.artifacts[0].sddl='other';Assert-R4Ownership $owned $other} 'cleanup ownership'
Deny {$other=$owned | ConvertTo-Json -Depth 12 | ConvertFrom-Json;$other.artifacts[0].sha256='b'*64;Assert-R4Ownership $owned $other} 'cleanup ownership'
Deny {$other=$owned | ConvertTo-Json -Depth 12 | ConvertFrom-Json;$other.imagePath='other';Assert-R4Ownership $owned $other} 'cleanup ownership'
Deny {$other=$owned | ConvertTo-Json -Depth 12 | ConvertFrom-Json;$other.artifacts+= [pscustomobject]@{path='unowned'};Assert-R4Ownership $owned $other} 'cleanup ownership'
"R4_OPERATOR_PLAN_PASS checks=$checks inert_fixtures=1 mutations=0 actual_SCM=NOT_RUN"
