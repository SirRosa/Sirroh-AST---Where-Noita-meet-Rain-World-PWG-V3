# Read-only dedicated physical volume selection. Dot-sourced by operator plan.
function New-R4VolumeConfig([string]$Drive,[string]$Guid,[string]$Serial){
    if(!$Drive -and !$Guid -and !$Serial){return $null}
    Require-R4 ($Drive -cmatch '^[A-Z]:$' -and $Drive -cnotin @('C:','D:')) 'invalid dedicated drive'
    Require-R4 ($Guid -cmatch '^\\\\\?\\Volume\{[0-9a-fA-F]{8}(-[0-9a-fA-F]{4}){3}-[0-9a-fA-F]{12}\}\\$' -and $Guid -notmatch '\{00000000-0000-0000-0000-000000000000\}') 'invalid volume GUID'
    [uint32]$n=0
    Require-R4 ($Serial -cmatch '^[0-9]+$' -and [uint32]::TryParse($Serial,[ref]$n) -and $n.ToString() -ceq $Serial) 'invalid volume serial'
    [pscustomobject][ordered]@{drive=$Drive;guid=$Guid;serial=$Serial}
}
function Get-R4VolumeConfig($Config){
    if($Config.PSObject.Properties['volume']){
        Require-R4 ($null -ne $Config.volume) 'missing volume config'
        return $Config.volume
    }
    return $null
}
function Get-R4VolumeConfigText($Config){
    $v=Get-R4VolumeConfig $Config
    Require-R4 ($null -ne $v) 'missing volume config'
    return "R4-SVC1-test-volume-v1`n$($Config.world) $($Config.seed) $($Config.epoch) $($Config.side) $($Config.hostSid) --test-volume $($v.drive) $($v.guid) $($v.serial)`n"
}
function Set-R4Paths($Config){
    $script:R4Root='C:\ProgramData\PWG-R4'
    $v=Get-R4VolumeConfig $Config
    if($v){
        $valid=New-R4VolumeConfig $v.drive $v.guid $v.serial
        Require-R4 ($null -ne $valid) 'missing volume config'
        $script:R4Root=$valid.drive+'\PWG-R4'
    }
    $script:R4Store=$script:R4Root+'\R4-Trust'
    $script:R4Exe=$script:R4Root+'\R4SupervisorHost.exe'
}
function Assert-R4VolumeModel($Selection,$Facts){
    Require-R4 ($null -ne $Selection -and $null -ne $Facts) 'volume metadata unavailable'
    Require-R4 ($Facts.guid -ieq $Selection.guid -and [string]$Facts.serial -ceq $Selection.serial) 'volume identity mismatch'
    Require-R4 ($Facts.driveTarget -match '^\\Device\\HarddiskVolume[0-9]+$' -and $Facts.driveTarget -ieq $Facts.guidTarget -and $Facts.soleMount -ieq ($Selection.drive+'\')) 'volume alias or remap'
    Require-R4 ($Facts.fs -ieq 'NTFS' -and $Facts.fixed -eq $true -and $Facts.persistentAcl -eq $true) 'unsupported filesystem'
    Require-R4 ($Facts.bus -in @('ATA','SATA','SAS','NVMe') -and $Facts.physicalDisk -eq $true -and $Facts.independent -eq $true) 'untrusted backing storage'
    Require-R4 ($Facts.rootAcl -eq $true -and $Facts.noReparse -eq $true) 'unsafe volume root'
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
    $sddl=Get-R4Acl $root $true $true
    $facts=[pscustomobject][ordered]@{
        guid=$guid;serial=$fs[1];driveTarget=$driveTarget;guidTarget=$guidTarget;soleMount=$mount;fs=$fs[0]
        fixed=($fs[2] -eq 'True');persistentAcl=($fs[3] -eq 'True');bus=[string]$disk.BusType
        physicalDisk=(!$disk.IsBoot -and !$disk.IsSystem -and !$disk.IsOffline -and !$disk.IsReadOnly)
        independent=($disk.Number -ne $c[0].DiskNumber -and $disk.Number -ne $d[0].DiskNumber)
        disk=[uint32]$disk.Number;rootAcl=$true;noReparse=$true;rootSddl=$sddl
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
