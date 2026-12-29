[CmdletBinding()]
param(
    [ValidateSet('Plan','Inspect','Install','Restore')][string]$Action='Plan',
    [switch]$DisposableProfile,
    [string]$StatePath,
    [ValidateSet(1033,1049)][int]$ProofingLanguage=1033
)
$ErrorActionPreference='Stop'
Import-Module (Join-Path $PSScriptRoot 'OfficeRules.psm1') -Force
if ($Action -eq 'Plan') { Get-TrialRules | Format-Table Raw,Value; return }
if (-not $DisposableProfile -or ($Action -ne 'Inspect' -and -not $StatePath)) { throw 'Inspect/Install/Restore requires a disposable Office profile; Install/Restore requires explicit state path.' }
if (Get-Process WINWORD,EXCEL,POWERPNT,OUTLOOK,MSACCESS,MSPUB,ONENOTE -ErrorAction SilentlyContinue) { throw 'Close Office applications before running the trial.' }
if ($StatePath) {$StatePath=[IO.Path]::GetFullPath($StatePath)}
$word=$null;$entries=$null;$auto=$null;$doc=$null;$selection=$null
try {
    $word=New-Object -ComObject Word.Application
    # Separate unsaved blank document: pin the selection proofing language.
    # No other document is accessed and no global language default is changed.
    $doc=$word.Documents.Add()
    $selection=$word.Selection
    $selection.LanguageID=$ProofingLanguage
    if ([int]$selection.LanguageID -ne $ProofingLanguage) { throw 'Proofing language could not be verified.' }
    $auto=$word.AutoCorrect
    if ($Action -eq 'Install' -and -not $auto.ReplaceText) { throw 'Office AutoCorrect is disabled. No setting changed.' }
    $entries=$auto.Entries
    # Word error 5941 (0x800A1735): requested collection member does not exist.
    # Unknown errors propagate rather than being treated as absence.
    $adapter=@{
        Get={
            param($raw)
            $item=$null
            if ([int]$selection.LanguageID -ne $ProofingLanguage) { throw "Changed proofing language." }
            try {
                $item=$entries.Item($raw)
                # Format or spelling must match exactly; an existing entry
                # is never overwritten. Return a marker for rich-text entries.
                if ($item.RichText -or $item.Name -cne $raw) { return [object]::new() }
                return [string]$item.Value
            } catch {
                $cause=$_.Exception
                while ($null -ne $cause) {
                    if ($cause.HResult -eq -2146822347) { return $null }
                    $cause=$cause.InnerException
                }
                throw
            } finally { if ($null -ne $item) { [void][Runtime.InteropServices.Marshal]::ReleaseComObject($item) } }
        }
        Add={
            param($raw,$value)
            if ([int]$selection.LanguageID -ne $ProofingLanguage) { throw "Changed proofing language." }
            $item=$entries.Add($raw,$value)
            [void][Runtime.InteropServices.Marshal]::ReleaseComObject($item)
        }
        Delete={
            param($raw)
            if ([int]$selection.LanguageID -ne $ProofingLanguage) { throw "Changed proofing language." }
            $item=$entries.Item($raw)
            try { $item.Delete() } finally { [void][Runtime.InteropServices.Marshal]::ReleaseComObject($item) }
        }
    }
    foreach($key in @('Get','Add','Delete')) {$adapter[$key]=$adapter[$key].GetNewClosure()}
    if ($Action -eq 'Inspect') { Get-TrialInspection $adapter $ProofingLanguage | Format-Table Raw,Value,Status,Language; return }
    $state=if ($Action -eq 'Install') { Invoke-TrialInstall $adapter $StatePath $ProofingLanguage } else { Invoke-TrialRestore $adapter $StatePath $ProofingLanguage }
    $state.Entries | Select-Object Raw,Status | Format-Table
    if ($state.Entries | Where-Object Status -eq 'Pending') { Write-Warning 'Pending entry: review manually; it has not been claimed for automatic deletion.' }
    if ($Action -eq 'Restore' -and ($state.Entries | Where-Object {$_.Status -notin @('Restored','Skipped')})) { Write-Warning 'Some entries remain unclaimed or modified; review the recovery file.' }
} finally {
    if ($null -ne $entries) { [void][Runtime.InteropServices.Marshal]::ReleaseComObject($entries) }
    if ($null -ne $auto) { [void][Runtime.InteropServices.Marshal]::ReleaseComObject($auto) }
    if ($null -ne $selection) { [void][Runtime.InteropServices.Marshal]::ReleaseComObject($selection) }
    if ($null -ne $doc) {
        try {$doc.Close(0)} finally {[void][Runtime.InteropServices.Marshal]::ReleaseComObject($doc)}
    }
    if ($null -ne $word) {
        try {$word.Quit(0)} finally {[void][Runtime.InteropServices.Marshal]::ReleaseComObject($word)}
    }
}
