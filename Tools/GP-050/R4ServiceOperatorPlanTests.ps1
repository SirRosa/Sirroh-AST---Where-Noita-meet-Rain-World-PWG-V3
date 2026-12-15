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
$guid='\\?\Volume{12345678-1234-1234-abcd-123456789abc}\'
$other='\\?\Volume{87654321-1234-1234-abcd-123456789abc}\'
$vcfg=New-R4Config '1' '0' '1' '128' $sid $hash 'R:' $guid '12345'
function VolumeFacts {
    $f=Facts
    $v=[pscustomobject][ordered]@{
        guid=$guid;serial='12345';driveTarget='\Device\HarddiskVolume12';guidTarget='\Device\HarddiskVolume12'
        soleMount='R:\';fs='NTFS';fixed=$true;persistentAcl=$true;bus='NVMe';physicalDisk=$true
        independent=$true;disk=7;rootAcl=$true;noReparse=$true;rootSddl='inert-protected'
    }
    $f | Add-Member -NotePropertyName volumeBinding -NotePropertyValue $v
    return $f
}
Pass {
    $p=New-R4Plan $vcfg (VolumeFacts);Assert-R4Plan $p
    Require-R4 ($p.root -ceq 'R:\PWG-R4' -and $p.store -ceq 'R:\PWG-R4\R4-Trust') 'fixed root'
    Require-R4 ($p.images.serve.EndsWith(" --test-volume R: $guid 12345")) 'pinned launch'
}
Pass {
    $p=New-R4Plan $cfg (Facts);Assert-R4Plan $p
    Require-R4 ($p.root -ceq 'C:\ProgramData\PWG-R4' -and $p.images.serve -notmatch 'test-volume') 'default changed'
}
Deny {New-R4VolumeConfig 'C:' $guid '12345'} 'invalid dedicated drive'
Deny {New-R4VolumeConfig 'D:' $guid '12345'} 'invalid dedicated drive'
Deny {New-R4VolumeConfig 'R:\' $guid '12345'} 'invalid dedicated drive'
Deny {New-R4VolumeConfig 'R:' ($guid+'child') '12345'} 'invalid volume GUID'
Deny {New-R4VolumeConfig 'R:' $guid '4294967296'} 'invalid volume serial'
Deny {New-R4VolumeConfig 'R:' $guid '012345'} 'invalid volume serial'
Deny {$f=VolumeFacts;$f.volumeBinding.guid=$other;New-R4Plan $vcfg $f} 'volume identity mismatch'
Deny {$f=VolumeFacts;$f.volumeBinding.serial='12346';New-R4Plan $vcfg $f} 'volume identity mismatch'
Deny {$f=VolumeFacts;$f.volumeBinding.driveTarget='\??\D:\folder';$f.volumeBinding.guidTarget=$f.volumeBinding.driveTarget;New-R4Plan $vcfg $f} 'volume alias'
Deny {$f=VolumeFacts;$f.volumeBinding.guidTarget='\Device\HarddiskVolume13';New-R4Plan $vcfg $f} 'volume alias'
Deny {$f=VolumeFacts;$f.volumeBinding.soleMount='S:\';New-R4Plan $vcfg $f} 'volume alias'
Deny {$f=VolumeFacts;$f.volumeBinding.fs='FAT32';New-R4Plan $vcfg $f} 'unsupported filesystem'
Deny {$f=VolumeFacts;$f.volumeBinding.persistentAcl=$false;New-R4Plan $vcfg $f} 'unsupported filesystem'
Deny {$f=VolumeFacts;$f.volumeBinding.fixed=$false;New-R4Plan $vcfg $f} 'unsupported filesystem'
Deny {$f=VolumeFacts;$f.volumeBinding.bus='File Backed Virtual';New-R4Plan $vcfg $f} 'untrusted backing storage'
Deny {$f=VolumeFacts;$f.volumeBinding.physicalDisk=$false;New-R4Plan $vcfg $f} 'untrusted backing storage'
Deny {$f=VolumeFacts;$f.volumeBinding.independent=$false;New-R4Plan $vcfg $f} 'untrusted backing storage'
Deny {$f=VolumeFacts;$f.volumeBinding.rootAcl=$false;New-R4Plan $vcfg $f} 'unsafe volume root'
Deny {$f=VolumeFacts;$f.volumeBinding.noReparse=$false;New-R4Plan $vcfg $f} 'unsafe volume root'
Deny {$f=VolumeFacts;$f.storeFresh=$false;New-R4Plan $vcfg $f} 'store not fresh'
Deny {$p=New-R4Plan $vcfg (VolumeFacts);$p.root='S:\PWG-R4';Assert-R4Plan $p} 'wrong plan identity'
Deny {$p=New-R4Plan $vcfg (VolumeFacts);$p.images.serve=$p.images.serve.Replace($guid,$other);Assert-R4Plan $p} 'changed command line'
Deny {$p=New-R4Plan $vcfg (VolumeFacts);$a=$p.volumeBinding;$b=(VolumeFacts).volumeBinding;$b.disk++;Assert-R4SameVolume $a $b} 'volume binding changed'
Deny {$p=New-R4Plan $vcfg (VolumeFacts);$a=$p.volumeBinding;$b=(VolumeFacts).volumeBinding;$b.rootSddl='changed';Assert-R4SameVolume $a $b} 'volume binding changed'
Pass {
    $p=New-R4Plan $vcfg (VolumeFacts);$roundtrip=$p | ConvertTo-Json -Depth 12 | ConvertFrom-Json
    Assert-R4Plan $roundtrip;Assert-R4SameVolume $p.volumeBinding $roundtrip.volumeBinding
}
Pass {
    $a=$owned | ConvertTo-Json -Depth 12 | ConvertFrom-Json
    $a | Add-Member -NotePropertyName volumeBinding -NotePropertyValue (VolumeFacts).volumeBinding
    $a | Add-Member -NotePropertyName configurationSecurity -NotePropertyValue 'inert-config'
    Assert-R4Ownership $a ($a | ConvertTo-Json -Depth 12 | ConvertFrom-Json)
}
Deny {
    $a=$owned | ConvertTo-Json -Depth 12 | ConvertFrom-Json
    $a | Add-Member -NotePropertyName volumeBinding -NotePropertyValue (VolumeFacts).volumeBinding
    $b=$a | ConvertTo-Json -Depth 12 | ConvertFrom-Json;$b.volumeBinding.serial='different'
    Assert-R4Ownership $a $b
} 'cleanup ownership'
Deny {
    $a=$owned | ConvertTo-Json -Depth 12 | ConvertFrom-Json
    $a | Add-Member -NotePropertyName configurationSecurity -NotePropertyValue 'original'
    $b=$a | ConvertTo-Json -Depth 12 | ConvertFrom-Json;$b.configurationSecurity='changed'
    Assert-R4Ownership $a $b
} 'cleanup ownership'
Pass { $p=New-R4Plan $vcfg (VolumeFacts);Require-R4 ($p.configFile -ceq 'R:\PWG-R4\R4VolumeConfig.txt' -and $p.configText -ceq (Get-R4VolumeConfigText $vcfg)) 'protected config plan' }
Deny {$p=New-R4Plan $vcfg (VolumeFacts);$p.configText+='bad';Assert-R4Plan $p} 'changed protected config'
Deny {$p=New-R4Plan $vcfg (VolumeFacts);$p.configFile='S:\bad.txt';Assert-R4Plan $p} 'changed protected config'
Deny {$p=New-R4Plan $vcfg (VolumeFacts);$p.plannedArtifacts+='bad';Assert-R4Plan $p} 'changed artifact plan'
Pass {Initialize-R4VolumeNative;Require-R4 ([bool]('R4VolumeReadOnlyNative' -as [type])) 'native probe compile'}
"R4_OPERATOR_PLAN_PASS checks=$checks inert_fixtures=1 mutations=0 actual_SCM=NOT_RUN"
