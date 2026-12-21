$EXE   = "D:\project\Fd\Project1\x64\Release\Project1.exe"
$WD    = "D:\project\Fd\Project1\x64\Release"
$ALPHA = "D:\project\CudaRuntime1\pyro_compare\alpha"
$out   = "$PSScriptRoot\atom_mem_trace.stdout.log"
$trace = "$PSScriptRoot\atom_mem_trace.csv"
$STATS = "$ALPHA\atom_stati0.01_default.txt"

Stop-Process -Name Project1 -Force -ErrorAction SilentlyContinue
Remove-Item -Force $out,$trace,$STATS -ErrorAction SilentlyContinue

$p = Start-Process -FilePath $EXE -ArgumentList "atom atom_encode 0 0.01 13 14" -WorkingDirectory $WD -RedirectStandardOutput $out -PassThru

$sb = New-Object System.Collections.Generic.List[string]
$t0 = Get-Date
$deadline = (Get-Date).AddSeconds(90)
while ((Get-Date) -lt $deadline) {
  $ts = [math]::Round(((Get-Date) - $t0).TotalMilliseconds, 0)
  $p.Refresh()
  $mem = $p.WorkingSet64
  $len = 0
  if (Test-Path $out) { $len = (Get-Item $out).Length }
  $sb.Add("$ts,$mem,$len")
  if (Test-Path $STATS) {
    if (Select-String -Path $STATS -Pattern 'total_time' -Quiet -ErrorAction SilentlyContinue) { break }
  }
  Start-Sleep -Milliseconds 5
}
$p.Refresh()
$sb.Add("END,$($p.WorkingSet64),0")
$sb | Out-File -Encoding ascii $trace
Stop-Process -Name Project1 -Force -ErrorAction SilentlyContinue
Write-Output "trace done, rows=$($sb.Count)"
