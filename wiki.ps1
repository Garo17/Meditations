# Send one request without putting private text in process arguments or files.
param([System.Collections.IDictionary]$Request = @{op='help'})
$ErrorActionPreference = 'Stop'
$utf8 = [System.Text.UTF8Encoding]::new($false, $true)
$bytes = $utf8.GetBytes((ConvertTo-Json -InputObject $Request -Depth 10 -Compress))
$process = [System.Diagnostics.Process]::new()
try {
    $start = $process.StartInfo
    $start.FileName = Join-Path $PSScriptRoot 'MeditationsWiki.exe'
    $start.UseShellExecute = $false
    $start.CreateNoWindow = $true
    $start.RedirectStandardInput = $true
    $start.RedirectStandardOutput = $true
    $start.StandardOutputEncoding = $utf8
    [void]$process.Start()
    $process.StandardInput.BaseStream.Write($bytes, 0, $bytes.Length)
    $process.StandardInput.Close()
    $line = $process.StandardOutput.ReadToEnd()
    $process.WaitForExit()
    if (!$line) { throw 'Meditations returned no response. Check the executable and reread the page before retrying.' }
    $options = @{}
    if ((Get-Command ConvertFrom-Json).Parameters.ContainsKey('DateKind')) { $options.DateKind = 'String' }
    $reply = ConvertFrom-Json -InputObject $line @options
    if ($process.ExitCode -ne 0 -or !$reply.ok) { throw $reply.error }
    $reply
} finally {
    $process.Dispose()
}
