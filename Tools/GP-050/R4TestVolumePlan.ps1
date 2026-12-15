# Read-only dedicated physical volume selection. Dot-sourced by operator plan.
function New-R4VolumeConfig([string]$Drive,[string]$Guid,[string]$Serial,[bool]$PartitionMode=$false){
    if(!$Drive -and !$Guid -and !$Serial){Require-R4 (!$PartitionMode) 'partition selection required';return $null}
    Require-R4 ($Drive -cmatch '^[A-Z]:$' -and $Drive -cnotin @('C:','D:')) 'invalid dedicated drive'
    Require-R4 ($Guid -cmatch '^\\\\\?\\Volume\{[0-9a-fA-F]{8}(-[0-9a-fA-F]{4}){3}-[0-9a-fA-F]{12}\}\\$' -and $Guid -notmatch '\{00000000-0000-0000-0000-000000000000\}') 'invalid volume GUID'
    [uint32]$n=0
    Require-R4 ($Serial -cmatch '^[0-9]+$' -and [uint32]::TryParse($Serial,[ref]$n) -and $n.ToString() -ceq $Serial) 'invalid volume serial'
    $v=[pscustomobject][ordered]@{drive=$Drive;guid=$Guid;serial=$Serial}
    if($PartitionMode){$v | Add-Member -NotePropertyName mode -NotePropertyValue 'partition'}
    return $v
}
function Get-R4VolumeConfig($Config){
    if($Config.PSObject.Properties['volume']){
        Require-R4 ($null -ne $Config.volume) 'missing volume config'
        return $Config.volume
    }
    return $null
}
function Test-R4PartitionMode($Volume){
    if(!$Volume -or !$Volume.PSObject.Properties['mode']){return $false}
    Require-R4 ($Volume.mode -ceq 'partition') 'invalid storage mode'
    return $true
}
function Get-R4VolumeFlag($Volume){
    if(Test-R4PartitionMode $Volume){return '--test-partition'}
    return '--test-volume'
}
function Get-R4VolumeConfigText($Config,$Binding){
    $v=Get-R4VolumeConfig $Config
    Require-R4 ($null -ne $v) 'missing volume config'
    $flag=Get-R4VolumeFlag $v
    $argsText="$($Config.world) $($Config.seed) $($Config.epoch) $($Config.side) $($Config.hostSid) $flag $($v.drive) $($v.guid) $($v.serial)"
    if(Test-R4PartitionMode $v){
        Assert-R4PartitionModel $Binding
        return "R4-SVC1-test-partition-v2`n$argsText`n$($Binding.diskGuid) $($Binding.partitionGuid) $($Binding.partition.offset) $($Binding.partition.length)`n"
    }
    return "R4-SVC1-test-volume-v1`n$argsText`n"
}
function Set-R4Paths($Config){
    $script:R4Root='C:\ProgramData\PWG-R4'
    $v=Get-R4VolumeConfig $Config
    if($v){
        $valid=New-R4VolumeConfig $v.drive $v.guid $v.serial (Test-R4PartitionMode $v)
        Require-R4 ($null -ne $valid) 'missing volume config'
        $script:R4Root=$valid.drive+'\PWG-R4'
    }
    $script:R4Store=$script:R4Root+'\R4-Trust'
    $script:R4Exe=$script:R4Root+'\R4SupervisorHost.exe'
}
function Test-R4Extent($e){
    if(!$e){return $false}
    return ([decimal]$e.offset -gt 0 -and [decimal]$e.length -gt 0 -and [decimal]$e.offset+[decimal]$e.length -le [decimal][long]::MaxValue)
}
function Test-R4Disjoint($a,$b){
    return ((Test-R4Extent $a) -and (Test-R4Extent $b) -and ($a.disk -ne $b.disk -or
        [decimal]$a.offset+[decimal]$a.length -le [decimal]$b.offset -or [decimal]$b.offset+[decimal]$b.length -le [decimal]$a.offset))
}
function Assert-R4PartitionModel($f){
    Require-R4 ($null -ne $f -and $f.gptBasic -eq $true -and $f.layoutDisjoint -eq $true -and $f.rawProtected -eq $true) 'unverified native partition or raw storage'
    Require-R4 ($f.diskGuid -cmatch '^[0-9a-f]{8}(-[0-9a-f]{4}){3}-[0-9a-f]{12}$' -and
        $f.partitionGuid -cmatch '^[0-9a-f]{8}(-[0-9a-f]{4}){3}-[0-9a-f]{12}$' -and
        [guid]$f.diskGuid -ne [guid]::Empty -and [guid]$f.partitionGuid -ne [guid]::Empty) 'partition identity unavailable'
    Require-R4 ($f.disk -eq $f.partition.disk -and ($f.disk -eq $f.c.disk -or $f.disk -eq $f.d.disk) -and
        (Test-R4Disjoint $f.partition $f.c) -and (Test-R4Disjoint $f.partition $f.d) -and (Test-R4Disjoint $f.c $f.d)) 'partition overlap or wrong physical device'
    Require-R4 ([decimal]$f.capacity -ge 268435456 -and [decimal]$f.capacity -le [decimal]$f.partition.length) 'insufficient filesystem capacity'
}
function Assert-R4VolumeModel($Selection,$Facts){
    Require-R4 ($null -ne $Selection -and $null -ne $Facts) 'volume metadata unavailable'
    Require-R4 ($Facts.guid -ieq $Selection.guid -and [string]$Facts.serial -ceq $Selection.serial) 'volume identity mismatch'
    Require-R4 ($Facts.driveTarget -match '^\\Device\\HarddiskVolume[0-9]+$' -and $Facts.driveTarget -ieq $Facts.guidTarget -and $Facts.soleMount -ieq ($Selection.drive+'\')) 'volume alias or remap'
    Require-R4 ($Facts.fs -ieq 'NTFS' -and $Facts.fixed -eq $true -and $Facts.persistentAcl -eq $true) 'unsupported filesystem'
    Require-R4 ($Facts.bus -in @('ATA','SATA','SAS','NVMe') -and $Facts.physicalDisk -eq $true -and $Facts.independent -eq $true) 'untrusted backing storage'
    Require-R4 ($Facts.rootAcl -eq $true -and $Facts.noReparse -eq $true) 'unsafe volume root'
    if(Test-R4PartitionMode $Selection){Assert-R4PartitionModel $Facts}
}
function Assert-R4SameVolume($Expected,$Observed){
    $a=ConvertTo-Json -InputObject $Expected -Depth 8 -Compress
    $b=ConvertTo-Json -InputObject $Observed -Depth 8 -Compress
    Require-R4 ($a -ceq $b) 'volume binding changed'
}
function Initialize-R4VolumeNative {
    if('R4VolumeReadOnlyNative' -as [type]){return}
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
using System.Text;
using Microsoft.Win32.SafeHandles;
public static class R4VolumeReadOnlyNative {
    [DllImport("kernel32.dll",CharSet=CharSet.Unicode,SetLastError=true)]
    static extern bool GetVolumeNameForVolumeMountPointW(string root,StringBuilder value,uint size);
    [DllImport("kernel32.dll",CharSet=CharSet.Unicode,SetLastError=true)]
    static extern uint QueryDosDeviceW(string name,[Out] char[] target,uint size);
    [DllImport("kernel32.dll",CharSet=CharSet.Unicode,SetLastError=true)]
    static extern bool GetVolumePathNamesForVolumeNameW(string name,[Out] char[] paths,uint size,out uint required);
    [DllImport("kernel32.dll",CharSet=CharSet.Unicode,SetLastError=true)]
    static extern bool GetVolumeInformationW(string root,IntPtr label,uint labelSize,out uint serial,out uint maxComponent,out uint flags,StringBuilder fs,uint size);
    [DllImport("kernel32.dll",CharSet=CharSet.Unicode)]
    static extern uint GetDriveTypeW(string root);
    [DllImport("kernel32.dll",CharSet=CharSet.Unicode,SetLastError=true)]
    static extern SafeFileHandle CreateFileW(string path,uint access,uint share,IntPtr sec,uint creation,uint flags,IntPtr template);
    [DllImport("kernel32.dll",CharSet=CharSet.Unicode,SetLastError=true)]
    static extern uint GetFinalPathNameByHandleW(SafeFileHandle h,StringBuilder path,uint size,uint flags);
    [StructLayout(LayoutKind.Sequential)]
    struct Info { public uint attr,creationLow,creationHigh,accessLow,accessHigh,writeLow,writeHigh,serial,sizeHigh,sizeLow,links,indexHigh,indexLow; }
    [DllImport("kernel32.dll",SetLastError=true)]
    static extern bool GetFileInformationByHandle(SafeFileHandle h,out Info info);
    [DllImport("kernel32.dll",SetLastError=true)]
    static extern bool DeviceIoControl(SafeFileHandle h,uint code,IntPtr input,uint inputSize,[Out] byte[] output,uint outputSize,out uint returned,IntPtr overlapped);
    [DllImport("kernel32.dll",CharSet=CharSet.Unicode,SetLastError=true)]
    static extern bool GetDiskFreeSpaceExW(string root,out ulong available,out ulong total,out ulong free);
    [DllImport("advapi32.dll")]
    static extern uint GetSecurityInfo(SafeFileHandle h,uint type,uint info,IntPtr owner,IntPtr group,IntPtr dacl,IntPtr sacl,out IntPtr sd);
    [DllImport("advapi32.dll")]
    static extern uint GetSecurityDescriptorLength(IntPtr sd);
    [DllImport("kernel32.dll")]
    static extern IntPtr LocalFree(IntPtr p);
    public static long[] Extent(string guid){
        if(IntPtr.Size!=8)throw new InvalidOperationException("R4 requires x64 layout");
        using(var h=CreateFileW(guid.TrimEnd('\\'),0,7,IntPtr.Zero,3,0,IntPtr.Zero)){
            byte[] b=new byte[32];uint n;
            if(h.IsInvalid||!DeviceIoControl(h,0x00560000,IntPtr.Zero,0,b,(uint)b.Length,out n,IntPtr.Zero)||n<32||BitConverter.ToUInt32(b,0)!=1)throw Fail();
            return new long[]{BitConverter.ToUInt32(b,8),BitConverter.ToInt64(b,16),BitConverter.ToInt64(b,24)};
        }
    }
    public static ulong Capacity(string guid){
        ulong available,total,free;if(!GetDiskFreeSpaceExW(guid,out available,out total,out free))throw Fail();
        if(available<16777216||available>total)throw new InvalidOperationException("R4 insufficient free reserve");
        return total;
    }
    public static byte[] RawSecurity(string path){
        using(var h=CreateFileW(path,0x20000,3,IntPtr.Zero,3,0,IntPtr.Zero)){
            IntPtr sd=IntPtr.Zero;
            if(h.IsInvalid)throw Fail();
            uint err=GetSecurityInfo(h,1,5,IntPtr.Zero,IntPtr.Zero,IntPtr.Zero,IntPtr.Zero,out sd);
            try{
                if(err!=0||sd==IntPtr.Zero)throw new InvalidOperationException("R4 raw device security unavailable: "+err);
                uint n=GetSecurityDescriptorLength(sd);if(n==0||n>65536)throw Fail();
                var result=new byte[(int)n];Marshal.Copy(sd,result,0,result.Length);return result;
            }finally{if(sd!=IntPtr.Zero)LocalFree(sd);}
        }
    }
    static Exception Fail(){return new InvalidOperationException("R4 native metadata unavailable: "+Marshal.GetLastWin32Error());}
    public static string GuidAt(string root){var b=new StringBuilder(128);if(!GetVolumeNameForVolumeMountPointW(root,b,128))throw Fail();return b.ToString();}
    public static string Target(string name){var b=new char[4096];uint n=QueryDosDeviceW(name,b,(uint)b.Length);
        int i=Array.IndexOf(b,'\0');if(n==0||i<=0||i+1>=n||b[i+1]!='\0')throw Fail();return new string(b,0,i);}
    public static string SoleMount(string name){var b=new char[512];uint n;
        if(!GetVolumePathNamesForVolumeNameW(name,b,(uint)b.Length,out n))throw Fail();
        int i=Array.IndexOf(b,'\0');if(i<=0||i+2!=n)throw Fail();return new string(b,0,i);}
    public static string[] Fs(string root){var b=new StringBuilder(64);uint s,m,f;
        if(!GetVolumeInformationW(root,IntPtr.Zero,0,out s,out m,out f,b,64))throw Fail();
        return new[]{b.ToString(),s.ToString(),(GetDriveTypeW(root)==3).ToString(),((f&8)!=0).ToString()};}
    public static bool Exact(string path,string expected){
        using(var h=CreateFileW(path,0x80,7,IntPtr.Zero,3,0x02200000,IntPtr.Zero)){
            Info i;if(h.IsInvalid||!GetFileInformationByHandle(h,out i)||(i.attr&0x400)!=0||((i.attr&0x10)==0&&i.links!=1))return false;
            var b=new StringBuilder(32768);uint n=GetFinalPathNameByHandleW(h,b,(uint)b.Capacity,1);
            return n>0&&n<b.Capacity&&String.Equals(b.ToString(),expected,StringComparison.OrdinalIgnoreCase);
        }
    }
}
'@
}
function Assert-R4VolumePath($Selection,[string]$Path){
    Initialize-R4VolumeNative
    Assert-R4NoReparse $Path
    $root=$Selection.drive+'\'
    Require-R4 ($Path.StartsWith($root,[StringComparison]::OrdinalIgnoreCase)) 'outside selected volume'
    $expected=$Selection.guid+$Path.Substring($root.Length)
    Require-R4 ([R4VolumeReadOnlyNative]::Exact($Path,$expected)) "unexpected volume path or hardlink $Path"
}
function Get-R4Extent($Partition,[string]$Guid){
    $e=[R4VolumeReadOnlyNative]::Extent($Guid)
    Require-R4 ($e[0] -eq $Partition.DiskNumber -and $e[1] -eq $Partition.Offset -and $e[2] -eq $Partition.Size) 'native partition extent mismatch'
    return [pscustomobject][ordered]@{disk=[uint32]$e[0];offset=[uint64]$e[1];length=[uint64]$e[2]}
}
function Assert-R4RawStorageAcl($raw){
    $trusted=@('S-1-5-18','S-1-5-32-544','S-1-5-80-956008885-3418522649-1831038044-1853292631-2271478464')
    Require-R4 ($raw.Owner.Value -in $trusted -and $null -ne $raw.DiscretionaryAcl) 'unsafe raw storage owner/DACL'
    foreach($a in $raw.DiscretionaryAcl){
        if($a.AceType -eq [Security.AccessControl.AceType]::AccessDenied){continue}
        Require-R4 ($a.AceType -eq [Security.AccessControl.AceType]::AccessAllowed) 'unsupported raw storage ACE'
        if($a.SecurityIdentifier.Value -notin $trusted -and !($a.AceFlags -band 8)){
            Require-R4 (!($a.AccessMask -band 0x500D0156)) 'untrusted raw storage writer'
        }
    }
    return $raw.GetSddlForm([Security.AccessControl.AccessControlSections]::Owner -bor [Security.AccessControl.AccessControlSections]::Access)
}
function Get-R4RawStorageSecurity([string]$Path){
    $raw=[Security.AccessControl.RawSecurityDescriptor]::new([R4VolumeReadOnlyNative]::RawSecurity($Path),0)
    return Assert-R4RawStorageAcl $raw
}
function Get-R4VolumeFacts($Selection){
    Initialize-R4VolumeNative
    $root=$Selection.drive+'\'
    Assert-R4VolumePath $Selection $root
    $guid=[R4VolumeReadOnlyNative]::GuidAt($root)
    $driveTarget=[R4VolumeReadOnlyNative]::Target($Selection.drive)
    $guidTarget=[R4VolumeReadOnlyNative]::Target($Selection.guid.Substring(4,$Selection.guid.Length-5))
    $mount=[R4VolumeReadOnlyNative]::SoleMount($Selection.guid)
    $fs=[R4VolumeReadOnlyNative]::Fs($root)
    # Storage provider cross-check, in addition to mount manager identity.
    $part=@(Get-Partition -DriveLetter $Selection.drive[0] -ErrorAction Stop)
    $c=@(Get-Partition -DriveLetter C -ErrorAction Stop)
    $d=@(Get-Partition -DriveLetter D -ErrorAction Stop)
    Require-R4 ($part.Count -eq 1 -and $c.Count -eq 1 -and $d.Count -eq 1) 'unverifiable partition backing'
    $disk=@(Get-Disk -Number $part[0].DiskNumber -ErrorAction Stop)
    Require-R4 ($disk.Count -eq 1) 'unverifiable disk backing'
    $disk=$disk[0]
    $partitionMode=Test-R4PartitionMode $Selection
    $sddl=Get-R4Acl $root $true $true
    $facts=[pscustomobject][ordered]@{
        guid=$guid;serial=$fs[1];driveTarget=$driveTarget;guidTarget=$guidTarget;soleMount=$mount;fs=$fs[0]
        fixed=($fs[2] -eq 'True');persistentAcl=($fs[3] -eq 'True');bus=[string]$disk.BusType
        physicalDisk=(!$disk.IsOffline -and !$disk.IsReadOnly -and ($partitionMode -or (!$disk.IsBoot -and !$disk.IsSystem)))
        independent=($disk.Number -ne $c[0].DiskNumber -and $disk.Number -ne $d[0].DiskNumber)
        disk=[uint32]$disk.Number;rootAcl=$true;noReparse=$true;rootSddl=$sddl
    }
    if($partitionMode){
        $p=$part[0]
        Require-R4 ($disk.PartitionStyle -eq 'GPT' -and !$p.IsBoot -and !$p.IsSystem -and !$p.IsReadOnly -and
            [guid]$p.GptType -eq [guid]'ebd0a0a2-b9e5-4433-87c0-68b6b72699c7') 'not ordinary GPT data partition'
        $cg=[R4VolumeReadOnlyNative]::GuidAt('C:\')
        $dg=[R4VolumeReadOnlyNative]::GuidAt('D:\')
        Require-R4 ($guid -ine $cg -and $guid -ine $dg) 'C/D alias'
        $pe=Get-R4Extent $p $guid;$ce=Get-R4Extent $c[0] $cg;$de=Get-R4Extent $d[0] $dg
        $layout=@(Get-Partition -DiskNumber $disk.Number -ErrorAction Stop)
        $matches=0
        foreach($other in $layout){
            $oe=[pscustomobject]@{disk=$other.DiskNumber;offset=$other.Offset;length=$other.Size}
            Require-R4 (Test-R4Extent $oe) 'invalid partition extent'
            if($other.PartitionNumber -eq $p.PartitionNumber -and $other.Guid -eq $p.Guid -and $other.Offset -eq $p.Offset -and $other.Size -eq $p.Size){$matches++;continue}
            Require-R4 ((Test-R4Disjoint $pe $oe) -and $other.Guid -ne $p.Guid) 'partition overlap or duplicate identity'
        }
        Require-R4 ($matches -eq 1) 'partition absent from disk layout'
        $raw=@(Get-R4RawStorageSecurity ('\\.\PhysicalDrive'+$disk.Number);Get-R4RawStorageSecurity ($guid.TrimEnd('\')))
        if($ce.disk -eq $pe.disk){$raw+=Get-R4RawStorageSecurity ($cg.TrimEnd('\'))}
        if($de.disk -eq $pe.disk){$raw+=Get-R4RawStorageSecurity ($dg.TrimEnd('\'))}
        $facts.independent=(Test-R4Disjoint $pe $ce) -and (Test-R4Disjoint $pe $de)
        $fields=[ordered]@{partition=$pe;c=$ce;d=$de;diskGuid=([guid]$disk.Guid).ToString('D');partitionGuid=([guid]$p.Guid).ToString('D');
            gptBasic=$true;layoutDisjoint=$true;rawProtected=$true;rawSecurity=$raw;capacity=[R4VolumeReadOnlyNative]::Capacity($guid)}
        foreach($key in $fields.Keys){$facts | Add-Member -NotePropertyName $key -NotePropertyValue $fields[$key]}
    }
    Assert-R4VolumeModel $Selection $facts
    return $facts
}
function Get-R4DedicatedConfigSecurity($Service){
    # Both SCM and registry ACLs are inspected, not edited.
    $trusted=@('S-1-5-18','S-1-5-32-544','S-1-5-80-956008885-3418522649-1831038044-1853292631-2271478464')
    $sd=Invoke-CimMethod -InputObject $Service -MethodName GetSecurityDescriptor -ErrorAction Stop
    Require-R4 ($sd.ReturnValue -eq 0 -and $sd.Descriptor.Owner.SIDString -in $trusted -and $null -ne $sd.Descriptor.DACL) 'unsafe SCM configuration owner/DACL'
    $aces=@(foreach($a in $sd.Descriptor.DACL){
        Require-R4 ($a.AceType -in @(0,1) -and $a.Trustee.SIDString) 'unsupported SCM ACE'
        if($a.AceType -eq 0 -and $a.Trustee.SIDString -notin $trusted -and !($a.AceFlags -band 8)){
            Require-R4 (!($a.AccessMask -band 0x500D0002)) 'untrusted SCM config writer'
        }
        [pscustomobject][ordered]@{sid=$a.Trustee.SIDString;type=$a.AceType;flags=$a.AceFlags;mask=$a.AccessMask}
    })
    $keys=@(foreach($k in @('SYSTEM','SYSTEM\CurrentControlSet','SYSTEM\CurrentControlSet\Services','SYSTEM\CurrentControlSet\Services\PWG-R4-Test')){
        $acl=Get-Acl -LiteralPath ('Registry::HKEY_LOCAL_MACHINE\'+$k)
        $raw=[Security.AccessControl.RawSecurityDescriptor]::new($acl.GetSecurityDescriptorBinaryForm(),0)
        Require-R4 ($raw.Owner.Value -in $trusted -and $null -ne $raw.DiscretionaryAcl) 'unsafe registry configuration owner/DACL'
        foreach($a in $raw.DiscretionaryAcl){
            if($a.AceType -eq [Security.AccessControl.AceType]::AccessDenied){continue}
            Require-R4 ($a.AceType -eq [Security.AccessControl.AceType]::AccessAllowed) 'unsupported registry ACE'
            if($a.SecurityIdentifier.Value -notin $trusted -and !($a.AceFlags -band 8)){
                Require-R4 (!($a.AccessMask -band 0x500D0026)) 'untrusted registry config writer'
            }
        }
        [pscustomobject][ordered]@{key=$k;sddl=$raw.GetSddlForm([Security.AccessControl.AccessControlSections]::All)}
    })
    [pscustomobject][ordered]@{owner=$sd.Descriptor.Owner.SIDString;aces=$aces;registry=$keys}
}
