# Exercise the shipped command and PowerShell client against a disposable library.
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$dir = Join-Path $root ('build\cpp\commands-' + [guid]::NewGuid().ToString('N').Substring(0,8))
New-Item -ItemType Directory -Path $dir | Out-Null
Copy-Item -LiteralPath (Join-Path $root 'build\cpp\MeditationsWiki.exe'), (Join-Path $root 'wiki.ps1'), (Join-Path $root 'build\cpp\check\MeditationsCheck.exe') -Destination $dir
$client = Join-Path $dir 'wiki.ps1'
$check = Join-Path $dir 'MeditationsCheck.exe'
function Assert-WikiCheck($ok, $reason) {
    if (!$ok) { throw $reason }
}
function Assert-WikiRefusal($request, $reason) {
    try { & $client $request | Out-Null }
    catch {
        if ($_.Exception.Message -match $reason) { return }
        throw
    }
    throw "Expected refusal for $reason"
}
function Wait-WikiCheck($process) {
    if (!$process.WaitForExit(25000)) { throw 'Timed out running command checks' }
    if ($process.ExitCode -ne 0) {
        Get-Content -LiteralPath (Join-Path $dir 'check.log')
        throw 'Command check failed'
    }
}
function Wait-WikiMarker($name) {
    $timer = [System.Diagnostics.Stopwatch]::StartNew()
    while (!(Test-Path -LiteralPath (Join-Path $dir $name))) {
        if ($live.HasExited) { Wait-WikiCheck $live; throw 'Live check exited early' }
        if ($timer.Elapsed.TotalSeconds -gt 10) { throw "Timed out waiting for $name" }
        Start-Sleep -Milliseconds 25
    }
}
Write-Output "Command checks in $dir"
Assert-WikiRefusal @{op='wikis'} 'open'
Assert-WikiCheck (!(Test-Path -LiteralPath (Join-Path $dir 'Data'))) 'Created a missing library'
Wait-WikiCheck (Start-Process -FilePath $check -WorkingDirectory $dir -ArgumentList '--commands-seed' -PassThru -WindowStyle Hidden)
$wikis = (& $client @{op='wikis'}).wikis
Assert-WikiCheck ($wikis.Count -eq 2 -and $wikis[1].id -eq 'travel') 'Missing subwiki'
$gate = & $client @{op='get'; wiki='main'; title='east gate'}
$badRequest = '{"op":"create","wiki":"main","title":"Ambiguous","title":"Other"}' |
    & (Join-Path $dir 'MeditationsWiki.exe') | ConvertFrom-Json
Assert-WikiCheck ($LASTEXITCODE -eq 1 -and !$badRequest.ok -and $badRequest.error -match 'Duplicate') 'Ambiguous input accepted'
$change = @{op='edit'; wiki='main'; id=$gate.id; seq=$gate.seq; title='Garden gate'; body='Second visit'}
$edit = & $client $change
Assert-WikiCheck ($edit.changed -and $edit.version -eq 2 -and $edit.referencesUpdated -eq 2) 'Edit missed reference updates'
Assert-WikiRefusal $change 'changed'
$change.seq = $edit.seq
Assert-WikiCheck (!(& $client $change).changed) 'No-op created a new revision'
$history = (& $client @{op='history'; wiki='main'; id=$gate.id}).history
Assert-WikiCheck ($history.Count -eq 2 -and !$history[0].author -and $history[1].author -eq 'Codex') 'Incorrect author or revision count'
Assert-WikiRefusal @{op='edit'; wiki='main'; id=$gate.id; body='Unsafe'} 'seq'
Assert-WikiRefusal @{op='edit'; wiki='main'; id=$gate.id; seq=$edit.seq; deleted=$true} 'Unexpected'
Assert-WikiRefusal @{op='edit'; wiki='main'; id=$gate.id; seq=$edit.seq; body=$null} 'type'
Assert-WikiRefusal @{op='edit'; wiki='main'; id=$gate.id; seq=$edit.seq; fields=@{Year=''}} 'field'
Assert-WikiRefusal @{op='create'; wiki='main'; title='GARDEN GATE'} 'already'
Assert-WikiRefusal @{op='get'; wiki='missing'; id='gate'} 'subwiki'
Assert-WikiRefusal @{op='get'; wiki='main'; id='retired'} 'not found'
$pending = & $client @{op='get'; wiki='travel'; id='pending'}
Assert-WikiRefusal @{op='edit'; wiki='travel'; id='pending'; seq=$pending.seq; body='Overwrite'} 'draft'
Assert-WikiRefusal @{op='create'; wiki='travel'; title='Notebook'} 'draft'
$west = & $client @{op='get'; wiki='main'; id='west'}
Assert-WikiRefusal @{op='edit'; wiki='main'; id='west'; seq=$west.seq; title='West path'} 'draft'
$body = "A quiet evening 🌿`n`n" + ('Café 森林 ' * 9000)
$new = & $client @{op='create'; wiki='travel'; title='Café'; body=$body; tags=@('Paris, France','Notes','notes'); fields=@{Year='2026'; Platform='PC, PS3'; 'Other names'='Pine,  Café Nord , "Paris, France", #1'}}
$page = & $client @{op='get'; wiki='travel'; id=$new.id}
Assert-WikiCheck ($page.body -ceq $body -and $page.version -eq 1 -and $page.tags.Count -eq 2 -and $page.fields.Year -eq '2026') 'Unicode, tags or fields damaged'
$found = & $client @{op='search'; wiki='travel'; query='year:2026 evening'}
Assert-WikiCheck ($found.total -eq 1 -and $found.pages[0].id -eq $new.id) 'Search missed new page'
foreach ($query in 'Platform:PC','platform:ps3','Platform:"PC, PS3"','platform:PC platform:ps3 year:2026',
                   '"Other names":"CAFÉ NORD"','"Other names":"Paris, France"','"Other names":#1') {
    $found = & $client @{op='search'; wiki='travel'; query=$query}
    Assert-WikiCheck ($found.total -eq 1 -and $found.pages[0].id -eq $new.id) "List search missed $query"
}
foreach ($query in 'Platform:PS','Platform:P','"Other names":France','"Other names":1') {
    Assert-WikiCheck ((& $client @{op='search'; wiki='travel'; query=$query}).total -eq 0) "Unexpected partial match for $query"
}
Assert-WikiCheck ((& $client @{op='history'; wiki='travel'; id=$new.id}).history[0].author -eq 'Codex') 'Missing creation author'
$live = Start-Process -FilePath $check -WorkingDirectory $dir -ArgumentList '--commands-live' -PassThru -WindowStyle Hidden
Wait-WikiMarker 'ready'
$change.body = 'Third visit'
$edited = & $client $change
Wait-WikiMarker 'editing'
$change.seq = $edited.seq
$change.body = 'Overwrite'
Assert-WikiRefusal $change 'busy'
Set-Content -LiteralPath (Join-Path $dir 'finished') -Value 'finished'
Wait-WikiCheck $live
Get-Content -LiteralPath (Join-Path $dir 'check.log')
Write-Output 'PASS command input, Unicode, search, subwiki scope, history, validation, conflicts and no-op edits.'
