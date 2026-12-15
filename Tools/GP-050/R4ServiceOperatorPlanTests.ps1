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
$pcfg=New-R4Config '1' '0' '1' '128' $sid $hash 'R:' $guid '12345' $true
function PartitionFacts {
    $f=VolumeFacts
    $v=$f.volumeBinding
    $v.disk=0
    $fields=[ordered]@{
        partition=[pscustomobject][ordered]@{disk=0;offset=630194176;length=536870912}
        c=[pscustomobject][ordered]@{disk=0;offset=1048576;length=209715200}
        d=[pscustomobject][ordered]@{disk=0;offset=210763776;length=419430400}
        diskGuid='12345678-1234-5678-abcd-010203040506';partitionGuid='87654321-4321-8765-abcd-060504030201'
        gptBasic=$true;layoutDisjoint=$true;rawProtected=$true;rawSecurity=@('inert');capacity=524288000
    }
    foreach($key in $fields.Keys){$v | Add-Member -NotePropertyName $key -NotePropertyValue $fields[$key]}
    return $f
}
Pass {
    $p=New-R4Plan $pcfg (PartitionFacts);Assert-R4Plan $p
    Require-R4 ($p.config.volume.mode -ceq 'partition' -and $p.images.serve.EndsWith(" --test-partition R: $guid 12345")) 'partition launch'
    Require-R4 ($p.configText -ceq ("R4-SVC1-test-partition-v2"+[char]10+"1 0 1 128 $sid --test-partition R: $guid 12345"+[char]10+"12345678-1234-5678-abcd-010203040506 87654321-4321-8765-abcd-060504030201 630194176 536870912"+[char]10)) 'partition sidecar'
}
Pass {
    $p=New-R4Plan $vcfg (VolumeFacts);Assert-R4Plan $p
    Require-R4 ($p.configText.StartsWith("R4-SVC1-test-volume-v1") -and $p.images.serve -match ' --test-volume ') 'separate disk mode changed'
}
Deny {New-R4VolumeConfig '' '' '' $true} 'partition selection required'
Deny {$f=PartitionFacts;$f.volumeBinding.partition=$f.volumeBinding.d;New-R4Plan $pcfg $f} 'partition overlap'
Deny {$f=PartitionFacts;$f.volumeBinding.partition=$f.volumeBinding.c;New-R4Plan $pcfg $f} 'partition overlap'
Deny {$f=PartitionFacts;$f.volumeBinding.partition.offset--;New-R4Plan $pcfg $f} 'partition overlap'
Deny {$f=PartitionFacts;$f.volumeBinding.c.offset=$f.volumeBinding.d.offset;New-R4Plan $pcfg $f} 'partition overlap'
Deny {$f=PartitionFacts;$f.volumeBinding.partition.length=0;New-R4Plan $pcfg $f} 'partition overlap'
Deny {$f=PartitionFacts;$f.volumeBinding.partition.offset=[long]::MaxValue;New-R4Plan $pcfg $f} 'partition overlap'
Deny {$f=PartitionFacts;$f.volumeBinding.partition.disk=9;$f.volumeBinding.disk=9;New-R4Plan $pcfg $f} 'wrong physical device'
Deny {$f=PartitionFacts;$f.volumeBinding.gptBasic=$false;New-R4Plan $pcfg $f} 'unverified native partition'
Deny {$f=PartitionFacts;$f.volumeBinding.layoutDisjoint=$false;New-R4Plan $pcfg $f} 'unverified native partition'
Deny {$f=PartitionFacts;$f.volumeBinding.rawProtected=$false;New-R4Plan $pcfg $f} 'unverified native partition'
Deny {$f=PartitionFacts;$f.volumeBinding.partitionGuid=[guid]::Empty.ToString('D');New-R4Plan $pcfg $f} 'partition identity unavailable'
Deny {$f=PartitionFacts;$f.volumeBinding.diskGuid='unknown';New-R4Plan $pcfg $f} 'partition identity unavailable'
Deny {$f=PartitionFacts;$f.volumeBinding.capacity=268435455;New-R4Plan $pcfg $f} 'insufficient filesystem capacity'
Deny {$f=PartitionFacts;$f.volumeBinding.capacity=536870913;New-R4Plan $pcfg $f} 'insufficient filesystem capacity'
Deny {$f=PartitionFacts;$f.volumeBinding.rootAcl=$false;New-R4Plan $pcfg $f} 'unsafe volume root'
Deny {$f=PartitionFacts;$f.volumeBinding.noReparse=$false;New-R4Plan $pcfg $f} 'unsafe volume root'
Deny {$f=PartitionFacts;$f.volumeBinding.bus='File Backed Virtual';New-R4Plan $pcfg $f} 'untrusted backing storage'
Deny {$p=New-R4Plan $pcfg (PartitionFacts);$p.volumeBinding.partitionGuid='11111111-2222-3333-4444-555555555555';Assert-R4Plan $p} 'changed protected config'
Deny {$p=New-R4Plan $pcfg (PartitionFacts);$p.volumeBinding.partition.offset+=1048576;Assert-R4Plan $p} 'changed protected config'
Deny {$p=New-R4Plan $pcfg (PartitionFacts);$p.images.serve=$p.images.serve.Replace('--test-partition','--test-volume');Assert-R4Plan $p} 'changed command line'
Deny {$p=New-R4Plan $pcfg (PartitionFacts);$v=(PartitionFacts).volumeBinding;$v.d.length-=1048576;Assert-R4SameVolume $p.volumeBinding $v} 'volume binding changed'
Pass {
    $p=New-R4Plan $pcfg (PartitionFacts);$r=$p | ConvertTo-Json -Depth 12 | ConvertFrom-Json
    Assert-R4Plan $r;Assert-R4SameVolume $p.volumeBinding $r.volumeBinding
}
Pass {
    $acl=[Security.AccessControl.RawSecurityDescriptor]::new('O:BAG:BAD:P(A;;GA;;;SY)(A;;GA;;;BA)(A;;GR;;;BU)')
    $null=Assert-R4RawStorageAcl $acl
}
Deny {
    $acl=[Security.AccessControl.RawSecurityDescriptor]::new('O:BAG:BAD:P(A;;GA;;;SY)(A;;GW;;;BU)')
    Assert-R4RawStorageAcl $acl
} 'untrusted raw storage writer'
Deny {
    $acl=[Security.AccessControl.RawSecurityDescriptor]::new('O:BUG:BAD:P(A;;GA;;;SY)')
    Assert-R4RawStorageAcl $acl
} 'unsafe raw storage owner'
Deny {
    $acl=[Security.AccessControl.RawSecurityDescriptor]::new('O:BAG:BAD:P(A;;0x2;;;BU)')
    Assert-R4RawStorageAcl $acl
} 'untrusted raw storage writer'
"R4_OPERATOR_PLAN_PASS checks=$checks inert_fixtures=1 mutations=0 actual_SCM=NOT_RUN"
