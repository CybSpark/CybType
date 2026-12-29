$ErrorActionPreference='Stop'
Import-Module (Join-Path $PSScriptRoot 'OfficeRules.psm1') -Force
$rules=@(Get-TrialRules)
if ($rules.Count -ne 9) {throw 'Expected nine curated entries'}
$known= @{}
foreach($rule in $rules){
    if($rule.Raw -notmatch '^[\p{L}]{3,40}$' -or $rule.Value -notmatch '^[\p{L}]{3,40}$' -or $known.ContainsKey($rule.Raw)){throw 'Invalid trial rules'}
    $known[$rule.Raw]=$rule.Value
}
$dir=Join-Path ([IO.Path]::GetTempPath()) ([guid]::NewGuid().ToString())
[void][IO.Directory]::CreateDirectory($dir)
try{
    $state=Join-Path $dir 'state.json'
    $raw1=$rules[0].Raw;$raw2=$rules[1].Raw;$raw3=$rules[2].Raw
    $map=@{};$map[$raw1]='original';$map[$raw2]=$rules[1].Value
    $adapter=@{
        Get={param($k) if($map.ContainsKey($k)){return $map[$k]} return $null}.GetNewClosure()
        Add={param($k,$v) if($map.ContainsKey($k)){throw 'Overwrite attempted'};$map[$k]=$v}.GetNewClosure()
        Delete={param($k) [void]$map.Remove($k)}.GetNewClosure()
    }
    # Inspection is a read-only classification of the fixed rules. No
    # existing replacement value is exposed, and no recovery file is made.
    $inspect=@(Get-TrialInspection $adapter 1049)
    if($inspect.Count -ne 9 -or $inspect[0].Status -ne 'Conflict' -or
       $inspect[1].Status -ne 'AlreadyMatching' -or $inspect[2].Status -ne 'Missing' -or
       ($inspect | Where-Object Language -ne 1049) -or $map.Count -ne 2 -or (Test-Path $state)){
        throw 'Read-only plan classification failed'
    }
    if(($inspect|ConvertTo-Json -Depth 3) -match 'original'){throw 'Inspection exposed existing rule value'}
    # Another trial using this recovery path must not write or call Add.
    $held=[IO.File]::Open($state+'.lock',[IO.FileMode]::OpenOrCreate,[IO.FileAccess]::ReadWrite,[IO.FileShare]::None)
    try{
        $denied=$false;try{[void](Invoke-TrialInstall $adapter $state)}catch{$denied=$true}
        if(-not $denied -or (Test-Path $state) -or $map.Count -ne 2){throw 'Concurrent recovery lock failed'}
    }finally{$held.Dispose()}
    $result=Invoke-TrialInstall $adapter $state
    if($result.Entries.Count -ne 7 -or $map.Count -ne 9 -or $map[$raw1] -ne 'original'){throw 'Install did not preserve existing entries'}
    $map[$raw3]='changed'
    $denied=$false;try{[void](Invoke-TrialRestore $adapter $state 1049)}catch{$denied=$true}
    if(-not $denied -or $map.Count -ne 9){throw 'Wrong language was not rejected'}
    $result=Invoke-TrialRestore $adapter $state
    if($map.Count -ne 3 -or $map[$raw1] -ne 'original' -or $map[$raw2] -ne $rules[1].Value -or $map[$raw3] -ne 'changed'){throw 'Restore deleted existing or edited entries'}
    if(@($result.Entries|Where-Object Status -eq 'Restored').Count -ne 6){throw 'Restore result incorrect'}
    # A conflict appearing between the initial check and Add is not
    # overwritten or ever claimed by rollback.
    $stateRace=Join-Path $dir 'race.json'
    $race=@{};$reads=@{Count=0}
    $racing=@{
        Get={param($k)
            if($k -ceq $raw1){$reads.Count++;if($reads.Count -eq 2){$race[$k]='appeared'}}
            if($race.ContainsKey($k)){return $race[$k]}return $null
        }.GetNewClosure()
        Add={param($k,$v) if($race.ContainsKey($k)){throw 'Overwrite attempted'};$race[$k]=$v}.GetNewClosure()
        Delete={param($k) [void]$race.Remove($k)}.GetNewClosure()
    }
    $result=Invoke-TrialInstall $racing $stateRace
    if($result.Entries[0].Status -ne 'Skipped' -or $race[$raw1] -ne 'appeared'){throw 'Late conflict not skipped'}
    $result=Invoke-TrialRestore $racing $stateRace
    if($race.Count -ne 1 -or $race[$raw1] -ne 'appeared' -or $result.Entries[0].Status -ne 'Skipped'){throw 'Rollback claimed a skipped rule'}
    # A recorded pending add from an interrupted transaction is not claimed.
    $state2=Join-Path $dir 'pending.json'
    $map2=@{}
    $broken=@{
        Get={param($k) if($map2.ContainsKey($k)){return $map2[$k]} return $null}.GetNewClosure()
        Add={param($k,$v) $map2[$k]=$v;throw 'Simulated interruption'}.GetNewClosure()
        Delete={param($k) throw 'Pending rule must never be deleted'}.GetNewClosure()
    }
    $denied=$false;try{[void](Invoke-TrialInstall $broken $state2)}catch{$denied=$true}
    if(-not $denied -or $map2.Count -ne 1){throw 'Interruption not reproduced'}
    $result=Invoke-TrialRestore $broken $state2
    if($map2.Count -ne 1 -or $result.Entries[0].Status -ne 'Pending'){throw 'Pending rule was incorrectly claimed'}
    # A forged record outside the fixed pack must refuse.
    $record=Get-Content -Raw -LiteralPath $state2|ConvertFrom-Json
    $record.Entries[0].Raw='unrelated'
    $record|ConvertTo-Json -Depth 6|Set-Content -LiteralPath $state2
    $denied=$false;try{[void](Invoke-TrialRestore $broken $state2)}catch{$denied=$true}
    if(-not $denied){throw 'Invalid state accepted'}
    'PASS: read-only classification, exclusive same-path lock, late conflict skip, selective rollback, pending interruption and invalid state refusal.'
}finally{Remove-Item -Recurse -Force -LiteralPath $dir}
