# Read-only ACL verifier for the exact path passed by the installer through its
# environment. Used identically at install/uninstall. No ACL, owner, or policy
# modifications are performed. The installer embeds the exact UTF-16LE source.
# Exit codes: 0=protected, 11=untrusted owner, 12=untrusted write ACE,
# 13=unreadable/invalid descriptor, 14=not a normal directory, 15=unknown ACE.
$ErrorActionPreference = 'Stop'
function Report([int]$code,[string]$reason){
    # Installer logs only the exit code. Hosted CI may capture synthetic ACL
    # evidence explicitly; no account or path is printed by default.
    if($env:GITHUB_ACTIONS -eq 'true' -and $env:CYBTYPE_ACL_DIAGNOSTICS -eq '1'){
        Write-Host ("CYBTYPE_ACL " + $code + ": " + $reason)
    }
    exit $code
}
try {
    $path = $env:CYBTYPE_VERIFY_ACL_PATH
    if([string]::IsNullOrWhiteSpace($path)){Report 14 'missing directory'}
    # Windows PowerShell 5.1 / .NET Framework: use typed filesystem APIs,
    # not the provider's PSObject-wrapped ACL value.
    [int]$attributes = [int][System.IO.File]::GetAttributes([string]$path)
    $fileMode = $env:CYBTYPE_VERIFY_ACL_KIND -eq 'file'
    $isDirectory = ($attributes -band [int][IO.FileAttributes]::Directory) -ne 0
    if(($attributes -band [int][IO.FileAttributes]::ReparsePoint) -ne 0 -or ($fileMode -eq $isDirectory)){
        Report 14 'unexpected filesystem object kind or reparse point'
    }
    [System.Security.AccessControl.AccessControlSections]$sections = [System.Security.AccessControl.AccessControlSections]::Owner -bor [System.Security.AccessControl.AccessControlSections]::Access
    [System.Security.AccessControl.FileSystemSecurity]$acl = if($fileMode){
        [System.IO.File]::GetAccessControl([string]$path,$sections)
    }else{
        [System.IO.Directory]::GetAccessControl([string]$path,$sections)
    }
    # Select the single-string overload explicitly; a byte array passed by
    # PowerShell can be expanded/wrapped during multi-argument overload binding.
    [string]$sddl = $acl.GetSecurityDescriptorSddlForm($sections)
    [System.Security.AccessControl.RawSecurityDescriptor]$raw = [System.Security.AccessControl.RawSecurityDescriptor]::new([string]$sddl)
    if($null -eq $raw.Owner -or $null -eq $raw.DiscretionaryAcl){Report 13 'missing owner or DACL'}
    $trusted = @('S-1-5-18','S-1-5-32-544','S-1-5-80-956008885-3418522649-1831038044-1853292631-2271478464')
    if($raw.Owner.Value -notin $trusted){Report 11 ('untrusted owner SID '+$raw.Owner.Value)}
    # Explicit file/directory mutation bits, DELETE, WRITE_DAC/OWNER plus
    # GENERIC_WRITE and GENERIC_ALL. Inspect raw ACEs, including inheritance.
    [int64]$writeMask = 0x500D0156
    for([int]$i=0;$i -lt $raw.DiscretionaryAcl.Count;$i++){
        [System.Security.AccessControl.GenericAce]$ace = $raw.DiscretionaryAcl[$i]
        if($ace.AceType -eq [System.Security.AccessControl.AceType]::AccessDenied){continue}
        if($ace.AceType -ne [System.Security.AccessControl.AceType]::AccessAllowed){
            Report 15 ('unsupported ACE type '+$ace.AceType)
        }
        $sid = $ace.SecurityIdentifier.Value
        if($sid -in $trusted){continue}
        # CREATOR OWNER is the standard inherit-only placeholder. It is not
        # an independent principal with access to the existing directory.
        if($sid -eq 'S-1-3-0' -and (([int]$ace.AceFlags -band [int][System.Security.AccessControl.AceFlags]::InheritOnly) -ne 0)){continue}
        if(([int64]$ace.AccessMask -band $writeMask) -ne 0){
            Report 12 ('untrusted write ACE SID '+$sid+' mask '+$ace.AccessMask)
        }
    }
    Report 0 'trusted owner, non-writable directory ACL for untrusted principals'
} catch {
    # Only Report's hosted diagnostic gate can print this. No path, ACL text,
    # exception message, or invocation arguments are included.
    $line=$_.InvocationInfo.ScriptLineNumber
    $kind=$_.Exception.GetType().Name
    if($_.Exception.InnerException){$kind += '/'+$_.Exception.InnerException.GetType().Name}
    Report 13 ('descriptor inspection failed at script line '+$line+': '+$kind)
}
