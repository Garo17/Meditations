# Run after native\build.cmd all. The tests operate only on disposable test
# databases beside their own EXE, never on the main wiki.
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$compiled = Join-Path $root 'build\cpp\check\MeditationsCheck.exe'
$dir = Join-Path $root ('build\cpp\run-' + [guid]::NewGuid().ToString('N').Substring(0,8))
New-Item -ItemType Directory -Path $dir | Out-Null
$legacyTest = Join-Path $root 'build\check\Data\Meditations.sqlite3'
if (Test-Path -LiteralPath $legacyTest) {
    New-Item -ItemType Directory -Path (Join-Path $dir 'previous') | Out-Null
    Copy-Item -LiteralPath $legacyTest -Destination (Join-Path $dir 'previous\Meditations.sqlite3')
}
function Invoke-MeditationsChecks([string]$folder, [string[]]$modes) {
    $exe = Join-Path $folder 'MeditationsCheck.exe'
    Copy-Item -LiteralPath $compiled -Destination $exe
    foreach ($mode in $modes) {
        $proc = Start-Process -FilePath $exe -WorkingDirectory $folder -ArgumentList $mode -PassThru -WindowStyle Hidden
        if (-not $proc.WaitForExit(25000)) { throw "Test timed out in $mode" }
        if ($proc.ExitCode -ne 0) {
            Get-Content -LiteralPath (Join-Path $folder 'check.log') -Tail 8
            throw "Native check failed in $mode with exit code $($proc.ExitCode)"
        }
    }
    Get-Content -LiteralPath (Join-Path $folder 'check.log')
}
Invoke-MeditationsChecks $dir @(
    '--input','--recover','--restart','--browse','--appearance','--carets','--controls','--steady',
    '--contents','--contents-reopen','--order','--order-reopen','--tree','--wikis','--wikis-reopen',
    '--membership','--membership-reopen','--tiddly','--tiddly-reopen','--markup','--exports','--fields',
    '--tabs','--tabs-reopen','--tabs-blank','--navigation','--navigation-reopen','--large'
)
# Start the deletion checks with only Main and keep the earlier fixtures intact.
$deletion = Join-Path $dir 'deletion'
New-Item -ItemType Directory -Path $deletion | Out-Null
Invoke-MeditationsChecks $deletion @('--delete','--delete-reopen','--delete-empty')
# Use fresh wiki IDs and a second process to check review preferences after restart.
$maintenance = Join-Path $dir 'maintenance'
New-Item -ItemType Directory -Path $maintenance | Out-Null
Invoke-MeditationsChecks $maintenance @('--maintenance','--maintenance-reopen','--rename')
$wanted = Join-Path $dir 'wanted'
New-Item -ItemType Directory -Path $wanted | Out-Null
Invoke-MeditationsChecks $wanted @('--wanted','--wanted-reopen')
$research = Join-Path $dir 'research'
New-Item -ItemType Directory -Path $research | Out-Null
Invoke-MeditationsChecks $research @('--references','--statistics','--statistics-reopen','--toc')
$search = Join-Path $dir 'search'
New-Item -ItemType Directory -Path $search | Out-Null
Invoke-MeditationsChecks $search @('--find','--replace','--discover','--discover-reopen')
$text = Join-Path $dir 'text'
New-Item -ItemType Directory -Path $text | Out-Null
Invoke-MeditationsChecks $text @('--edit-clipboard','--selection','--formatting')
$headings = Join-Path $dir 'headings'
New-Item -ItemType Directory -Path $headings | Out-Null
Invoke-MeditationsChecks $headings @('--fold','--fold-reopen')
$backups = Join-Path $dir 'backup-checks'
New-Item -ItemType Directory -Path $backups | Out-Null
Invoke-MeditationsChecks $backups @('--backup','--backup-reopen')
$daily = Join-Path $dir 'daily-checks'
New-Item -ItemType Directory -Path $daily | Out-Null
Invoke-MeditationsChecks $daily @('--daily','--daily-reopen')
$notepad = Join-Path $dir 'notepad'
New-Item -ItemType Directory -Path $notepad | Out-Null
Invoke-MeditationsChecks $notepad @('--notepad','--notepad-reopen')
$calendar = Join-Path $dir 'calendar'
New-Item -ItemType Directory -Path $calendar | Out-Null
Invoke-MeditationsChecks $calendar @('--calendar','--calendar-reopen')
& (Join-Path $PSScriptRoot 'commands.ps1')
Write-Output "Screenshots and test data are in $dir"
