Set-StrictMode -Version Latest
function Get-TrialRules {
    # Conservative small pack. Ordinary words only: no punctuation or templates.
    @(
        @{Raw='ghbdtn'; Value='привет'},
        @{Raw='руддщ'; Value='hello'},
        @{Raw='lfkmit'; Value='дальше'},
        @{Raw='ghjdthrf'; Value='проверка'},
        @{Raw='превет'; Value='привет'},
        @{Raw='спосибо'; Value='спасибо'},
        @{Raw='ошыбка'; Value='ошибка'},
        @{Raw='recieve'; Value='receive'},
        @{Raw='teh'; Value='the'}
    ) | ForEach-Object { [pscustomobject]$_ }
}
# The fixed pack is intentionally small. Inspect reports only the existence
# or exact match of a rule, never the existing AutoCorrect replacement text.
function Get-TrialInspection($Adapter,[int]$Language=1033) {
    if ($Language -notin @(1033,1049)) { throw 'Unsupported proofing language.' }
    foreach ($rule in Get-TrialRules) {
        $current = & $Adapter.Get $rule.Raw
        $status = if ($null -eq $current) {'Missing'} elseif ($current -is [string] -and $current -ceq $rule.Value) {'AlreadyMatching'} else {'Conflict'}
        [pscustomobject]@{Raw=$rule.Raw;Value=$rule.Value;Status=$status;Language=$Language}
    }
}
# A record lock is held for the complete transaction, not just individual
# writes. The zero-length lock file remains to avoid a remove/reopen race.
# This guards concurrent trial scripts for the SAME recovery path.
function Open-TrialLock([string]$Path) {
    $full=[IO.Path]::GetFullPath($Path)
    if (-not [IO.Directory]::Exists([IO.Path]::GetDirectoryName($full))) {throw 'Create the state directory first.'}
    [IO.File]::Open($full+'.lock',[IO.FileMode]::OpenOrCreate,[IO.FileAccess]::ReadWrite,[IO.FileShare]::None)
}
function Save-TrialState($State, [string]$Path, [switch]$Initial) {
    $directory = [IO.Path]::GetDirectoryName([IO.Path]::GetFullPath($Path))
    if (-not [IO.Directory]::Exists($directory)) { throw 'Create the state directory first.' }
    $temp = [IO.Path]::Combine($directory, [guid]::NewGuid().ToString() + '.tmp')
    try {
        $json = ConvertTo-Json -InputObject $State -Depth 6
        [IO.File]::WriteAllText($temp, $json, [Text.UTF8Encoding]::new($false))
        if (-not $Initial -and [IO.File]::Exists($Path)) { $backup=$temp + '.backup'; [IO.File]::Replace($temp, $Path, $backup); [IO.File]::Delete($backup) }
        else { [IO.File]::Move($temp, $Path) }
    } finally { if ([IO.File]::Exists($temp)) { [IO.File]::Delete($temp) } }
}
function Invoke-TrialInstall($Adapter,[string]$Path,[int]$Language=1033) {
    if ($Language -notin @(1033,1049)) { throw 'Unsupported proofing language.' }
    $Path=[IO.Path]::GetFullPath($Path)
    $lock=Open-TrialLock $Path
    try {
        if ([IO.File]::Exists($Path)) { throw 'An existing recovery record must be restored first.' }
        $state = [pscustomobject]@{Version=1; Language=$Language; User=[Security.Principal.WindowsIdentity]::GetCurrent().User.Value; Entries=@()}
        Save-TrialState $state $Path -Initial
        foreach ($rule in Get-TrialRules) {
            # No overwrite of an observed existing entry. Check again after
            # persisting the journal, immediately before the Add operation.
            if ($null -ne (& $Adapter.Get $rule.Raw)) { continue }
            $entry = [pscustomobject]@{Raw=$rule.Raw;Value=$rule.Value;Status='Pending'}
            $state.Entries += $entry
            Save-TrialState $state $Path
            if ($null -ne (& $Adapter.Get $rule.Raw)) {
                $entry.Status='Skipped'
                Save-TrialState $state $Path
                continue
            }
            & $Adapter.Add $rule.Raw $rule.Value
            if ((& $Adapter.Get $rule.Raw) -cne $rule.Value) { throw 'Entry could not be verified; recovery record retained.' }
            $entry.Status = 'Added'
            Save-TrialState $state $Path
        }
        $state
    } finally { $lock.Dispose() }
}
function Invoke-TrialRestore($Adapter,[string]$Path,[int]$Language=1033) {
    $Path=[IO.Path]::GetFullPath($Path)
    $lock=Open-TrialLock $Path
    try {
    if (-not [IO.File]::Exists($Path)) { throw 'No recovery record exists.' }
    if ((Get-Item -LiteralPath $Path).Length -gt 16384) { throw 'Invalid recovery record.' }
    $state = Get-Content -Raw -LiteralPath $Path | ConvertFrom-Json
    if ($state.Version -ne 1 -or $state.Language -ne $Language -or $state.User -ne [Security.Principal.WindowsIdentity]::GetCurrent().User.Value) { throw 'Wrong recovery profile.' }
    $rules = @(Get-TrialRules)
    $seen = @{}
    # Never trust a modified state file as authority to delete arbitrary rules.
    foreach ($entry in @($state.Entries)) {
        if ($seen.ContainsKey($entry.Raw) -or $entry.Status -notin @('Pending','Added','Restored','Skipped') -or
            -not ($rules | Where-Object {$_.Raw -ceq $entry.Raw -and $_.Value -ceq $entry.Value})) { throw 'Invalid recovery record entry.' }
        $seen[$entry.Raw] = $true
    }
    foreach ($entry in @($state.Entries)) {
        if ($entry.Status -ne 'Added') { continue }
        $current = & $Adapter.Get $entry.Raw
        if ($null -eq $current) { $entry.Status='Restored'; Save-TrialState $state $Path; continue }
        if ($current -cne $entry.Value) { continue } # user changed it; do not delete
        & $Adapter.Delete $entry.Raw
        if ($null -ne (& $Adapter.Get $entry.Raw)) { throw 'Restore could not be verified.' }
        $entry.Status='Restored'
        Save-TrialState $state $Path
    }
    $state
    } finally { $lock.Dispose() }
}
Export-ModuleMember -Function Get-TrialRules,Get-TrialInspection,Invoke-TrialInstall,Invoke-TrialRestore
