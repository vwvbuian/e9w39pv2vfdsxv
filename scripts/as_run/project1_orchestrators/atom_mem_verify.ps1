$EXE   = "D:\project\Fd\Project1\x64\Release\Project1.exe"
$WD    = "D:\project\Fd\Project1\x64\Release"
$ALPHA = "D:\project\CudaRuntime1\pyro_compare\alpha"
$out   = "$PSScriptRoot\atom_mem_verify.stdout.log"
$STATS = "$ALPHA\atom_stati0.01_default.txt"

taskkill /F /IM Project1.exe 2>$null | Out-Null
Start-Sleep -Seconds 2
Remove-Item -Force $out,$STATS -ErrorAction SilentlyContinue

$p = Start-Process -FilePath $EXE -ArgumentList "atom atom_encode 0 0.01 13 14" -WorkingDirectory $WD -RedirectStandardOutput $out -PassThru

$peak = 0; $peak_proc_count = 0; $peak_mems = ""
$deadline = (Get-Date).AddSeconds(60)
while ((Get-Date) -lt $deadline) {
  $ps = @(Get-Process -Name Project1 -ErrorAction SilentlyContinue)
  $sum = ($ps | Measure-Object -Property WorkingSet64 -Sum).Sum
  if ($sum -gt $peak) {
    $peak = $sum; $peak_proc_count = $ps.Count
    $peak_mems = (($ps | ForEach-Object { [math]::Round($_.WorkingSet64/1MB,0) }) -join '+')
  }
  if (Test-Path $STATS) {
    if (Select-String -Path $STATS -Pattern 'total_time' -Quiet -ErrorAction SilentlyContinue) { break }
  }
  Start-Sleep -Milliseconds 200
}
taskkill /F /IM Project1.exe 2>$null | Out-Null
Write-Output "peak_mb=$([math]::Round($peak/1MB,0))  proc_count=$peak_proc_count  mems=$peak_mems"
